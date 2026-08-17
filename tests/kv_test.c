#include "kv.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_lifecycle(void)
{
    struct kv_store *store = kv_store_create();
    assert(store != NULL);
    kv_store_destroy(store);
    kv_store_destroy(NULL);
}

static void test_invalid_arguments(void)
{
    struct kv_store *store = kv_store_create();
    const char *value = "unchanged";

    assert(store != NULL);
    assert(kv_store_set(NULL, "key", "value") == KV_STATUS_INVALID);
    assert(kv_store_set(store, NULL, "value") == KV_STATUS_INVALID);
    assert(kv_store_set(store, "", "value") == KV_STATUS_INVALID);
    assert(kv_store_set(store, "key", "") == KV_STATUS_INVALID);
    assert(kv_store_get(store, NULL, &value) == KV_STATUS_INVALID);
    assert(value == NULL);
    assert(kv_store_get(store, "key", NULL) == KV_STATUS_INVALID);
    assert(kv_store_delete(store, "") == KV_STATUS_INVALID);
    kv_store_destroy(store);
}

static void test_store_copies_strings(void)
{
    struct kv_store *store = kv_store_create();
    char key[] = "alpha";
    char value[] = "one";
    const char *stored = NULL;

    assert(store != NULL);
    assert(kv_store_set(store, key, value) == KV_STATUS_OK);
    key[0] = 'x';
    value[0] = 'x';
    assert(kv_store_get(store, "alpha", &stored) == KV_STATUS_OK);
    assert(strcmp(stored, "one") == 0);
    kv_store_destroy(store);
}

static void test_duplicate_and_delete(void)
{
    struct kv_store *store = kv_store_create();
    const char *value = NULL;

    assert(store != NULL);
    assert(kv_store_set(store, "alpha", "one") == KV_STATUS_OK);
    assert(kv_store_set(store, "alpha", "two") == KV_STATUS_EXISTS);
    assert(kv_store_get(store, "alpha", &value) == KV_STATUS_OK);
    assert(strcmp(value, "one") == 0);
    assert(kv_store_delete(store, "alpha") == KV_STATUS_OK);
    assert(kv_store_get(store, "alpha", &value) == KV_STATUS_NOT_FOUND);
    assert(value == NULL);
    assert(kv_store_delete(store, "alpha") == KV_STATUS_NOT_FOUND);
    kv_store_destroy(store);
}

static void test_collision_survives_delete(void)
{
    struct kv_store *store = kv_store_create();
    const char *value = NULL;

    assert(store != NULL);
    assert(kv_store_set(store, "key-0", "one") == KV_STATUS_OK);
    assert(kv_store_set(store, "key-20", "two") == KV_STATUS_OK);
    assert(kv_store_delete(store, "key-0") == KV_STATUS_OK);
    assert(kv_store_get(store, "key-20", &value) == KV_STATUS_OK);
    assert(strcmp(value, "two") == 0);
    assert(kv_store_set(store, "key-0", "three") == KV_STATUS_OK);
    assert(kv_store_get(store, "key-0", &value) == KV_STATUS_OK);
    assert(strcmp(value, "three") == 0);
    kv_store_destroy(store);
}

static void test_capacity(void)
{
    struct kv_store *store = kv_store_create();
    char key[32];

    assert(store != NULL);
    for (size_t index = 0U; index < KV_CAPACITY; ++index) {
        int length = snprintf(key, sizeof(key), "key-%zu", index);
        assert(length > 0 && (size_t)length < sizeof(key));
        assert(kv_store_set(store, key, "value") == KV_STATUS_OK);
    }
    assert(kv_store_set(store, "overflow", "value") == KV_STATUS_FULL);

    for (size_t index = 0U; index < KV_CAPACITY; ++index) {
        const char *value = NULL;
        int length = snprintf(key, sizeof(key), "key-%zu", index);
        assert(length > 0 && (size_t)length < sizeof(key));
        assert(kv_store_get(store, key, &value) == KV_STATUS_OK);
        assert(strcmp(value, "value") == 0);
    }
    kv_store_destroy(store);
}

static void test_custom_capacity(void)
{
    struct kv_options_builder builder;
    struct kv_options options;
    kv_options_builder_init(&builder);
    assert(kv_options_builder_set_capacity(&builder, 2U) == KV_STATUS_OK);
    assert(kv_options_builder_build(&builder, &options) == KV_STATUS_OK);
    struct kv_store *store = kv_store_create_with_options(&options);
    assert(store != NULL);
    assert(kv_store_set(store, "a", "one") == KV_STATUS_OK);
    assert(kv_store_set(store, "b", "two") == KV_STATUS_OK);
    assert(kv_store_set(store, "c", "three") == KV_STATUS_FULL);
    kv_store_destroy(store);
}

static void test_rejects_impossible_capacity(void)
{
    struct kv_options_builder builder;
    kv_options_builder_init(&builder);
    size_t impossible = SIZE_MAX - (SIZE_MAX >> 1U);
    assert(kv_options_builder_set_capacity(&builder, impossible) == KV_STATUS_INVALID);
}

int main(void)
{
    test_lifecycle();
    test_invalid_arguments();
    test_store_copies_strings();
    test_duplicate_and_delete();
    test_collision_survives_delete();
    test_capacity();
    test_custom_capacity();
    test_rejects_impossible_capacity();
}
