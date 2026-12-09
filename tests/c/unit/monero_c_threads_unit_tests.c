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

#include "monero_c_test.h"

#if defined(_WIN32)

int main(void) {
  printf("skipped: the thread tests run on POSIX systems only\n");
  return EXIT_SUCCESS;
}

#else

#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

// what the library promises for several threads: the functions that take no handle can be called from any thread, each thread has its own
// last error, handles that are not shared don't interfere, and the handles that the headers call safe to share are. Run it under
// ThreadSanitizer to look for data races in monero-c itself (the static libraries of monero-project aren't instrumented)

#define THREADS 6
#define MAINNET MONERO_UTILS_NETWORK_MAINNET
#define PASSWORD "password"
#define SEED "vortex degrees outbreak teeming gimmick school rounded tonic observant injury leech ought problems ahead upcoming ledge textbook cigar atrium trash dunes eavesdrop dullness evolved vortex"
#define ADDRESS "48W9YHwPzRz9aPTeXCA6kmSpW6HsvmWx578jj3of2gT3JwZzwTf33amESBoNDkL6SVK34Q2HTKqgYbGyE1hBws3wCrcBDR2"
#define VIEW_KEY "e8c2288181bad9ec410d7322efd65f663c6da57bd1d1198636278a039743a600"
#define CLOSED_PORT "{\"uri\":\"http://127.0.0.1:1\",\"timeoutMs\":1000}"

// the threads count what they check, and add it to the totals after they have joined
typedef struct worker {
  int index;
  int checks;
  int failures;
  void* shared;  // what the threads of a test share, if anything
} worker;

#define WORKER_CHECK(w, cond) do { \
  (w)->checks++; \
  if (!(cond)) { \
    (w)->failures++; \
    fprintf(stderr, "FAIL %s:%d (thread %d): %s\n", __FILE__, __LINE__, (w)->index, #cond); \
  } \
} while (0)

// the threads wait here until all have started, so that they work together
typedef struct gate {
  pthread_mutex_t lock;
  pthread_cond_t open;
  int waiting;
  int total;
} gate;

static void gate_init(gate* g, int total) {
  pthread_mutex_init(&g->lock, NULL);
  pthread_cond_init(&g->open, NULL);
  g->waiting = 0;
  g->total = total;
}

static void gate_wait(gate* g) {
  pthread_mutex_lock(&g->lock);
  g->waiting++;
  if (g->waiting >= g->total) pthread_cond_broadcast(&g->open);
  while (g->waiting < g->total) pthread_cond_wait(&g->open, &g->lock);
  pthread_mutex_unlock(&g->lock);
}

static void gate_destroy(gate* g) {
  pthread_mutex_destroy(&g->lock);
  pthread_cond_destroy(&g->open);
}

typedef void* (*worker_fn)(void*);

// runs the function in THREADS threads, and adds what they checked to the totals
static void run_threads(worker_fn fn, void* shared) {
  pthread_t threads[THREADS];
  worker workers[THREADS];
  int started = 0;
  for (int i = 0; i < THREADS; i++) {
    workers[i].index = i;
    workers[i].checks = 0;
    workers[i].failures = 0;
    workers[i].shared = shared;
  }
  for (int i = 0; i < THREADS; i++) {
    if (pthread_create(&threads[i], NULL, fn, &workers[i]) == 0) started++;
    else break;
  }
  CHECK(started == THREADS);
  for (int i = 0; i < started; i++) pthread_join(threads[i], NULL);
  for (int i = 0; i < started; i++) {
    g_checks += workers[i].checks;
    g_failures += workers[i].failures;
  }
}

// ---------------------------------- UTILS ------------------------------------

static gate g_utils_gate;

// the functions without a handle, and the message of the last error that each thread keeps for itself
static void* utils_worker(void* arg) {
  worker* w = (worker*) arg;
  char expected[64];
  gate_wait(&g_utils_gate);
  for (int i = 0; i < 150; i++) {
    char* json = NULL;
    uint8_t* data = NULL;
    size_t length = 0;
    char* round_trip = NULL;
    json = NULL;

    WORKER_CHECK(w, monero_utils_is_valid_address(ADDRESS, MAINNET));
    WORKER_CHECK(w, !monero_utils_is_valid_address("not an address", MAINNET));
    WORKER_CHECK(w, monero_utils_is_valid_private_view_key(VIEW_KEY));
    WORKER_CHECK(w, monero_utils_is_valid_mnemonic(SEED, "English"));
    WORKER_CHECK(w, !monero_utils_is_valid_mnemonic("one two three", "English"));
    WORKER_CHECK(w, monero_utils_get_integrated_address(MAINNET, ADDRESS, "abababababababab", &json) == MONERO_OK && json != NULL);
    monero_utils_free(json);

    WORKER_CHECK(w, monero_utils_json_to_binary("{\"a\":[1,2,3],\"b\":\"text\"}", &data, &length) == MONERO_OK && data != NULL && length > 0);
    WORKER_CHECK(w, monero_utils_binary_to_json(data, length, &round_trip) == MONERO_OK && round_trip != NULL && strstr(round_trip, "\"text\"") != NULL);
    monero_utils_free(data);
    monero_utils_free(round_trip);

    // each thread fails with a message of its own, and reads it back whatever the others do
    snprintf(expected, sizeof(expected), "out_json must not be null");
    if (w->index % 2 == 0) {
      WORKER_CHECK(w, monero_utils_get_integrated_address(MAINNET, ADDRESS, "", NULL) == MONERO_ERROR);
    } else {
      snprintf(expected, sizeof(expected), "unknown network type");
      WORKER_CHECK(w, monero_utils_get_integrated_address(99, ADDRESS, "", &json) == MONERO_ERROR);
    }
    WORKER_CHECK(w, strcmp(monero_last_error(), expected) == 0);
  }
  return NULL;
}

