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
#include <sys/socket.h>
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

// reads one request up to the end of its body. Returns 0 when the client closed the connection
static int read_request(int client) {
  char buffer[8192];
  size_t used = 0;
  const char* end = NULL;
  while (end == NULL) {
    if (used + 1 >= sizeof(buffer)) return 0;
    ssize_t n = recv(client, buffer + used, sizeof(buffer) - 1 - used, 0);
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
    ssize_t n = recv(client, buffer + used, sizeof(buffer) - 1 - used, 0);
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
    if (client < 0) break;
    while (!server_stopped(server) && read_request(client)) {
      char header[160];
      char body[256];
      block++;
      int body_len = snprintf(body, sizeof(body), "{\"jsonrpc\":\"2.0\",\"id\":\"0\",\"result\":{\"block_header\":{\"hash\":\"%064d\",\"height\":%d},\"status\":\"OK\"}}", block, block);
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

int main(void) {
  // Initialize lazy state in the uninstrumented Monero archives before the parallel calls.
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

  printf("%d/%d checks passed\n", g_checks - g_failures, g_checks);
  return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

#endif
