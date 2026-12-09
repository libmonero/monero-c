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
 *
 * Parts of this file are originally copyright (c) woodser
 *
 * Parts of this file are originally copyright (c) 2014-2019, The Monero Project
 *
 * Redistribution and use in source and binary forms, with or without modification, are
 * permitted provided that the following conditions are met:
 *
 * All rights reserved.
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other
 *    materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be
 *    used to endorse or promote products derived from this software without specific
 *    prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
 * THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * Parts of this file are originally copyright (c) 2012-2013 The Cryptonote developers
 */

#include "monero_c_utils.h"
#include "common/monero_c_common.h"
#include "common/monero_error.h"
#include "utils/monero_utils.h"
#include "crypto/hash.h"
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>

// get_default_ringdb_path() of monero-cpp is defined in monero_wallet_full.cpp, which exports it and has no header for it
namespace monero {
std::string get_default_ringdb_path(cryptonote::network_type nettype);
}

namespace {

using monero_c::check_json_depth;
using monero_c::check_mnemonic_length;
using monero_c::MAX_MNEMONIC_LENGTH;
using monero_c::dup_buffer;
using monero_c::dup_string;
using monero_c::guard;
using monero_c::network_of;
using monero_c::require;
using monero_c::reset_out;
using monero_c::safe_str;
using monero_c::to_network_type;

// runs one of the validate_ functions of monero-cpp. They exist to say whether the text of a caller is good, so a failure of one is an
// invalid argument, whatever exception monero-cpp throws, and the message stays the same
template <class F>
void validate(F&& fn) {
  try {
    fn();
  } catch (const monero::monero_error& e) {
    throw std::invalid_argument(e.what());
  } catch (const std::runtime_error& e) {
    throw std::invalid_argument(e.what());
  }
}

// the logging of monero-project is one global state, and two threads that change it together crash
std::mutex& logging_mutex() {
  static std::mutex mutex;
  return mutex;
}

std::string safe_bin(const uint8_t* data, size_t len) {
  return data ? std::string(reinterpret_cast<const char*>(data), len) : std::string();
}

using binary_to_json_fn = void (*)(const std::string&, std::string&);

// shared by the monero_utils_binary*_to_json wrappers below, which differ
// only in which monero_utils converter they call
monero_result binary_to_json_impl(binary_to_json_fn fn, const uint8_t* data, size_t len, char** out_json) {
  reset_out(out_json);
  if (!require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    std::string json;
    fn(safe_bin(data, len), json);
    *out_json = dup_string(json);
  });
}

} // namespace