static void test_utils_from_many_threads(void) {
  gate_init(&g_utils_gate, THREADS);
  run_threads(utils_worker, NULL);
  gate_destroy(&g_utils_gate);
}

// --------------------------------- WALLETS -----------------------------------

static gate g_wallet_gate;

// each thread has wallets of its own, which are not shared
static void* wallet_worker(void* arg) {
  worker* w = (worker*) arg;
  char path[64];
  monero_wallet* full = NULL;
  monero_wallet* keys = NULL;
  char* text = NULL;
  snprintf(path, sizeof(path), "monero_c_threads_wallet_%d", w->index);
  remove_files(path);

  gate_wait(&g_wallet_gate);
  WORKER_CHECK(w, monero_wallet_create_from_seed(path, PASSWORD, MAINNET, SEED, NULL, 0, NULL, &full) == MONERO_OK && full != NULL);
  WORKER_CHECK(w, monero_wallet_keys_create_from_seed(MAINNET, SEED, NULL, NULL, &keys) == MONERO_OK && keys != NULL);
  for (int i = 0; i < 30 && full != NULL && keys != NULL; i++) {
    WORKER_CHECK(w, monero_wallet_get_primary_address(full, &text) == MONERO_OK && text != NULL && strcmp(text, ADDRESS) == 0);
    monero_utils_free(text);
    text = NULL;
    WORKER_CHECK(w, monero_wallet_get_primary_address(keys, &text) == MONERO_OK && text != NULL && strcmp(text, ADDRESS) == 0);
    monero_utils_free(text);
    text = NULL;
    WORKER_CHECK(w, monero_wallet_sign_message(full, "message", MONERO_MESSAGE_SIGN_WITH_SPEND_KEY, 0, 0, &text) == MONERO_OK && text != NULL);
    if (text != NULL) {
      char* result = NULL;
      WORKER_CHECK(w, monero_wallet_verify_message(keys, "message", ADDRESS, text, &result) == MONERO_OK && result != NULL && strstr(result, "\"isGood\":true") != NULL);
      monero_utils_free(result);
    }
    monero_utils_free(text);
    text = NULL;
    WORKER_CHECK(w, monero_wallet_create_subaddress(full, 0, "label", &text) == MONERO_OK && text != NULL);
    monero_utils_free(text);
    text = NULL;
    WORKER_CHECK(w, monero_wallet_get_accounts(full, true, NULL, false, &text) == MONERO_OK && text != NULL && strstr(text, "\"label\":\"label\"") != NULL);
    monero_utils_free(text);
    text = NULL;
    // the others fail the same way, and only for this thread
    WORKER_CHECK(w, monero_wallet_get_txs(keys, "{}", &text) == MONERO_ERROR && text == NULL);
    WORKER_CHECK(w, strcmp(monero_last_error(), "get_txs(query) not supported") == 0);
  }
  WORKER_CHECK(w, full == NULL || monero_wallet_save(full) == MONERO_OK);
  WORKER_CHECK(w, full == NULL || monero_wallet_close(full, true) == MONERO_OK);
  monero_wallet_free(full);
  monero_wallet_free(keys);
  remove_files(path);
  return NULL;
}

static void test_wallets_from_many_threads(void) {
  gate_init(&g_wallet_gate, THREADS);
  run_threads(wallet_worker, NULL);
  gate_destroy(&g_wallet_gate);
}

// -------------------------------- CONNECTIONS --------------------------------

typedef struct shared_handles {
  monero_rpc_connection* connection;
  monero_daemon* daemon;
  gate start;
} shared_handles;

// the threads of a test share one connection, which monero-cpp locks, and one daemon, which serializes its calls
static void* connection_worker(void* arg) {
  worker* w = (worker*) arg;
  shared_handles* shared = (shared_handles*) w->shared;
  char key[32];
  char value[32];
  gate_wait(&shared->start);
  snprintf(key, sizeof(key), "key%d", w->index);
  for (int i = 0; i < 40; i++) {
    char* text = NULL;
    bool flag = false;
    monero_optional_bool status = MONERO_OPTIONAL_BOOL_UNSET;
    uint64_t height = 0;
    snprintf(value, sizeof(value), "value%d_%d", w->index, i);
    WORKER_CHECK(w, monero_rpc_connection_set_attribute(shared->connection, key, value) == MONERO_OK);
    WORKER_CHECK(w, monero_rpc_connection_get_attribute(shared->connection, key, &text) == MONERO_OK && text != NULL && strcmp(text, value) == 0);
    monero_utils_free(text);
    text = NULL;
    WORKER_CHECK(w, monero_rpc_connection_serialize(shared->connection, &text) == MONERO_OK && text != NULL);
    monero_utils_free(text);
    WORKER_CHECK(w, monero_rpc_connection_is_onion(shared->connection, &flag) == MONERO_OK);
    WORKER_CHECK(w, monero_rpc_connection_is_online(shared->connection, &status) == MONERO_OK);
    WORKER_CHECK(w, monero_rpc_connection_set_credentials(shared->connection, "user", "password") == MONERO_OK);
    WORKER_CHECK(w, monero_daemon_get_height(shared->daemon, &height) == MONERO_ERROR);
    WORKER_CHECK(w, monero_last_error()[0] != '\0');
    if (i % 10 == 0) {
      // the closed port is not an error of the check, it is the status
      uint32_t timeout_ms = 500;
      WORKER_CHECK(w, monero_rpc_connection_check_connection(shared->connection, &timeout_ms, &flag) == MONERO_OK);
    }
  }
  return NULL;
}

