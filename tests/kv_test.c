#include "kv.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KV_TEST_CAPACITY 256U
#define KV_TEST_CHECK(kv_test_expression) \
    kv_test_check((kv_test_expression), #kv_test_expression, __LINE__)

static unsigned int kv_test_failures;

static void kv_test_check(bool kv_test_condition, const char *kv_test_expression, int kv_test_line)
{
    if (kv_test_condition) {
        return;
    }

    fprintf(stderr, "kv_test.c:%d: %s\n", kv_test_line, kv_test_expression);
    ++kv_test_failures;
}

static char *kv_test_copy(const char *kv_test_source)
{
    const size_t kv_test_length = strlen(kv_test_source) + 1U;
    char *kv_test_result = malloc(kv_test_length);

    if (kv_test_result != NULL) {
        memcpy(kv_test_result, kv_test_source, kv_test_length);
    }
    return kv_test_result;
}

static enum kv_status kv_test_set_copy(
    struct kv_store *kv_test_store,
    const char *kv_test_key_source,
    const char *kv_test_value_source
)
{
    char *kv_test_key = kv_test_copy(kv_test_key_source);
    char *kv_test_value = kv_test_copy(kv_test_value_source);
    if (kv_test_key == NULL || kv_test_value == NULL) {
        free(kv_test_key);
        free(kv_test_value);
        fputs("kv_test.c: allocation failed\n", stderr);
        exit(EXIT_FAILURE);
    }

    const enum kv_status kv_test_status =
        kv_store_set(kv_test_store, kv_test_key, kv_test_value);
    if (kv_test_status != KV_STATUS_OK) {
        free(kv_test_key);
        free(kv_test_value);
    }
    return kv_test_status;
}

static void kv_test_create_destroy(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    KV_TEST_CHECK(kv_test_store != NULL);
    kv_store_destroy(kv_test_store);
    kv_store_destroy(NULL);
}

static void kv_test_reject_invalid_inputs(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    const char *kv_test_value = "unchanged";
    char kv_test_empty[] = "";
    char kv_test_text[] = "value";

    KV_TEST_CHECK(kv_test_store != NULL);
    KV_TEST_CHECK(kv_store_set(NULL, kv_test_text, kv_test_text) == KV_STATUS_INVALID);
    KV_TEST_CHECK(kv_store_set(kv_test_store, NULL, kv_test_text) == KV_STATUS_INVALID);
    KV_TEST_CHECK(kv_store_set(kv_test_store, kv_test_empty, kv_test_text) == KV_STATUS_INVALID);
    KV_TEST_CHECK(kv_store_get(kv_test_store, NULL, &kv_test_value) == KV_STATUS_INVALID);
    KV_TEST_CHECK(kv_test_value == NULL);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "key", NULL) == KV_STATUS_INVALID);
    KV_TEST_CHECK(kv_store_delete(kv_test_store, "") == KV_STATUS_INVALID);
    kv_store_destroy(kv_test_store);
}

static void kv_test_set_and_get(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    const char *kv_test_value = NULL;

    KV_TEST_CHECK(kv_test_store != NULL);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "alpha", "one") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "alpha", &kv_test_value) == KV_STATUS_OK);
    KV_TEST_CHECK(kv_test_value != NULL && strcmp(kv_test_value, "one") == 0);
    kv_store_destroy(kv_test_store);
}

static void kv_test_reject_duplicate(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    char *kv_test_key = kv_test_copy("alpha");
    char *kv_test_value = kv_test_copy("two");
    const char *kv_test_stored_value = NULL;

    KV_TEST_CHECK(kv_test_store != NULL);
    KV_TEST_CHECK(kv_test_key != NULL && kv_test_value != NULL);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "alpha", "one") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_set(kv_test_store, kv_test_key, kv_test_value) == KV_STATUS_EXISTS);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "alpha", &kv_test_stored_value) == KV_STATUS_OK);
    KV_TEST_CHECK(kv_test_stored_value != NULL && strcmp(kv_test_stored_value, "one") == 0);

    free(kv_test_key);
    free(kv_test_value);
    kv_store_destroy(kv_test_store);
}

