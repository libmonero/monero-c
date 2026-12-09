/**
 * Copyright (c) Libmonero
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "daemon/monero_c_daemon.h"
#include "common/monero_c_common.h"
#include "daemon/monero_daemon_model.h"
#include "daemon/monero_daemon_rpc.h"
#include "utils/gen_utils.h"

#include "misc_language.h"
#include "rapidjson/document.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"

#include <algorithm>
#include <boost/optional.hpp>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

struct monero_daemon_listener;

namespace monero_c {

// the handles of the listeners that are added to one daemon. get_listeners() reads this list, and not the set of monero-cpp, which holds the
// adapters inside the handles: another thread can free a listener after the copy of that set, and the read of the adapter that follows would
// be a read of freed memory. The handles are only compared and returned here, never read
struct daemon_listener_registry {
  std::mutex mutex;
  std::vector<monero_daemon_listener*> handles;

  void add(monero_daemon_listener* handle) {
    std::lock_guard<std::mutex> lock(mutex);
    if (std::find(handles.begin(), handles.end(), handle) == handles.end()) handles.push_back(handle);
  }

  void remove(monero_daemon_listener* handle) {
    std::lock_guard<std::mutex> lock(mutex);
    handles.erase(std::remove(handles.begin(), handles.end(), handle), handles.end());
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex);
    handles.clear();
  }

  std::vector<monero_daemon_listener*> copy() {
    std::lock_guard<std::mutex> lock(mutex);
    return handles;
  }
};

} // namespace monero_c

// state behind a monero_daemon handle
struct monero_daemon {
  std::shared_ptr<monero::monero_daemon_rpc> rpc;
  std::shared_ptr<monero_c::daemon_listener_registry> registry = std::make_shared<monero_c::daemon_listener_registry>();
};

namespace {

using monero_c::array_of;
using monero_c::check_json_depth;
using monero_c::check_period_ms;
using monero_c::check_timeout_ms;
using monero_c::dup_array;
using monero_c::dup_string;
using monero_c::guard;
using monero_c::json_of_list;
using monero_c::json_of_strings;
using monero_c::optional_of;
using monero_c::require;
using monero_c::reset_out;
using monero_c::safe_str;
using monero_c::set_last_error;
using monero_c::string_array;

// monero-cpp lists the height of every block in the range before the first request, so a range
// with no real end, such as UINT64_MAX, never finishes. The chunked variant has no such limit
const uint64_t MAX_BLOCKS_BY_RANGE = 100000;

// splits a JSON array into its elements, each serialized again as a JSON document
std::vector<std::string> split_json_array(const std::string& json) {
  check_json_depth(json);
  rapidjson::Document doc;
  doc.Parse(json.c_str());
  if (doc.HasParseError() || !doc.IsArray()) throw std::invalid_argument("expected a JSON array");

  std::vector<std::string> items;
  for (const auto& value : doc.GetArray()) {
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    value.Accept(writer);
    items.push_back(buffer.GetString());
  }
  return items;
}

// deserializes each element of a JSON array into a monero-cpp object
template <class T>
std::vector<std::shared_ptr<T>> parse_list(const std::string& json) {
  std::vector<std::shared_ptr<T>> items;
  for (const std::string& item : split_json_array(json)) {
    items.push_back(gen_utils::deserialize<T>(item));
  }
  return items;
}

// monero-cpp's monero_tx_backlog_entry has no fields yet, so each entry is an empty object
std::string json_of_backlog(const std::vector<monero::monero_tx_backlog_entry>& entries) {
  std::string json = "[";
  for (size_t i = 0; i < entries.size(); i++) {
    if (i > 0) json += ",";
    json += "{}";
  }
  return json + "]";
}

// serializes one result object. A null result (the daemon has no such item) becomes NULL
template <class T>
char* dup_json(const std::shared_ptr<T>& item) {
  return item ? dup_string(item->serialize()) : nullptr;
}

// serializes one result object held by value
template <class T>
char* dup_json_value(const T& item) {
  return dup_string(item.serialize());
}

// the models of monero-cpp point to their parents with shared_ptr (a tx to its block, an input or an output to its tx), so a block
// or a tx that nobody releases is never freed. release_models() resets those pointers once the result is serialized. monero_utils::free()
// does it for the wallet models, and it leaves the miner tx of a block and the inputs and outputs of a plain tx
void release_models(const std::shared_ptr<monero::monero_tx>& tx) {
  if (tx == nullptr) return;
  tx->m_block.reset();
  for (const std::shared_ptr<monero::monero_output>& input : tx->m_inputs) {
    if (input != nullptr) input->m_tx.reset();
  }
  for (const std::shared_ptr<monero::monero_output>& output : tx->m_outputs) {
    if (output != nullptr) output->m_tx.reset();
  }
}

void release_models(const std::shared_ptr<monero::monero_block>& block) {
  if (block == nullptr) return;
  release_models(block->m_miner_tx);
  for (const std::shared_ptr<monero::monero_tx>& tx : block->m_txs) release_models(tx);
}

template <class T>
void release_models(const std::vector<std::shared_ptr<T>>& items) {
  for (const std::shared_ptr<T>& item : items) release_models(item);
}

// serializes one block or tx and then releases it, with a scope handler so that it also runs when the call throws
template <class T>
char* dup_json_released(const std::shared_ptr<T>& item) {
  auto release_item = epee::misc_utils::create_scope_leave_handler([&] { release_models(item); });
  return dup_json(item);
}

// serializes a list of blocks or txs and then releases them
template <class T>
char* dup_json_list_released(const std::vector<std::shared_ptr<T>>& items) {
  auto release_items = epee::misc_utils::create_scope_leave_handler([&] { release_models(items); });
  return dup_string(json_of_list(items));
}

// the blocks that hold txs of the daemon, so that each tx has its height and its timestamp. monero-cpp reads them into a block that each tx
// has for itself, so the txs of one block are put in one block, in the order that the blocks first appear, and the txs that are in the
// pool, which have no height, in one block that has none
std::vector<std::shared_ptr<monero::monero_block>> blocks_of_txs(const std::vector<std::shared_ptr<monero::monero_tx>>& txs) {
  std::vector<std::shared_ptr<monero::monero_block>> blocks;
  std::map<uint64_t, std::shared_ptr<monero::monero_block>> confirmed;
  std::shared_ptr<monero::monero_block> pool;
  for (const std::shared_ptr<monero::monero_tx>& tx : txs) {
    if (tx == nullptr) continue;
    if (tx->m_block != nullptr && tx->m_block->m_height != boost::none) {
      std::shared_ptr<monero::monero_block>& block = confirmed[*tx->m_block->m_height];
      if (block == nullptr) {
        block = std::make_shared<monero::monero_block>();
        block->m_height = tx->m_block->m_height;
        block->m_timestamp = tx->m_block->m_timestamp;
        blocks.push_back(block);
      }
      block->m_txs.push_back(tx);
    } else {
      if (pool == nullptr) {
        pool = std::make_shared<monero::monero_block>();
        blocks.push_back(pool);
      }
      pool->m_txs.push_back(tx);
    }
  }
  return blocks;
}

// serializes txs as the blocks that hold them, {"blocks":[...]}, and releases them. The new blocks point to no parent, and they go when the
// call returns
char* dup_json_blocks_released(const std::vector<std::shared_ptr<monero::monero_tx>>& txs) {
  auto release_txs = epee::misc_utils::create_scope_leave_handler([&] { release_models(txs); });
  return dup_string("{\"blocks\":" + json_of_list(blocks_of_txs(txs)) + "}");
}

// converts monero-cpp's key image status to the C enum, which has the same values
monero_key_image_spent_status to_c_status(monero::monero_key_image_spent_status status) {
  return static_cast<monero_key_image_spent_status>(static_cast<int>(status));
}

// a listener that a wait registers to learn of the next block header. It lives on the stack of the wait, and the condition has a predicate,
// so a header that comes before the wait starts is not lost
class next_header_waiter : public monero::monero_daemon_listener {
public:
  void on_block_header(const std::shared_ptr<monero::monero_block_header>& header) override {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      header_ = header;
    }
    condition_.notify_all();
  }

  // returns the header if one came within the timeout, and a null pointer if not
  std::shared_ptr<monero::monero_block_header> wait(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(mutex_);
    condition_.wait_for(lock, timeout, [this] { return header_ != nullptr; });
    return header_;
  }

private:
  std::mutex mutex_;
  std::condition_variable condition_;
  std::shared_ptr<monero::monero_block_header> header_;
};

// removes a listener when the wait ends, whichever way. A destructor can't let remove_listener() throw
struct daemon_listener_removal {
  monero::monero_daemon_rpc& daemon;
  monero::monero_daemon_listener& listener;

  ~daemon_listener_removal() {
    try {
      daemon.remove_listener(listener);
    } catch (...) {
    }
  }
};

// forwards the daemon's block header notifications to the C callbacks of a listener
class listener_adapter : public monero::monero_daemon_listener {
public:
  monero_daemon_listener_callbacks callbacks = {};

  void on_block_header(const std::shared_ptr<monero::monero_block_header>& header) override {
    monero::monero_daemon_listener::on_block_header(header);
    if (callbacks.on_block_header == nullptr || !header) return;
    std::string json = header->serialize();
    callbacks.on_block_header(callbacks.user_data, json.c_str());
  }
};

} // namespace

struct monero_daemon_listener {
  listener_adapter adapter;
  std::weak_ptr<monero::monero_daemon_rpc> registered_with;
  std::weak_ptr<monero_c::daemon_listener_registry> registry;  // the list of the daemon that it is added to, set with registered_with
  std::mutex registration_mutex; // guards registered_with and registry, so the check and the registration in add_listener are one step
};

namespace {

// makes the handle and the list of the daemon say what the set of the daemon says about the listener, which is what decides if the daemon
// calls it. The add and the end of the removal both do it with the registration_mutex held, so one can't undo the other: a listener that is
// added while its removal waits for a callback is still tracked when the removal returns. Only the address of the adapter is compared, so a
// listener that another thread frees is never read
void track_listener(monero_daemon* daemon, monero_daemon_listener* listener) {
  if (daemon->rpc->get_listeners().count(&listener->adapter) != 0) {
    listener->registered_with = daemon->rpc;
    listener->registry = daemon->registry;
    daemon->registry->add(listener);
    return;
  }
  daemon->registry->remove(listener);
  if (listener->registered_with.lock() == daemon->rpc) {
    listener->registered_with.reset();
    listener->registry.reset();
  }
}

} // namespace

extern "C" {

// ------------------------------ CONNECTION ----------------------------------

monero_result monero_daemon_connect(const char* uri, const char* username, const char* password, const char* proxy_uri, const char* zmq_uri, uint32_t timeout_ms, monero_daemon** out_daemon) {
  reset_out(out_daemon);
  if (!require(out_daemon, "out_daemon")) return MONERO_ERROR;
  std::string uri_str = safe_str(uri);
  if (uri_str.empty()) { set_last_error("uri must not be empty", MONERO_ERROR_INVALID_ARGUMENT); return MONERO_ERROR; }
  return guard([&] {
    boost::optional<uint32_t> timeout;
    if (timeout_ms != 0) timeout = timeout_ms;
    std::unique_ptr<monero_daemon> daemon(new monero_daemon());
    daemon->rpc = std::make_shared<monero::monero_daemon_rpc>(uri_str, safe_str(username), safe_str(password), safe_str(proxy_uri), safe_str(zmq_uri), timeout);
    *out_daemon = daemon.release();
  });
}

monero_result monero_daemon_connect_with(::monero_rpc_connection* connection, monero_daemon** out_daemon) {
  reset_out(out_daemon);
  if (!require(connection, "connection") || !require(out_daemon, "out_daemon")) return MONERO_ERROR;
  return guard([&] {
    std::unique_ptr<monero_daemon> daemon(new monero_daemon());
    daemon->rpc = std::make_shared<monero::monero_daemon_rpc>(monero_c::connection_of(connection));
    *out_daemon = daemon.release();
  });
}

void monero_daemon_free(monero_daemon* daemon) {
  delete daemon;
}

monero_result monero_daemon_get_rpc_connection(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(daemon->rpc->get_rpc_connection()->serialize()); });
}

monero_result monero_daemon_set_poll_period(monero_daemon* daemon, uint64_t period_ms) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] {
    check_period_ms(period_ms);
    daemon->rpc->set_poll_period_in_ms(period_ms);
  });
}

// -------------------------------- LISTENERS ---------------------------------

monero_result monero_daemon_listener_create(const monero_daemon_listener_callbacks* callbacks, monero_daemon_listener** out_listener) {
  reset_out(out_listener);
  if (!require(callbacks, "callbacks") || !require(out_listener, "out_listener")) return MONERO_ERROR;
  return guard([&] {
    std::unique_ptr<monero_daemon_listener> listener(new monero_daemon_listener());
    listener->adapter.callbacks = monero_c::copy_callbacks(*callbacks, offsetof(monero_daemon_listener_callbacks, user_data) + sizeof(void*));
    *out_listener = listener.release();
  });
}

void monero_daemon_listener_free(monero_daemon_listener* listener) {
  if (listener == nullptr) return;
  std::shared_ptr<monero::monero_daemon_rpc> rpc;
  std::shared_ptr<monero_c::daemon_listener_registry> registry;
  {
    std::lock_guard<std::mutex> lock(listener->registration_mutex);
    rpc = listener->registered_with.lock();
    registry = listener->registry.lock();
  }
  if (rpc) {
    try {
      rpc->remove_listener(listener->adapter);
    } catch (...) {
      // release the listener either way, since the caller can't act on a failed removal
    }
  }
  if (registry) registry->remove(listener);
  delete listener;
}

monero_result monero_daemon_add_listener(monero_daemon* daemon, monero_daemon_listener* listener) {
  if (!require(daemon, "daemon") || !require(listener, "listener")) return MONERO_ERROR;
  return guard([&] {
    // free unregisters from one daemon only, so a listener can't be registered with two
    std::lock_guard<std::mutex> lock(listener->registration_mutex);
    std::shared_ptr<monero::monero_daemon_rpc> current = listener->registered_with.lock();
    // remove_listeners() of that daemon leaves the link of the listener as it was, so the set of the daemon says if it still holds it
    if (current && current != daemon->rpc && current->get_listeners().count(&listener->adapter) != 0) throw std::runtime_error("listener is already registered with another daemon");
    // monero-cpp inserts the listener before it starts the poller, so the daemon can hold it when this fails: it is tracked either way
    std::exception_ptr failure;
    try {
      daemon->rpc->add_listener(listener->adapter);
    } catch (...) {
      failure = std::current_exception();
    }
    track_listener(daemon, listener);
    if (failure) std::rethrow_exception(failure);
  });
}

monero_result monero_daemon_remove_listener(monero_daemon* daemon, monero_daemon_listener* listener) {
  if (!require(daemon, "daemon") || !require(listener, "listener")) return MONERO_ERROR;
  return guard([&] {
    // remove_listener waits for callbacks, so the lock is not held over it: a callback can call this function for its own listener, and
    // the lock would then wait for the callback and the callback for the lock
    std::exception_ptr failure;
    try {
      daemon->rpc->remove_listener(listener->adapter);
    } catch (...) {
      failure = std::current_exception();
    }
    {
      // another thread can add the listener again during the wait, and then the daemon holds it and the add has recorded it
      std::lock_guard<std::mutex> lock(listener->registration_mutex);
      track_listener(daemon, listener);
    }
    if (failure) std::rethrow_exception(failure);
  });
}

monero_result monero_daemon_get_listeners(monero_daemon* daemon, monero_daemon_listener*** out_listeners, size_t* out_count) {
  reset_out(out_listeners);
  reset_out(out_count);
  if (!require(daemon, "daemon") || !require(out_listeners, "out_listeners") || !require(out_count, "out_count")) return MONERO_ERROR;
  return guard([&] { *out_listeners = dup_array(daemon->registry->copy(), out_count); });
}

monero_result monero_daemon_remove_listeners(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] {
    daemon->rpc->remove_listeners();
    daemon->registry->clear();
  });
}

// ---------------------------------- GENERAL ---------------------------------

monero_result monero_daemon_get_version(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_value(daemon->rpc->get_version()); });
}

monero_result monero_daemon_is_connected(monero_daemon* daemon, bool* out_connected) {
  if (!require(daemon, "daemon") || !require(out_connected, "out_connected")) return MONERO_ERROR;
  return guard([&] { *out_connected = daemon->rpc->is_connected(); });
}

monero_result monero_daemon_is_trusted(monero_daemon* daemon, bool* out_trusted) {
  if (!require(daemon, "daemon") || !require(out_trusted, "out_trusted")) return MONERO_ERROR;
  return guard([&] { *out_trusted = daemon->rpc->is_trusted(); });
}

monero_result monero_daemon_get_height(monero_daemon* daemon, uint64_t* out_height) {
  if (!require(daemon, "daemon") || !require(out_height, "out_height")) return MONERO_ERROR;
  return guard([&] { *out_height = daemon->rpc->get_height(); });
}

monero_result monero_daemon_get_block_hash(monero_daemon* daemon, uint64_t height, char** out_hash) {
  reset_out(out_hash);
  if (!require(daemon, "daemon") || !require(out_hash, "out_hash")) return MONERO_ERROR;
  return guard([&] { *out_hash = dup_string(daemon->rpc->get_block_hash(height)); });
}

monero_result monero_daemon_get_info(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_info()); });
}

monero_result monero_daemon_get_sync_info(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_sync_info()); });
}

monero_result monero_daemon_get_network_stats(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_network_stats()); });
}

monero_result monero_daemon_get_hard_fork_info(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_hard_fork_info()); });
}

monero_result monero_daemon_get_alt_chains(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_alt_chains())); });
}

monero_result monero_daemon_get_alt_block_hashes(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_strings(daemon->rpc->get_alt_block_hashes())); });
}

// ---------------------------------- MINING ----------------------------------

monero_result monero_daemon_get_block_template(monero_daemon* daemon, const char* wallet_address, const int32_t* reserve_size, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_block_template(safe_str(wallet_address), optional_of(reserve_size))); });
}

monero_result monero_daemon_get_miner_data(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_miner_data()); });
}

monero_result monero_daemon_calculate_pow(monero_daemon* daemon, uint32_t major_version, uint64_t height, const char* block_blob, const char* seed_hash, char** out_pow_hash) {
  reset_out(out_pow_hash);
  if (!require(daemon, "daemon") || !require(out_pow_hash, "out_pow_hash")) return MONERO_ERROR;
  return guard([&] { *out_pow_hash = dup_string(daemon->rpc->calculate_pow(major_version, height, safe_str(block_blob), safe_str(seed_hash))); });
}

monero_result monero_daemon_add_auxiliary_pow(monero_daemon* daemon, const char* block_template_blob, const char* aux_pow_json, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    *out_json = dup_json(daemon->rpc->add_auxiliary_pow(safe_str(block_template_blob), parse_list<monero::monero_auxiliary_pow>(safe_str(aux_pow_json))));
  });
}

monero_result monero_daemon_get_mining_status(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_mining_status()); });
}

monero_result monero_daemon_start_mining(monero_daemon* daemon, const char* address, const uint64_t* num_threads, const bool* is_background, const bool* ignore_battery) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->start_mining(safe_str(address), optional_of(num_threads), optional_of(is_background), optional_of(ignore_battery)); });
}

monero_result monero_daemon_stop_mining(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->stop_mining(); });
}

monero_result monero_daemon_generate_blocks(monero_daemon* daemon, const char* wallet_address, uint64_t num_blocks, const char* prev_block_hash, const uint32_t* starting_nonce, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    boost::optional<std::string> prev_hash;
    if (prev_block_hash != nullptr) prev_hash = std::string(prev_block_hash);
    *out_json = dup_json(daemon->rpc->generate_blocks(safe_str(wallet_address), num_blocks, prev_hash, optional_of(starting_nonce)));
  });
}

monero_result monero_daemon_submit_block(monero_daemon* daemon, const char* block_blob) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->submit_block(safe_str(block_blob)); });
}

monero_result monero_daemon_submit_blocks(monero_daemon* daemon, const char* const* block_blobs, size_t num_block_blobs) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->submit_blocks(string_array(block_blobs, num_block_blobs, "block_blobs")); });
}

// ----------------------------------- BLOCKS ---------------------------------

monero_result monero_daemon_get_last_block_header(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_last_block_header()); });
}

monero_result monero_daemon_get_block_header_by_hash(monero_daemon* daemon, const char* block_hash, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_block_header_by_hash(safe_str(block_hash))); });
}

monero_result monero_daemon_get_block_header_by_height(monero_daemon* daemon, uint64_t height, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_block_header_by_height(height)); });
}

monero_result monero_daemon_get_block_headers_by_range(monero_daemon* daemon, uint64_t start_height, uint64_t end_height, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_block_headers_by_range(start_height, end_height))); });
}

monero_result monero_daemon_get_block_by_hash(monero_daemon* daemon, const char* block_hash, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_released(daemon->rpc->get_block_by_hash(safe_str(block_hash))); });
}

monero_result monero_daemon_get_blocks_by_hash(monero_daemon* daemon, const char* const* block_hashes, size_t num_block_hashes, uint64_t start_height, bool prune, uint64_t max_block_count, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    auto result = daemon->rpc->get_blocks_by_hash(string_array(block_hashes, num_block_hashes, "block_hashes"), start_height, prune, max_block_count);
    auto release_result = epee::misc_utils::create_scope_leave_handler([&] { if (result != nullptr) release_models(result->m_blocks); });
    *out_json = dup_json(result);
  });
}

monero_result monero_daemon_get_block_by_height(monero_daemon* daemon, uint64_t height, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_released(daemon->rpc->get_block_by_height(height)); });
}

monero_result monero_daemon_get_blocks_by_height(monero_daemon* daemon, const uint64_t* heights, size_t num_heights, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_list_released(daemon->rpc->get_blocks_by_height(array_of(heights, num_heights, "heights"))); });
}

monero_result monero_daemon_get_blocks_by_range(monero_daemon* daemon, const uint64_t* start_height, const uint64_t* end_height, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    uint64_t start = start_height != nullptr ? *start_height : 0;
    if (end_height != nullptr && *end_height >= start && *end_height - start >= MAX_BLOCKS_BY_RANGE) {
      throw std::invalid_argument("range is longer than " + std::to_string(MAX_BLOCKS_BY_RANGE) + " blocks, use monero_daemon_get_blocks_by_range_chunked()");
    }
    *out_json = dup_json_list_released(daemon->rpc->get_blocks_by_range(optional_of(start_height), optional_of(end_height)));
  });
}

monero_result monero_daemon_get_blocks_by_range_chunked(monero_daemon* daemon, const uint64_t* start_height, const uint64_t* end_height, const uint64_t* max_chunk_size, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    *out_json = dup_json_list_released(daemon->rpc->get_blocks_by_range_chunked(optional_of(start_height), optional_of(end_height), optional_of(max_chunk_size)));
  });
}

monero_result monero_daemon_get_block_hashes(monero_daemon* daemon, const char* const* block_hashes, size_t num_block_hashes, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_block_hashes(string_array(block_hashes, num_block_hashes, "block_hashes"))); });
}

monero_result monero_daemon_wait_for_next_block_header(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->wait_for_next_block_header()); });
}

monero_result monero_daemon_wait_for_next_block_header_timeout(monero_daemon* daemon, uint32_t timeout_ms, char** out_json, bool* out_timed_out) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json") || !require(out_timed_out, "out_timed_out")) return MONERO_ERROR;
  return guard([&] {
    check_timeout_ms(timeout_ms);
    next_header_waiter waiter;
    daemon->rpc->add_listener(waiter);
    daemon_listener_removal removal{*daemon->rpc, waiter};
    std::shared_ptr<monero::monero_block_header> header = waiter.wait(std::chrono::milliseconds(timeout_ms));
    if (header != nullptr) *out_json = dup_json(header);
    *out_timed_out = header == nullptr;
  });
}

// ---------------------------- TRANSACTIONS ----------------------------------

monero_result monero_daemon_get_tx(monero_daemon* daemon, const char* tx_hash, bool prune, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    std::shared_ptr<monero::monero_tx> tx = daemon->rpc->get_tx(safe_str(tx_hash), prune);
    if (tx != nullptr) *out_json = dup_json_blocks_released({tx});
  });
}

monero_result monero_daemon_get_txs(monero_daemon* daemon, const char* const* tx_hashes, size_t num_tx_hashes, bool prune, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_blocks_released(daemon->rpc->get_txs(string_array(tx_hashes, num_tx_hashes, "tx_hashes"), prune)); });
}

monero_result monero_daemon_get_tx_hex(monero_daemon* daemon, const char* tx_hash, bool prune, char** out_tx_hex) {
  reset_out(out_tx_hex);
  if (!require(daemon, "daemon") || !require(out_tx_hex, "out_tx_hex")) return MONERO_ERROR;
  return guard([&] {
    boost::optional<std::string> hex = daemon->rpc->get_tx_hex(safe_str(tx_hash), prune);
    *out_tx_hex = hex ? dup_string(*hex) : nullptr;
  });
}

monero_result monero_daemon_get_tx_hexes(monero_daemon* daemon, const char* const* tx_hashes, size_t num_tx_hashes, bool prune, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_strings(daemon->rpc->get_tx_hexes(string_array(tx_hashes, num_tx_hashes, "tx_hashes"), prune))); });
}

monero_result monero_daemon_get_miner_tx_sum(monero_daemon* daemon, uint64_t height, uint64_t num_blocks, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_miner_tx_sum(height, num_blocks)); });
}

monero_result monero_daemon_get_fee_estimate(monero_daemon* daemon, uint64_t grace_blocks, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_fee_estimate(grace_blocks)); });
}

monero_result monero_daemon_submit_tx_hex(monero_daemon* daemon, const char* tx_hex, bool do_not_relay, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->submit_tx_hex(safe_str(tx_hex), do_not_relay)); });
}

monero_result monero_daemon_relay_tx_by_hash(monero_daemon* daemon, const char* tx_hash) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->relay_tx_by_hash(safe_str(tx_hash)); });
}

monero_result monero_daemon_relay_txs_by_hash(monero_daemon* daemon, const char* const* tx_hashes, size_t num_tx_hashes) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->relay_txs_by_hash(string_array(tx_hashes, num_tx_hashes, "tx_hashes")); });
}

// -------------------------------- TX POOL -----------------------------------

monero_result monero_daemon_get_tx_pool(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json_blocks_released(daemon->rpc->get_tx_pool()); });
}

monero_result monero_daemon_get_tx_pool_hashes(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_strings(daemon->rpc->get_tx_pool_hashes())); });
}

monero_result monero_daemon_get_tx_pool_backlog(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_backlog(daemon->rpc->get_tx_pool_backlog())); });
}

monero_result monero_daemon_get_tx_pool_stats(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_tx_pool_stats()); });
}

monero_result monero_daemon_flush_tx_pool(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->flush_tx_pool(); });
}

monero_result monero_daemon_flush_tx_pool_hashes(monero_daemon* daemon, const char* const* tx_hashes, size_t num_tx_hashes) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->flush_tx_pool(string_array(tx_hashes, num_tx_hashes, "tx_hashes")); });
}

monero_result monero_daemon_flush_tx_pool_hash(monero_daemon* daemon, const char* tx_hash) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->flush_tx_pool(safe_str(tx_hash)); });
}

// --------------------------- KEY IMAGES AND OUTPUTS -------------------------

monero_result monero_daemon_get_key_image_spent_status(monero_daemon* daemon, const char* key_image, monero_key_image_spent_status* out_status) {
  if (!require(daemon, "daemon") || !require(out_status, "out_status")) return MONERO_ERROR;
  return guard([&] { *out_status = to_c_status(daemon->rpc->get_key_image_spent_status(safe_str(key_image))); });
}

monero_result monero_daemon_get_key_image_spent_statuses(monero_daemon* daemon, const char* const* key_images, size_t num_key_images, monero_key_image_spent_status** out_statuses, size_t* out_count) {
  reset_out(out_statuses);
  reset_out(out_count);
  if (!require(daemon, "daemon") || !require(out_statuses, "out_statuses") || !require(out_count, "out_count")) return MONERO_ERROR;
  return guard([&] {
    std::vector<monero_key_image_spent_status> statuses;
    for (monero::monero_key_image_spent_status status : daemon->rpc->get_key_image_spent_statuses(string_array(key_images, num_key_images, "key_images"))) {
      statuses.push_back(to_c_status(status));
    }
    *out_statuses = dup_array(statuses, out_count);
  });
}

monero_result monero_daemon_get_output_indices(monero_daemon* daemon, const char* tx_hash, uint64_t** out_indices, size_t* out_count) {
  reset_out(out_indices);
  reset_out(out_count);
  if (!require(daemon, "daemon") || !require(out_indices, "out_indices") || !require(out_count, "out_count")) return MONERO_ERROR;
  return guard([&] { *out_indices = dup_array(daemon->rpc->get_output_indices(safe_str(tx_hash)), out_count); });
}

monero_result monero_daemon_get_outputs(monero_daemon* daemon, const char* outputs_json, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    std::vector<monero::monero_output> outputs;
    for (const auto& output : parse_list<monero::monero_output>(safe_str(outputs_json))) outputs.push_back(*output);
    // the outputs come in their txs and the txs in their blocks, so the program gets the hash, the locked flag and the height of each one
    std::vector<std::shared_ptr<monero::monero_tx>> txs;
    std::set<const monero::monero_tx*> seen;
    for (const std::shared_ptr<monero::monero_output>& output : daemon->rpc->get_outputs(outputs)) {
      if (output != nullptr && output->m_tx != nullptr && seen.insert(output->m_tx.get()).second) txs.push_back(output->m_tx);
    }
    *out_json = dup_json_blocks_released(txs);
  });
}

monero_result monero_daemon_get_output_histogram(monero_daemon* daemon, const uint64_t* amounts, size_t num_amounts, const int32_t* min_count, const int32_t* max_count, const bool* is_unlocked, const int32_t* recent_cutoff, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    *out_json = dup_string(json_of_list(daemon->rpc->get_output_histogram(array_of(amounts, num_amounts, "amounts"), optional_of(min_count), optional_of(max_count), optional_of(is_unlocked), optional_of(recent_cutoff))));
  });
}

monero_result monero_daemon_get_output_distribution(monero_daemon* daemon, const uint64_t* amounts, size_t num_amounts, const bool* is_cumulative, const uint64_t* start_height, const uint64_t* end_height, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    *out_json = dup_string(json_of_list(daemon->rpc->get_output_distribution(array_of(amounts, num_amounts, "amounts"), optional_of(is_cumulative), optional_of(start_height), optional_of(end_height))));
  });
}

// ---------------------------------- BANDWIDTH -------------------------------

monero_result monero_daemon_get_download_limit(monero_daemon* daemon, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->get_download_limit(); });
}

monero_result monero_daemon_set_download_limit(monero_daemon* daemon, int32_t limit, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->set_download_limit(limit); });
}

monero_result monero_daemon_reset_download_limit(monero_daemon* daemon, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->reset_download_limit(); });
}

monero_result monero_daemon_get_upload_limit(monero_daemon* daemon, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->get_upload_limit(); });
}

monero_result monero_daemon_set_upload_limit(monero_daemon* daemon, int32_t limit, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->set_upload_limit(limit); });
}

monero_result monero_daemon_reset_upload_limit(monero_daemon* daemon, int32_t* out_limit) {
  if (!require(daemon, "daemon") || !require(out_limit, "out_limit")) return MONERO_ERROR;
  return guard([&] { *out_limit = daemon->rpc->reset_upload_limit(); });
}

// ----------------------------------- PEERS ----------------------------------

monero_result monero_daemon_get_peers(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_peers())); });
}

monero_result monero_daemon_get_known_peers(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_known_peers())); });
}

monero_result monero_daemon_get_public_peers(monero_daemon* daemon, bool include_offline, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_public_peers(include_offline))); });
}

monero_result monero_daemon_set_outgoing_peer_limit(monero_daemon* daemon, int32_t limit) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_outgoing_peer_limit(limit); });
}

monero_result monero_daemon_set_incoming_peer_limit(monero_daemon* daemon, int32_t limit) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_incoming_peer_limit(limit); });
}

monero_result monero_daemon_get_peer_bans(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_string(json_of_list(daemon->rpc->get_peer_bans())); });
}

monero_result monero_daemon_set_peer_bans(monero_daemon* daemon, const char* bans_json) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_peer_bans(parse_list<monero::monero_ban>(safe_str(bans_json))); });
}

monero_result monero_daemon_set_peer_ban(monero_daemon* daemon, const char* ban_json) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] {
    std::string json = safe_str(ban_json);
    check_json_depth(json);
    daemon->rpc->set_peer_ban(gen_utils::deserialize<monero::monero_ban>(json));
  });
}

monero_result monero_daemon_get_peer_ban(monero_daemon* daemon, const char* address, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->get_peer_ban(safe_str(address))); });
}

// ----------------------------------- ADMIN ----------------------------------

monero_result monero_daemon_prune_blockchain(monero_daemon* daemon, bool check, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->prune_blockchain(check)); });
}

monero_result monero_daemon_save_blockchain(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->save_blockchain(); });
}

monero_result monero_daemon_pop_blocks(monero_daemon* daemon, uint64_t num_blocks, uint64_t* out_height) {
  if (!require(daemon, "daemon") || !require(out_height, "out_height")) return MONERO_ERROR;
  return guard([&] { *out_height = daemon->rpc->pop_blocks(num_blocks); });
}

monero_result monero_daemon_flush_cache(monero_daemon* daemon, bool bad_blocks) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->flush_cache(bad_blocks); });
}

monero_result monero_daemon_set_bootstrap_daemon(monero_daemon* daemon, const char* address, const char* username, const char* password, const char* proxy) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_bootstrap_daemon(safe_str(address), safe_str(username), safe_str(password), safe_str(proxy)); });
}

monero_result monero_daemon_remove_bootstrap_daemon(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->remove_bootstrap_daemon(); });
}

monero_result monero_daemon_set_log_hash_rate(monero_daemon* daemon, bool is_visible) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_log_hash_rate(is_visible); });
}

monero_result monero_daemon_set_log_level(monero_daemon* daemon, int32_t level) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->set_log_level(level); });
}

monero_result monero_daemon_set_log_categories(monero_daemon* daemon, const char* categories, char** out_categories) {
  reset_out(out_categories);
  if (!require(daemon, "daemon") || !require(out_categories, "out_categories")) return MONERO_ERROR;
  return guard([&] { *out_categories = dup_string(daemon->rpc->set_log_categories(safe_str(categories))); });
}

monero_result monero_daemon_check_for_update(monero_daemon* daemon, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->check_for_update()); });
}

monero_result monero_daemon_download_update(monero_daemon* daemon, const char* path, char** out_json) {
  reset_out(out_json);
  if (!require(daemon, "daemon") || !require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] { *out_json = dup_json(daemon->rpc->download_update(safe_str(path))); });
}

monero_result monero_daemon_stop(monero_daemon* daemon) {
  if (!require(daemon, "daemon")) return MONERO_ERROR;
  return guard([&] { daemon->rpc->stop(); });
}

} // extern "C"