static void test_shared_connection_and_daemon(void) {
  shared_handles shared;
  shared.connection = NULL;
  shared.daemon = NULL;
  EXPECT_OK(monero_rpc_connection_create(CLOSED_PORT, &shared.connection));
  EXPECT_OK(monero_daemon_connect_with(shared.connection, &shared.daemon));
  if (shared.connection == NULL || shared.daemon == NULL) {
    monero_rpc_connection_free(shared.connection);
    monero_daemon_free(shared.daemon);
    return;
  }
  gate_init(&shared.start, THREADS);
  run_threads(connection_worker, &shared);
  gate_destroy(&shared.start);
  monero_daemon_free(shared.daemon);
  monero_rpc_connection_free(shared.connection);
}

// -------------------------------- LISTENERS ----------------------------------

typedef struct listener_handles {
  monero_wallet* wallets[2];
  monero_wallet_listener* contested;
  monero_daemon* daemon;
  gate start;
  int wins;
  pthread_mutex_t lock;
} listener_handles;

// different listeners on one daemon can be added and removed from different threads
static void* daemon_listener_worker(void* arg) {
  worker* w = (worker*) arg;
  listener_handles* shared = (listener_handles*) w->shared;
  monero_daemon_listener_callbacks callbacks = {sizeof(monero_daemon_listener_callbacks), NULL, NULL};
  gate_wait(&shared->start);
  for (int i = 0; i < 40; i++) {
    monero_daemon_listener* listener = NULL;
    monero_daemon_listener** listeners = NULL;
    size_t count = 0;
    WORKER_CHECK(w, monero_daemon_listener_create(&callbacks, &listener) == MONERO_OK && listener != NULL);
    if (listener == NULL) continue;
    WORKER_CHECK(w, monero_daemon_add_listener(shared->daemon, listener) == MONERO_OK);
    WORKER_CHECK(w, monero_daemon_get_listeners(shared->daemon, &listeners, &count) == MONERO_OK && count >= 1);
    monero_utils_free(listeners);
    if (i % 2 == 0) {
      WORKER_CHECK(w, monero_daemon_remove_listener(shared->daemon, listener) == MONERO_OK);
    }
    // a listener that is still added is removed by its free
    monero_daemon_listener_free(listener);
  }
  return NULL;
}

// one listener that two threads add to two wallets: one add works and the other fails, whatever the order
static void* wallet_listener_worker(void* arg) {
  worker* w = (worker*) arg;
  listener_handles* shared = (listener_handles*) w->shared;
  gate_wait(&shared->start);
  if (monero_wallet_add_listener(shared->wallets[w->index % 2], shared->contested) == MONERO_OK) {
    pthread_mutex_lock(&shared->lock);
    shared->wins++;
    pthread_mutex_unlock(&shared->lock);
  } else {
    WORKER_CHECK(w, strcmp(monero_last_error(), "listener is already registered with another wallet") == 0);
  }
  return NULL;
}

static void test_listeners_from_many_threads(void) {
  listener_handles shared;
  const char* paths[2] = {"monero_c_threads_listener_a", "monero_c_threads_listener_b"};
  monero_rpc_connection* connection = NULL;
  monero_wallet_listener_callbacks wallet_callbacks = {sizeof(monero_wallet_listener_callbacks), NULL, NULL, NULL, NULL, NULL, NULL};
  memset(&shared, 0, sizeof(shared));
  pthread_mutex_init(&shared.lock, NULL);
  EXPECT_OK(monero_rpc_connection_create(CLOSED_PORT, &connection));
  EXPECT_OK(monero_daemon_connect_with(connection, &shared.daemon));
  monero_rpc_connection_free(connection);
  if (shared.daemon != NULL) {
    gate_init(&shared.start, THREADS);
    run_threads(daemon_listener_worker, &shared);
    gate_destroy(&shared.start);
    EXPECT_OK(monero_daemon_remove_listeners(shared.daemon));
    monero_daemon_free(shared.daemon);
  }

  for (int i = 0; i < 2; i++) {
    remove_files(paths[i]);
    EXPECT_OK(monero_wallet_create_from_seed(paths[i], PASSWORD, MAINNET, SEED, NULL, 0, NULL, &shared.wallets[i]));
  }
  EXPECT_OK(monero_wallet_listener_create(&wallet_callbacks, &shared.contested));
  if (shared.wallets[0] != NULL && shared.wallets[1] != NULL && shared.contested != NULL) {
    for (int round = 0; round < 25; round++) {
      shared.wins = 0;
      gate_init(&shared.start, 2);
      // two threads of the pool of THREADS: the others have nothing to do and return
      pthread_t threads[2];
      worker workers[2];
      int started = 0;
      for (int i = 0; i < 2; i++) {
        workers[i].index = i;
        workers[i].checks = 0;
        workers[i].failures = 0;
        workers[i].shared = &shared;
        if (pthread_create(&threads[i], NULL, wallet_listener_worker, &workers[i]) == 0) started++;
        else break;
      }
      CHECK(started == 2);
      for (int i = 0; i < started; i++) {
        pthread_join(threads[i], NULL);
        g_checks += workers[i].checks;
        g_failures += workers[i].failures;
      }
      gate_destroy(&shared.start);
      CHECK(shared.wins == 1);
      EXPECT_OK(monero_wallet_remove_listeners(shared.wallets[0]));
      EXPECT_OK(monero_wallet_remove_listeners(shared.wallets[1]));
    }
  }
  monero_wallet_listener_free(shared.contested);
  monero_wallet_free(shared.wallets[0]);
  monero_wallet_free(shared.wallets[1]);
  for (int i = 0; i < 2; i++) remove_files(paths[i]);
  pthread_mutex_destroy(&shared.lock);
}

// -------------------------- FREE AND REMOVE LISTENERS ------------------------

#define FREED_LISTENERS 8

typedef struct freeing {
  monero_wallet_listener* listeners[FREED_LISTENERS];
  gate start;
} freeing;

