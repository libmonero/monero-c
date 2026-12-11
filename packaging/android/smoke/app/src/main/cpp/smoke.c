/* The native side of the smoke test: it includes the headers of the Prefab package and calls monero_c. */
#include <jni.h>
#include <stdint.h>
#include <stdio.h>

#include "monero_c.h"

JNIEXPORT jstring JNICALL Java_io_github_libmonero_smoke_Native_abiVersion(JNIEnv* env, jclass type) {
    (void) type;
    uint32_t major = 0, minor = 0, patch = 0;
    char version[64];
    if (monero_utils_get_abi_version(&major, &minor, &patch) != MONERO_OK) return NULL;
    snprintf(version, sizeof(version), "%u.%u.%u", (unsigned) major, (unsigned) minor, (unsigned) patch);
    return (*env)->NewStringUTF(env, version);
}

/* The primary address of a new wallet of keys, which needs the random numbers and the cryptography of the library and no file or network. Null
   when something fails. */
JNIEXPORT jstring JNICALL Java_io_github_libmonero_smoke_Native_newAddress(JNIEnv* env, jclass type) {
    (void) type;
    monero_wallet* wallet = NULL;
    char* address = NULL;
    jstring result = NULL;
    if (monero_wallet_keys_create_random(MONERO_UTILS_NETWORK_MAINNET, "English", &wallet) == MONERO_OK
        && monero_wallet_get_primary_address(wallet, &address) == MONERO_OK && address != NULL
        && monero_utils_is_valid_address(address, MONERO_UTILS_NETWORK_MAINNET)) {
        result = (*env)->NewStringUTF(env, address);
    }
    monero_utils_free(address);
    if (wallet != NULL) monero_wallet_free(wallet);
    return result;
}