extern "C" {

// ---------------------------- ERROR / MEMORY --------------------------------

const char* monero_last_error(void) {
  return monero_c::last_error().c_str();
}

monero_error_code monero_last_error_code(void) {
  return monero_c::last_error_code();
}

int32_t monero_last_error_rpc_code(void) {
  return monero_c::last_rpc_code();
}

void monero_utils_free(void* ptr) {
  std::free(ptr);
}

void monero_utils_free_secret(char* secret) {
  if (secret == nullptr) return;
  monero_c::wipe(secret, std::strlen(secret)); // flawfinder: ignore
  std::free(secret);
}

// ---------------------------------- VERSION ---------------------------------

monero_result monero_utils_get_abi_version(uint32_t* out_major, uint32_t* out_minor, uint32_t* out_patch) {
  if (!require(out_major, "out_major") || !require(out_minor, "out_minor") || !require(out_patch, "out_patch")) return MONERO_ERROR;
  *out_major = MONERO_C_ABI_VERSION_MAJOR;
  *out_minor = MONERO_C_ABI_VERSION_MINOR;
  *out_patch = MONERO_C_ABI_VERSION_PATCH;
  return MONERO_OK;
}

// --------------------------------- LOGGING ----------------------------------

void monero_utils_set_log_level(int32_t level) {
  std::lock_guard<std::mutex> lock(logging_mutex());
  monero_utils::set_log_level(static_cast<int>(level));
}

void monero_utils_set_log_categories(const char* categories) {
  std::lock_guard<std::mutex> lock(logging_mutex());
  monero_utils::set_log_categories(safe_str(categories));
}

void monero_utils_configure_logging(const char* path, bool console) {
  std::lock_guard<std::mutex> lock(logging_mutex());
  monero_utils::configure_logging(safe_str(path), console);
}

// -------------------------------- VALIDATION --------------------------------

bool monero_utils_is_valid_address(const char* address, int32_t network_type) {
  monero_network_type nt;
  if (!to_network_type(network_type, nt)) return false;
  return monero_utils::is_valid_address(safe_str(address), nt);
}

bool monero_utils_is_valid_private_view_key(const char* private_view_key) {
  return monero_utils::is_valid_private_view_key(safe_str(private_view_key));
}

bool monero_utils_is_valid_private_spend_key(const char* private_spend_key) {
  return monero_utils::is_valid_private_spend_key(safe_str(private_spend_key));
}

bool monero_utils_is_valid_public_view_key(const char* public_view_key) {
  return monero_utils::is_valid_public_view_key(safe_str(public_view_key));
}

bool monero_utils_is_valid_public_spend_key(const char* public_spend_key) {
  return monero_utils::is_valid_public_spend_key(safe_str(public_spend_key));
}

bool monero_utils_is_valid_payment_id(const char* payment_id) {
  return monero_utils::is_valid_payment_id(safe_str(payment_id));
}

bool monero_utils_is_valid_mnemonic(const char* mnemonic, const char* language) {
  std::string text = safe_str(mnemonic);
  return text.size() <= MAX_MNEMONIC_LENGTH && monero_utils::is_valid_mnemonic(text, safe_str(language));
}

bool monero_utils_is_valid_language(const char* language) {
  return monero_utils::is_valid_language(safe_str(language));
}

monero_result monero_utils_validate_address(const char* address, int32_t network_type) {
  return guard([&] { validate([&] { monero_utils::validate_address(safe_str(address), network_of<monero_network_type>(network_type)); }); });
}

monero_result monero_utils_validate_private_view_key(const char* private_view_key) {
  return guard([&] { validate([&] { monero_utils::validate_private_view_key(safe_str(private_view_key)); }); });
}

monero_result monero_utils_validate_private_spend_key(const char* private_spend_key) {
  return guard([&] { validate([&] { monero_utils::validate_private_spend_key(safe_str(private_spend_key)); }); });
}

monero_result monero_utils_validate_public_view_key(const char* public_view_key) {
  return guard([&] { validate([&] { monero_utils::validate_public_view_key(safe_str(public_view_key)); }); });
}

monero_result monero_utils_validate_public_spend_key(const char* public_spend_key) {
  return guard([&] { validate([&] { monero_utils::validate_public_spend_key(safe_str(public_spend_key)); }); });
}

monero_result monero_utils_validate_payment_id(const char* payment_id) {
  return guard([&] { validate([&] { monero_utils::validate_payment_id(safe_str(payment_id)); }); });
}

monero_result monero_utils_validate_mnemonic(const char* mnemonic, const char* language) {
  return guard([&] {
    std::string text = safe_str(mnemonic);
    check_mnemonic_length(text);
    validate([&] { monero_utils::validate_mnemonic(text, safe_str(language)); });
  });
}

// --------------------------- INTEGRATED ADDRESS / URIS ----------------------

monero_result monero_utils_get_integrated_address(int32_t network_type, const char* standard_address, const char* payment_id, char** out_json) {
  reset_out(out_json);
  if (!require(out_json, "out_json")) return MONERO_ERROR;
  return guard([&] {
    monero_network_type nt = network_of<monero_network_type>(network_type);
    monero_integrated_address addr = monero_utils::get_integrated_address(nt, safe_str(standard_address), safe_str(payment_id));
    *out_json = dup_string(addr.serialize());
  });
}

monero_result monero_utils_get_payment_uri(const char* tx_config_json, int32_t network_type, char** out_uri) {
  reset_out(out_uri);
  if (!require(out_uri, "out_uri")) return MONERO_ERROR;
  return guard([&] {
    monero_network_type nt = network_of<monero_network_type>(network_type);
    std::string json = safe_str(tx_config_json);
    check_json_depth(json);
    std::shared_ptr<monero_tx_config> config = monero_tx_config::deserialize(json);
    *out_uri = dup_string(monero_utils::get_payment_uri(*config, nt));
  });
}

monero_result monero_utils_parse_payment_uri(const char* uri, int32_t network_type, char** out_tx_config_json) {
  reset_out(out_tx_config_json);
  if (!require(out_tx_config_json, "out_tx_config_json")) return MONERO_ERROR;
  return guard([&] {
    monero_network_type nt = network_of<monero_network_type>(network_type);
    std::shared_ptr<monero_tx_config> config = monero_utils::parse_payment_uri(safe_str(uri), nt);
    *out_tx_config_json = dup_string(config->serialize());
  });
}

// ----------------------------- JSON / BINARY RPC ----------------------------

monero_result monero_utils_json_to_binary(const char* json, uint8_t** out_data, size_t* out_len) {
  reset_out(out_data);
  reset_out(out_len);
  if (!require(out_data, "out_data") || !require(out_len, "out_len")) return MONERO_ERROR;
  return guard([&] {
    std::string text = safe_str(json);
    check_json_depth(text);
    std::string bin;
    monero_utils::json_to_binary(text, bin);
    *out_data = dup_buffer(bin, out_len);
  });
}

monero_result monero_utils_binary_to_json(const uint8_t* data, size_t len, char** out_json) {
  return binary_to_json_impl(monero_utils::binary_to_json, data, len, out_json);
}

monero_result monero_utils_binary_blocks_to_json(const uint8_t* data, size_t len, char** out_json) {
  return binary_to_json_impl(monero_utils::binary_blocks_to_json, data, len, out_json);
}

monero_result monero_utils_binary_blocks_fast_to_json(const uint8_t* data, size_t len, char** out_json) {
  return binary_to_json_impl(monero_utils::binary_blocks_fast_to_json, data, len, out_json);
}

// -------------------------------- AMOUNTS / IDS -----------------------------

monero_result monero_utils_xmr_to_atomic_units(double amount_xmr, uint64_t* out_atomic_units) {
  if (!require(out_atomic_units, "out_atomic_units")) return MONERO_ERROR;
  return guard([&] { *out_atomic_units = monero_utils::xmr_to_atomic_units(amount_xmr); });
}

double monero_utils_atomic_units_to_xmr(uint64_t amount_atomic_units) {
  return monero_utils::atomic_units_to_xmr(amount_atomic_units);
}

bool monero_utils_parse_payment_id_long(const char* payment_id_str, uint8_t out_payment_id[32]) {
  static_assert(sizeof(crypto::hash) == 32, "crypto::hash is expected to be 32 bytes");
  crypto::hash h;
  if (!monero_utils::parse_payment_id_long(safe_str(payment_id_str), h)) return false;
  if (out_payment_id != nullptr) std::memcpy(out_payment_id, &h, sizeof(h)); // flawfinder: ignore
  return true;
}

bool monero_utils_parse_payment_id_short(const char* payment_id_str, uint8_t out_payment_id[8]) {
  static_assert(sizeof(crypto::hash8) == 8, "crypto::hash8 is expected to be 8 bytes");
  crypto::hash8 h;
  if (!monero_utils::parse_payment_id_short(safe_str(payment_id_str), h)) return false;
  if (out_payment_id != nullptr) std::memcpy(out_payment_id, &h, sizeof(h)); // flawfinder: ignore
  return true;
}

// monero-cpp only exposes parse_payment_id_long/short, which return a bool and an out-ref.
// the is_valid_ and validate_ wrappers match the checks of downstream bindings such as
// monero-python's PyMoneroUtils, including the "Invalid {long,short} payment id" messages

bool monero_utils_is_valid_payment_id_long(const char* payment_id_str) {
  crypto::hash h;
  return monero_utils::parse_payment_id_long(safe_str(payment_id_str), h);
}

bool monero_utils_is_valid_payment_id_short(const char* payment_id_str) {
  crypto::hash8 h;
  return monero_utils::parse_payment_id_short(safe_str(payment_id_str), h);
}

monero_result monero_utils_validate_payment_id_long(const char* payment_id_str) {
  return guard([&] {
    crypto::hash h;
    if (!monero_utils::parse_payment_id_long(safe_str(payment_id_str), h)) throw std::invalid_argument("Invalid long payment id");
  });
}

monero_result monero_utils_validate_payment_id_short(const char* payment_id_str) {
  return guard([&] {
    crypto::hash8 h;
    if (!monero_utils::parse_payment_id_short(safe_str(payment_id_str), h)) throw std::invalid_argument("Invalid short payment id");
  });
}

int32_t monero_utils_get_ring_size(void) {
  return monero_utils::RING_SIZE;
}

// ----------------------------------- PATHS ----------------------------------

monero_result monero_utils_get_default_ringdb_path(int32_t network_type, char** out_path) {
  reset_out(out_path);
  if (!require(out_path, "out_path")) return MONERO_ERROR;
  return guard([&] {
    monero_network_type nt = network_of<monero_network_type>(network_type);
    *out_path = dup_string(monero::get_default_ringdb_path(static_cast<cryptonote::network_type>(nt)));
  });
}

} // extern "C"