// frees the listeners that the main thread removes with monero_wallet_remove_listeners() at the same time. The freed handle must not be
// used by the call that lists the listeners of the wallet. Run it under AddressSanitizer to see a use after free
static void* freeing_worker(void* arg) {
  worker* w = (worker*) arg;
  freeing* shared = (freeing*) w->shared;
  gate_wait(&shared->start);
  for (int i = w->index; i < FREED_LISTENERS; i += 2) monero_wallet_listener_free(shared->listeners[i]);
  return NULL;
}

static void test_free_while_removing_listeners(void) {
  const char* path = "monero_c_threads_free";
  monero_wallet* wallet = NULL;
  monero_wallet_listener_callbacks callbacks = {sizeof(monero_wallet_listener_callbacks), NULL, NULL, NULL, NULL, NULL, NULL};
  remove_files(path);
  EXPECT_OK(monero_wallet_create_from_seed(path, PASSWORD, MAINNET, SEED, NULL, 0, NULL, &wallet));
  if (wallet == NULL) return;
  for (int round = 0; round < 40; round++) {
    freeing shared;
    pthread_t threads[2];
    worker workers[2];
    memset(&shared, 0, sizeof(shared));
    for (int i = 0; i < FREED_LISTENERS; i++) {
      EXPECT_OK(monero_wallet_listener_create(&callbacks, &shared.listeners[i]));
      EXPECT_OK(monero_wallet_add_listener(wallet, shared.listeners[i]));
    }
    gate_init(&shared.start, 3);
    for (int i = 0; i < 2; i++) {
      memset(&workers[i], 0, sizeof(workers[i]));
      workers[i].index = i;
      workers[i].shared = &shared;
      CHECK(pthread_create(&threads[i], NULL, freeing_worker, &workers[i]) == 0);
    }
    gate_wait(&shared.start);
    EXPECT_OK(monero_wallet_remove_listeners(wallet));
    for (int i = 0; i < 2; i++) pthread_join(threads[i], NULL);
    gate_destroy(&shared.start);
  }
  EXPECT_OK(monero_wallet_close(wallet, false));
  monero_wallet_free(wallet);
  remove_files(path);
}

// ------------------------- ONE LISTENER, TWO THREADS -------------------------

// a daemon on a local port that answers each request with the header of a new block, so that its poller calls the listeners at every
// poll. It serves one client at a time and keeps its socket open, as the epee client expects
typedef struct block_server {
  int fd;
  int port;
  pthread_mutex_t lock;
  int stop;
} block_server;

static int server_stopped(block_server* server) {
  pthread_mutex_lock(&server->lock);
  int stop = server->stop;
  pthread_mutex_unlock(&server->lock);
  return stop;
}

// reads from the client, and gives up when the server is stopped, so that a client that keeps its connection open can't hold the server. The socket
// has a timeout, which is what lets the server look at its flag
static ssize_t receive(block_server* server, int client, char* buffer, size_t size) {
  for (;;) {
    ssize_t n = recv(client, buffer, size, 0);
    if (n >= 0) return n;
    if ((errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) || server_stopped(server)) return -1;
  }
}

// reads one request up to the end of its body. Returns 0 when the client closed the connection
static int read_request(block_server* server, int client) {
  char buffer[8192];
  size_t used = 0;
  const char* end = NULL;
  while (end == NULL) {
    if (used + 1 >= sizeof(buffer)) return 0;
    ssize_t n = receive(server, client, buffer + used, sizeof(buffer) - 1 - used);
    if (n <= 0) return 0;
    used += (size_t) n;
    buffer[used] = '\0';
    end = strstr(buffer, "\r\n\r\n");
  }
  size_t header_len = (size_t) (end + 4 - buffer);
  const char* length = strstr(buffer, "Content-Length:");
  size_t body_len = length == NULL ? 0 : (size_t) strtoul(length + 15, NULL, 10);
  if (header_len + body_len >= sizeof(buffer)) return 0;
  while (used < header_len + body_len) {
    ssize_t n = receive(server, client, buffer + used, sizeof(buffer) - 1 - used);
    if (n <= 0) return 0;
    used += (size_t) n;
  }
  return 1;
}

static void* serve_blocks(void* arg) {
  block_server* server = (block_server*) arg;
  int block = 0;
  while (!server_stopped(server)) {
    int client = accept(server->fd, NULL, NULL);
    struct timeval timeout = {0, 100000};
    if (client < 0) break;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    while (!server_stopped(server) && read_request(server, client)) {
      char header[160];
      char body[512];
      block++;
      // the fields of get_version are there too, which is what a wallet asks first
      int body_len = snprintf(body, sizeof(body),
                              "{\"jsonrpc\":\"2.0\",\"id\":\"0\",\"result\":{\"block_header\":{\"hash\":\"%064d\",\"height\":%d},\"status\":\"OK\","
                              "\"untrusted\":false,\"version\":196624,\"release\":true,\"current_height\":3500000,\"target_height\":0,\"hard_forks\":[]}}",
                              block, block);
      int header_len = snprintf(header, sizeof(header), "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n", body_len);
      if (send(client, header, (size_t) header_len, 0) < 0 || send(client, body, (size_t) body_len, 0) < 0) break;
    }
    close(client);
  }
  return NULL;
}

static int start_block_server(block_server* server, pthread_t* thread) {
  struct sockaddr_in addr;
  socklen_t addr_len = sizeof(addr);
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  server->fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server->fd < 0) return 0;
  if (bind(server->fd, (struct sockaddr*) &addr, sizeof(addr)) != 0 || listen(server->fd, 4) != 0 ||
      getsockname(server->fd, (struct sockaddr*) &addr, &addr_len) != 0) {
    close(server->fd);
    return 0;
  }
  server->port = ntohs(addr.sin_port);
  server->stop = 0;
  pthread_mutex_init(&server->lock, NULL);
  if (pthread_create(thread, NULL, serve_blocks, server) != 0) {
    pthread_mutex_destroy(&server->lock);
    close(server->fd);
    return 0;
  }
  return 1;
}