static void kv_test_delete_and_miss(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    const char *kv_test_value = NULL;

    KV_TEST_CHECK(kv_test_store != NULL);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "alpha", "one") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_delete(kv_test_store, "alpha") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "alpha", &kv_test_value) == KV_STATUS_NOT_FOUND);
    KV_TEST_CHECK(kv_test_value == NULL);
    KV_TEST_CHECK(kv_store_delete(kv_test_store, "alpha") == KV_STATUS_NOT_FOUND);
    kv_store_destroy(kv_test_store);
}

static void kv_test_collision_survives_delete(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    const char *kv_test_value = NULL;

    KV_TEST_CHECK(kv_test_store != NULL);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "key-0", "one") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "key-20", "two") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_delete(kv_test_store, "key-0") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "key-20", &kv_test_value) == KV_STATUS_OK);
    KV_TEST_CHECK(kv_test_value != NULL && strcmp(kv_test_value, "two") == 0);
    KV_TEST_CHECK(kv_test_set_copy(kv_test_store, "key-0", "three") == KV_STATUS_OK);
    KV_TEST_CHECK(kv_store_get(kv_test_store, "key-0", &kv_test_value) == KV_STATUS_OK);
    KV_TEST_CHECK(kv_test_value != NULL && strcmp(kv_test_value, "three") == 0);
    kv_store_destroy(kv_test_store);
}

static void kv_test_numbered_key(char *kv_test_key, size_t kv_test_size, size_t kv_test_index)
{
    const int kv_test_written = snprintf(kv_test_key, kv_test_size, "key-%zu", kv_test_index);
    KV_TEST_CHECK(kv_test_written > 0);
    KV_TEST_CHECK((size_t)kv_test_written < kv_test_size);
}

static struct kv_store *kv_test_create_full_store(void)
{
    struct kv_store *kv_test_store = kv_store_create();
    KV_TEST_CHECK(kv_test_store != NULL);
    if (kv_test_store == NULL) {
        exit(EXIT_FAILURE);
    }

    for (size_t kv_test_index = 0U; kv_test_index < KV_TEST_CAPACITY; ++kv_test_index) {
        char kv_test_key[32];
        kv_test_numbered_key(kv_test_key, sizeof(kv_test_key), kv_test_index);
        KV_TEST_CHECK(kv_test_set_copy(kv_test_store, kv_test_key, "value") == KV_STATUS_OK);
    }

    return kv_test_store;
}

static void kv_test_fill_all_slots(void)
{
    struct kv_store *kv_test_store = kv_test_create_full_store();

    for (size_t kv_test_index = 0U; kv_test_index < KV_TEST_CAPACITY; ++kv_test_index) {
        char kv_test_key[32];
        const char *kv_test_value = NULL;
        kv_test_numbered_key(kv_test_key, sizeof(kv_test_key), kv_test_index);
        KV_TEST_CHECK(kv_store_get(kv_test_store, kv_test_key, &kv_test_value) == KV_STATUS_OK);
        KV_TEST_CHECK(kv_test_value != NULL && strcmp(kv_test_value, "value") == 0);
    }

    kv_store_destroy(kv_test_store);
}

static void kv_test_reject_full_store(void)
{
    struct kv_store *kv_test_store = kv_test_create_full_store();
    char *kv_test_key = kv_test_copy("overflow");
    char *kv_test_value = kv_test_copy("value");

    KV_TEST_CHECK(kv_test_key != NULL && kv_test_value != NULL);
    KV_TEST_CHECK(kv_store_set(kv_test_store, kv_test_key, kv_test_value) == KV_STATUS_FULL);
    free(kv_test_key);
    free(kv_test_value);
    kv_store_destroy(kv_test_store);
}

int main(void)
{
    kv_test_create_destroy();
    kv_test_reject_invalid_inputs();
    kv_test_set_and_get();
    kv_test_reject_duplicate();
    kv_test_delete_and_miss();
    kv_test_collision_survives_delete();
    kv_test_fill_all_slots();
    kv_test_reject_full_store();

    if (kv_test_failures != 0U) {
        fprintf(stderr, "%u kv test failure(s)\n", kv_test_failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