// wakes the accept() of the server with a last connection, then joins it
static void stop_block_server(block_server* server, pthread_t thread) {
  struct sockaddr_in addr;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  pthread_mutex_lock(&server->lock);
  server->stop = 1;
  pthread_mutex_unlock(&server->lock);
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons((uint16_t) server->port);
  if (fd >= 0) {
    connect(fd, (struct sockaddr*) &addr, sizeof(addr));
    close(fd);
  }
  pthread_join(thread, NULL);
  pthread_mutex_destroy(&server->lock);
  close(server->fd);
}

// what the callbacks of a listener leave for the test: how many ran, and whether the next one waits to be released
typedef struct block_counter {
  pthread_mutex_t lock;
  pthread_cond_t changed;
  int calls;
  int hold;  // set by the test: the next callback waits until the test clears held
  int held;  // set by the callback that waits
} block_counter;

static void count_block(void* user_data, const char* header_json) {
  (void) header_json;
  block_counter* counter = (block_counter*) user_data;
  pthread_mutex_lock(&counter->lock);
  counter->calls++;
  if (counter->hold) {
    counter->hold = 0;
    counter->held = 1;
    pthread_cond_broadcast(&counter->changed);
    while (counter->held) pthread_cond_wait(&counter->changed, &counter->lock);
  }
  pthread_cond_broadcast(&counter->changed);
  pthread_mutex_unlock(&counter->lock);
}

static void counter_init(block_counter* counter) {
  memset(counter, 0, sizeof(*counter));
  pthread_mutex_init(&counter->lock, NULL);
  pthread_cond_init(&counter->changed, NULL);
}

static void counter_destroy(block_counter* counter) {
  pthread_mutex_destroy(&counter->lock);
  pthread_cond_destroy(&counter->changed);
}

static struct timespec deadline_after(long milliseconds) {
  struct timespec deadline;
  clock_gettime(CLOCK_REALTIME, &deadline);
  deadline.tv_sec += milliseconds / 1000;
  deadline.tv_nsec += (milliseconds % 1000) * 1000000L;
  if (deadline.tv_nsec >= 1000000000L) {
    deadline.tv_sec++;
    deadline.tv_nsec -= 1000000000L;
  }
  return deadline;
}

static void sleep_ms(long milliseconds) {
  struct timespec remaining;
  remaining.tv_sec = milliseconds / 1000;
  remaining.tv_nsec = (milliseconds % 1000) * 1000000L;
  while (nanosleep(&remaining, &remaining) != 0 && errno == EINTR) {
  }
}

static int calls_of(block_counter* counter) {
  pthread_mutex_lock(&counter->lock);
  int calls = counter->calls;
  pthread_mutex_unlock(&counter->lock);
  return calls;
}

// waits for a callback to run after the first calls, and returns 1 if one did within the milliseconds
static int wait_for_call_after(block_counter* counter, int calls, long milliseconds) {
  struct timespec deadline = deadline_after(milliseconds);
  pthread_mutex_lock(&counter->lock);
  while (counter->calls <= calls) {
    if (pthread_cond_timedwait(&counter->changed, &counter->lock, &deadline) == ETIMEDOUT) break;
  }
  int came = counter->calls > calls;
  pthread_mutex_unlock(&counter->lock);
  return came;
}

// waits for the callback that the test asked to hold, and returns 1 if it holds within the milliseconds
static int wait_for_hold(block_counter* counter, long milliseconds) {
  struct timespec deadline = deadline_after(milliseconds);
  pthread_mutex_lock(&counter->lock);
  while (!counter->held) {
    if (pthread_cond_timedwait(&counter->changed, &counter->lock, &deadline) == ETIMEDOUT) break;
  }
  int held = counter->held;
  pthread_mutex_unlock(&counter->lock);
  return held;
}

static void release_hold(block_counter* counter) {
  pthread_mutex_lock(&counter->lock);
  counter->held = 0;
  pthread_cond_broadcast(&counter->changed);
  pthread_mutex_unlock(&counter->lock);
}

static int is_listed(monero_daemon* daemon, monero_daemon_listener* listener) {
  monero_daemon_listener** listeners = NULL;
  size_t count = 0;
  int found = 0;
  if (monero_daemon_get_listeners(daemon, &listeners, &count) != MONERO_OK) return 0;
  for (size_t i = 0; i < count; i++) {
    if (listeners[i] == listener) found = 1;
  }
  monero_utils_free(listeners);
  return found;
}

// the daemon calls a listener if and only if monero_daemon_get_listeners() lists it. Returns 1 if they agree
static int daemon_agrees_with_list(monero_daemon* daemon, monero_daemon_listener* listener, block_counter* counter) {
  int listed = is_listed(daemon, listener);
  int called = wait_for_call_after(counter, calls_of(counter), listed ? 5000 : 400);
  return listed == called;
}

typedef struct contested {
  monero_daemon* daemon;
  monero_daemon_listener* listener;
  gate start;
} contested;

static void* remove_worker(void* arg) {
  worker* w = (worker*) arg;
  contested* shared = (contested*) w->shared;
  WORKER_CHECK(w, monero_daemon_remove_listener(shared->daemon, shared->listener) == MONERO_OK);
  return NULL;
}

// even threads add and then remove the listener, and odd ones remove and then add it
static void* add_remove_worker(void* arg) {
  worker* w = (worker*) arg;
  contested* shared = (contested*) w->shared;
  gate_wait(&shared->start);
  for (int i = 0; i < 60; i++) {
    if (w->index % 2 == 0) {
      WORKER_CHECK(w, monero_daemon_add_listener(shared->daemon, shared->listener) == MONERO_OK);
      WORKER_CHECK(w, monero_daemon_remove_listener(shared->daemon, shared->listener) == MONERO_OK);
    } else {
      WORKER_CHECK(w, monero_daemon_remove_listener(shared->daemon, shared->listener) == MONERO_OK);
      WORKER_CHECK(w, monero_daemon_add_listener(shared->daemon, shared->listener) == MONERO_OK);
    }
  }
  return NULL;
}

// frees the listener, which must unregister it if it is still added: no callback runs after the free. A daemon that disagrees with its list
// is cleared first, so that the free doesn't leave it calling freed memory
static void free_and_check_silence(monero_daemon* daemon, monero_daemon_listener* listener, block_counter* counter, int agreed) {
  if (!agreed) EXPECT_OK(monero_daemon_remove_listeners(daemon));
  monero_daemon_listener_free(listener);
  int calls = calls_of(counter);
  sleep_ms(300);
  CHECK(calls_of(counter) == calls);
}

typedef struct block_daemon {
  block_server server;
  pthread_t server_thread;
  monero_daemon* daemon;
  monero_daemon_listener* listener;
  block_counter counter;
  int started;
} block_daemon;

// the daemon of the server, with a poller that runs every 10 ms, and a listener that counts its callbacks
static int block_daemon_start(block_daemon* d) {
  char uri[64];
  monero_daemon_listener_callbacks callbacks;
  memset(d, 0, sizeof(*d));
  counter_init(&d->counter);
  memset(&callbacks, 0, sizeof(callbacks));
  callbacks.struct_size = sizeof(callbacks);
  callbacks.user_data = &d->counter;
  callbacks.on_block_header = count_block;
  if (!start_block_server(&d->server, &d->server_thread)) {
    CHECK(!"cannot start the fake daemon");
    return 0;
  }
  d->started = 1;
  snprintf(uri, sizeof(uri), "http://127.0.0.1:%d", d->server.port);
  EXPECT_OK(monero_daemon_connect(uri, NULL, NULL, NULL, NULL, 10000, &d->daemon));
  EXPECT_OK(monero_daemon_listener_create(&callbacks, &d->listener));
  if (d->daemon != NULL && d->listener != NULL) {
    EXPECT_OK(monero_daemon_set_poll_period(d->daemon, 10));
    return 1;
  }
  monero_daemon_listener_free(d->listener);
  d->listener = NULL;
  return 0;
}

// the daemon is freed before the server stops, as its poller may be in the middle of a request
static void block_daemon_stop(block_daemon* d) {
  monero_daemon_free(d->daemon);
  if (d->started) stop_block_server(&d->server, d->server_thread);
  counter_destroy(&d->counter);
}

// a listener that is added while its removal waits for a callback. The removal has erased it from the daemon, the add puts it back, and
// the removal must not forget it: the daemon calls the listener, so the list has to show it, and its free has to unregister it
static void test_add_during_removal(void) {
  block_daemon d;
  if (!block_daemon_start(&d)) {
    block_daemon_stop(&d);
    return;
  }
  d.counter.hold = 1;
  EXPECT_OK(monero_daemon_add_listener(d.daemon, d.listener));
  int holding = wait_for_hold(&d.counter, 10000);
  CHECK(holding);
  if (holding) {
    contested shared;
    worker removal;
    pthread_t thread;
    memset(&shared, 0, sizeof(shared));
    shared.daemon = d.daemon;
    shared.listener = d.listener;
    memset(&removal, 0, sizeof(removal));
    removal.shared = &shared;
    CHECK(pthread_create(&thread, NULL, remove_worker, &removal) == 0);
    // the removal erases the listener at once, and then waits for the callback that is held
    sleep_ms(200);
    EXPECT_OK(monero_daemon_add_listener(d.daemon, d.listener));
    release_hold(&d.counter);
    pthread_join(thread, NULL);
    g_checks += removal.checks;
    g_failures += removal.failures;
    int agreed = daemon_agrees_with_list(d.daemon, d.listener, &d.counter);
    CHECK(agreed);
    free_and_check_silence(d.daemon, d.listener, &d.counter, agreed);
  } else {
    release_hold(&d.counter);
    EXPECT_OK(monero_daemon_remove_listeners(d.daemon));
    monero_daemon_listener_free(d.listener);
  }
  block_daemon_stop(&d);
}

// two threads add and remove one listener over and over. Whoever comes last wins, and the daemon and the list agree on who it was
static void test_add_and_remove_from_two_threads(void) {
  block_daemon d;
  contested shared;
  pthread_t threads[2];
  worker workers[2];
  int started = 0;
  if (!block_daemon_start(&d)) {
    block_daemon_stop(&d);
    return;
  }
  memset(&shared, 0, sizeof(shared));
  shared.daemon = d.daemon;
  shared.listener = d.listener;
  gate_init(&shared.start, 2);
  for (int i = 0; i < 2; i++) {
    memset(&workers[i], 0, sizeof(workers[i]));
    workers[i].index = i;
    workers[i].shared = &shared;
    if (pthread_create(&threads[i], NULL, add_remove_worker, &workers[i]) == 0) started++;
    else break;
  }
  CHECK(started == 2);
  for (int i = 0; i < started; i++) {
    pthread_join(threads[i], NULL);
    g_checks += workers[i].checks;
    g_failures += workers[i].failures;
  }
  gate_destroy(&shared.start);
  int agreed = daemon_agrees_with_list(d.daemon, d.listener, &d.counter);
  CHECK(agreed);
  free_and_check_silence(d.daemon, d.listener, &d.counter, agreed);
  block_daemon_stop(&d);
}

// ---------------------- ONE WALLET LISTENER, TWO THREADS ---------------------

// the same as test_add_and_remove_from_two_threads() for a wallet. The window of the race is a few instructions wide, so
// test_add_wallet_listener_during_removal() holds it open, and this one repeats it without a hold to look for a deadlock. In each round
// one thread adds the listener and the other removes it at the same time, and then the handle must say what the wallet has: a listener
// that the wallet lists can't be added to another wallet, and one that it doesn't list can
typedef struct wallet_rounds {
  monero_wallet* wallets[2];
  monero_wallet_listener* listener;
  int rounds;
  atomic_int go;
  atomic_int done;
} wallet_rounds;

// waits for the value, or for a negative one, which ends the wait
static void spin_until(atomic_int* value, int expected) {
  for (unsigned spins = 0; atomic_load(value) != expected && atomic_load(value) >= 0; spins++) {
    if (spins > 2000) sched_yield();
  }
}

// which thread adds in a round, and how the other one removes
static int adds_in_round(int round, int index) {
  return ((round >> 1) & 1) == index;
}

static void* wallet_rounds_worker(void* arg) {
  worker* w = (worker*) arg;
  wallet_rounds* shared = (wallet_rounds*) w->shared;
  for (int round = 1; round <= shared->rounds; round++) {
    spin_until(&shared->go, round);
    if (atomic_load(&shared->go) != round) break;
    if (adds_in_round(round, w->index)) {
      WORKER_CHECK(w, monero_wallet_add_listener(shared->wallets[0], shared->listener) == MONERO_OK);
    } else if (round % 3 == 0) {
      WORKER_CHECK(w, monero_wallet_remove_listeners(shared->wallets[0]) == MONERO_OK);
    } else {
      WORKER_CHECK(w, monero_wallet_remove_listener(shared->wallets[0], shared->listener) == MONERO_OK);
    }
    atomic_fetch_add(&shared->done, 1);
  }
  return NULL;
}

static int is_wallet_listed(monero_wallet* wallet, monero_wallet_listener* listener) {
  monero_wallet_listener** listeners = NULL;
  size_t count = 0;
  int found = 0;
  if (monero_wallet_get_listeners(wallet, &listeners, &count) != MONERO_OK) return 0;
  for (size_t i = 0; i < count; i++) {
    if (listeners[i] == listener) found = 1;
  }
  monero_utils_free(listeners);
  return found;
}

static void test_add_and_remove_wallet_listener_from_two_threads(void) {
  const char* paths[2] = {"monero_c_threads_rounds_a", "monero_c_threads_rounds_b"};
  monero_wallet_listener_callbacks callbacks = {sizeof(monero_wallet_listener_callbacks), NULL, NULL, NULL, NULL, NULL, NULL};
  wallet_rounds shared;
  pthread_t threads[2];
  worker workers[2];
  int started = 0;
  int mismatches = 0;
  memset(&shared, 0, sizeof(shared));
  shared.rounds = 3000;
  for (int i = 0; i < 2; i++) {
    remove_files(paths[i]);
    EXPECT_OK(monero_wallet_create_from_seed(paths[i], PASSWORD, MAINNET, SEED, NULL, 0, NULL, &shared.wallets[i]));
  }
  EXPECT_OK(monero_wallet_listener_create(&callbacks, &shared.listener));
  if (shared.wallets[0] != NULL && shared.wallets[1] != NULL && shared.listener != NULL) {
    atomic_init(&shared.go, 0);
    atomic_init(&shared.done, 0);
    for (int i = 0; i < 2; i++) {
      memset(&workers[i], 0, sizeof(workers[i]));
      workers[i].index = i;
      workers[i].shared = &shared;
      if (pthread_create(&threads[i], NULL, wallet_rounds_worker, &workers[i]) == 0) started++;
      else break;
    }
    CHECK(started == 2);
    // the threads that did start don't wait for the rounds of a test that can't run
    if (started != 2) atomic_store(&shared.go, -1);
    for (int round = 1; round <= shared.rounds && started == 2; round++) {
      // the listener starts a round added in the odd ones, and removed in the even ones, so that both orders of the race are tried
      if (round & 1) EXPECT_OK(monero_wallet_add_listener(shared.wallets[0], shared.listener));
      else EXPECT_OK(monero_wallet_remove_listener(shared.wallets[0], shared.listener));
      atomic_store(&shared.done, 0);
      atomic_store(&shared.go, round);
      spin_until(&shared.done, 2);
      int listed = is_wallet_listed(shared.wallets[0], shared.listener);
      int refused = monero_wallet_add_listener(shared.wallets[1], shared.listener) != MONERO_OK;
      if (!refused) EXPECT_OK(monero_wallet_remove_listener(shared.wallets[1], shared.listener));
      if (listed != refused) {
        if (++mismatches == 1) fprintf(stderr, "round %d: the wallet %s the listener, and the second wallet %s it\n", round, listed ? "lists" : "does not list", refused ? "refused" : "took");
        // whatever the handle says, the wallets are emptied, so that the next rounds start from a known state
        EXPECT_OK(monero_wallet_remove_listeners(shared.wallets[0]));
        EXPECT_OK(monero_wallet_remove_listeners(shared.wallets[1]));
      }
    }
    for (int i = 0; i < started; i++) {
      pthread_join(threads[i], NULL);
      g_checks += workers[i].checks;
      g_failures += workers[i].failures;
    }
    CHECK(mismatches == 0);
  }
  // a listener that is still added is removed by its free
  monero_wallet_listener_free(shared.listener);
  for (int i = 0; i < 2; i++) {
    if (shared.wallets[i] == NULL) continue;
    EXPECT_OK(monero_wallet_close(shared.wallets[i], false));
    monero_wallet_free(shared.wallets[i]);
    remove_files(paths[i]);
  }
}

// ------------------------ A WALLET LISTENER ADDED DURING A REMOVAL ------------------------

static void count_progress(void* user_data, uint64_t height, uint64_t start_height, uint64_t end_height, double percent_done, const char* message) {
  (void) height;
  (void) start_height;
  (void) end_height;
  (void) percent_done;
  (void) message;
  count_block(user_data, NULL);
}

typedef struct wallet_call {
  monero_wallet* wallet;
  monero_wallet_listener* listener;
  monero_result result;
} wallet_call;

// a sync from a height that the wallet has not reached tells its listeners the progress before the first block, and then fails, since the
// server has no blocks
static monero_result sync_wallet(monero_wallet* wallet, uint64_t start_height) {
  char* json = NULL;
  monero_result result = monero_wallet_sync(wallet, &start_height, NULL, &json);
  monero_utils_free(json);
  return result;
}

static void* sync_wallet_worker(void* arg) {
  wallet_call* call = (wallet_call*) arg;
  call->result = sync_wallet(call->wallet, 1000);
  return NULL;
}

static void* remove_wallet_listener_worker(void* arg) {
  wallet_call* call = (wallet_call*) arg;
  call->result = monero_wallet_remove_listener(call->wallet, call->listener);
  return NULL;
}

// the same as test_add_during_removal() for a wallet: a callback is held while a thread removes the listener and waits for it, and the
// listener is added again meanwhile
static void test_add_wallet_listener_during_removal(void) {
  const char* paths[2] = {"monero_c_threads_during_a", "monero_c_threads_during_b"};
  monero_wallet* wallets[2] = {NULL, NULL};
  monero_wallet_listener* listener = NULL;
  monero_wallet_listener_callbacks callbacks;
  block_server server;
  pthread_t server_thread;
  block_counter counter;
  char uri[64];
  int server_started = start_block_server(&server, &server_thread);
  CHECK(server_started);
  counter_init(&counter);
  memset(&callbacks, 0, sizeof(callbacks));
  callbacks.struct_size = sizeof(callbacks);
  callbacks.user_data = &counter;
  callbacks.on_sync_progress = count_progress;
  // regtest wallets, which take a daemon whatever its hard forks are. A wallet of mainnet asks for them, and when the server doesn't answer as a
  // daemon does, wallet2 reads a variable that nothing sets, so whether the wallet connects depends on what the stack holds
  for (int i = 0; i < 2; i++) {
    remove_files(paths[i]);
    EXPECT_OK(monero_wallet_create_from_seed(paths[i], PASSWORD, MONERO_UTILS_NETWORK_REGTEST, SEED, NULL, 0, NULL, &wallets[i]));
  }
  EXPECT_OK(monero_wallet_listener_create(&callbacks, &listener));
  if (server_started && wallets[0] != NULL && wallets[1] != NULL && listener != NULL) {
    wallet_call syncing = {wallets[0], listener, MONERO_OK};
    wallet_call removing = {wallets[0], listener, MONERO_OK};
    pthread_t sync_thread;
    pthread_t remove_thread;
    snprintf(uri, sizeof(uri), "http://127.0.0.1:%d", server.port);
    EXPECT_OK(monero_wallet_set_daemon_connection(wallets[0], uri, NULL, NULL, NULL, NULL, false));
    EXPECT_OK(monero_wallet_add_listener(wallets[0], listener));
    pthread_mutex_lock(&counter.lock);
    counter.hold = 1;
    pthread_mutex_unlock(&counter.lock);
    CHECK(pthread_create(&sync_thread, NULL, sync_wallet_worker, &syncing) == 0);
    int held = wait_for_hold(&counter, 20000);
    CHECK(held);
    if (held) {
      CHECK(pthread_create(&remove_thread, NULL, remove_wallet_listener_worker, &removing) == 0);
      // the removal has erased the listener and waits for the callback by now
      sleep_ms(200);
      EXPECT_OK(monero_wallet_add_listener(wallets[0], listener));
    }
    release_hold(&counter);
    if (held) pthread_join(remove_thread, NULL);
    pthread_join(sync_thread, NULL);
    CHECK(removing.result == MONERO_OK);
    // the add came after the erase, so the wallet has the listener, and the handle must not let another wallet take it
    int listed = is_wallet_listed(wallets[0], listener);
    int refused = monero_wallet_add_listener(wallets[1], listener) != MONERO_OK;
    if (!refused) EXPECT_OK(monero_wallet_remove_listener(wallets[1], listener));
    CHECK(listed);
    CHECK(refused);
    int before = calls_of(&counter);
    sync_wallet(wallets[0], 2000);
    int called = wait_for_call_after(&counter, before, 5000);
    CHECK(called == listed);
    // the free unregisters it, so that the next sync finds no one to call
    monero_wallet_listener_free(listener);
    listener = NULL;
    before = calls_of(&counter);
    sync_wallet(wallets[0], 3000);
    sleep_ms(300);
    CHECK(calls_of(&counter) == before);
  }
  if (listener != NULL) monero_wallet_listener_free(listener);
  for (int i = 0; i < 2; i++) {
    if (wallets[i] == NULL) continue;
    EXPECT_OK(monero_wallet_close(wallets[i], false));
    monero_wallet_free(wallets[i]);
    remove_files(paths[i]);
  }
  if (server_started) stop_block_server(&server, server_thread);
  counter_destroy(&counter);
}

int main(void) {
  // initialize lazy state in the uninstrumented Monero archives before the parallel calls
  CHECK(monero_utils_is_valid_mnemonic(SEED, "English"));
  const char* path = "monero_c_threads_warmup";
  monero_wallet* wallet = NULL;
  remove_files(path);
  EXPECT_OK(monero_wallet_create_from_seed(path, PASSWORD, MAINNET, SEED, NULL, 0, NULL, &wallet));
  if (wallet != NULL) {
    EXPECT_OK(monero_wallet_close(wallet, false));
    monero_wallet_free(wallet);
  }
  remove_files(path);

  test_utils_from_many_threads();
  test_wallets_from_many_threads();
  test_shared_connection_and_daemon();
  test_listeners_from_many_threads();
  test_free_while_removing_listeners();
  test_add_during_removal();
  test_add_and_remove_from_two_threads();
  test_add_and_remove_wallet_listener_from_two_threads();
  test_add_wallet_listener_during_removal();

  printf("%d/%d checks passed\n", g_checks - g_failures, g_checks);
  return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

#endif
