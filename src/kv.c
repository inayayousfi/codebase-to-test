#include "kv.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum entry_state { ENTRY_EMPTY, ENTRY_OCCUPIED, ENTRY_DELETED };

struct entry {
    enum entry_state state;
    char *key;
    char *value;
};

struct kv_store {
    struct entry *entries;
    size_t capacity;
    struct kv_allocator allocator;
};

enum probe_state { PROBE_FOUND, PROBE_AVAILABLE, PROBE_FULL };

struct probe {
    enum probe_state state;
    size_t index;
};

static void *default_allocate(size_t size, void *context)
{
    (void)context;
    return malloc(size);
}

static void default_release(void *address, void *context)
{
    (void)context;
    free(address);
}

static struct kv_allocator default_allocator(void)
{
    return (struct kv_allocator){default_allocate, default_release, NULL};
}

static int valid_capacity(size_t capacity)
{
    return
        capacity != 0U &&
        (capacity & (capacity - 1U)) == 0U &&
        capacity <= SIZE_MAX / sizeof(struct entry);
}

void kv_options_builder_init(struct kv_options_builder *builder)
{
    if (builder == NULL) {
        return;
    }
    builder->options.capacity = KV_CAPACITY;
    builder->options.allocator = default_allocator();
    builder->has_capacity = 0;
}

enum kv_status kv_options_builder_set_capacity(
    struct kv_options_builder *builder,
    size_t capacity
)
{
    if (builder == NULL || !valid_capacity(capacity)) {
        return KV_STATUS_INVALID;
    }
    builder->options.capacity = capacity;
    builder->has_capacity = 1;
    return KV_STATUS_OK;
}

enum kv_status kv_options_builder_set_allocator(
    struct kv_options_builder *builder,
    struct kv_allocator allocator
)
{
    if (builder == NULL || allocator.allocate == NULL || allocator.release == NULL) {
        return KV_STATUS_INVALID;
    }
    builder->options.allocator = allocator;
    return KV_STATUS_OK;
}

enum kv_status kv_options_builder_build(
    const struct kv_options_builder *builder,
    struct kv_options *options
)
{
    if (
        builder == NULL || options == NULL ||
        !valid_capacity(builder->options.capacity) ||
        builder->options.allocator.allocate == NULL ||
        builder->options.allocator.release == NULL
    ) {
        return KV_STATUS_INVALID;
    }
    *options = builder->options;
    return KV_STATUS_OK;
}

static char *copy_string(struct kv_store *store, const char *source)
{
    size_t size = strlen(source) + 1U;
    char *copy = store->allocator.allocate(size, store->allocator.context);
    if (copy != NULL) {
        memcpy(copy, source, size);
    }
    return copy;
}

static uint64_t hash(const char *key)
{
    const unsigned char *byte = (const unsigned char *)key;
    uint64_t value = UINT64_C(14695981039346656037);
    while (*byte != '\0') {
        value ^= *byte++;
        value *= UINT64_C(1099511628211);
    }
    return value;
}

static struct probe probe(const struct kv_store *store, const char *key)
{
    size_t first_deleted = store->capacity;
    size_t start = (size_t)(hash(key) & (store->capacity - 1U));

    for (size_t offset = 0U; offset < store->capacity; ++offset) {
        size_t index = (start + offset) & (store->capacity - 1U);
        const struct entry *entry = &store->entries[index];
        if (entry->state == ENTRY_OCCUPIED) {
            if (strcmp(entry->key, key) == 0) {
                return (struct probe){PROBE_FOUND, index};
            }
            continue;
        }
        if (entry->state == ENTRY_DELETED) {
            if (first_deleted == store->capacity) {
                first_deleted = index;
            }
            continue;
        }
        index = first_deleted == store->capacity ? index : first_deleted;
        return (struct probe){PROBE_AVAILABLE, index};
    }
    if (first_deleted != store->capacity) {
        return (struct probe){PROBE_AVAILABLE, first_deleted};
    }
    return (struct probe){PROBE_FULL, 0U};
}

struct kv_store *kv_store_create_with_options(const struct kv_options *options)
{
    if (
        options == NULL || !valid_capacity(options->capacity) ||
        options->allocator.allocate == NULL || options->allocator.release == NULL
    ) {
        return NULL;
    }

    struct kv_store *store =
        options->allocator.allocate(sizeof(*store), options->allocator.context);
    if (store == NULL) {
        return NULL;
    }
    store->allocator = options->allocator;
    store->capacity = options->capacity;
    store->entries = store->allocator.allocate(
        store->capacity * sizeof(*store->entries),
        store->allocator.context
    );
    if (store->entries == NULL) {
        store->allocator.release(store, store->allocator.context);
        return NULL;
    }
    memset(store->entries, 0, store->capacity * sizeof(*store->entries));
    return store;
}

struct kv_store *kv_store_create(void)
{
    struct kv_options_builder builder;
    struct kv_options options;
    kv_options_builder_init(&builder);
    if (kv_options_builder_build(&builder, &options) != KV_STATUS_OK) {
        return NULL;
    }
    return kv_store_create_with_options(&options);
}

void kv_store_destroy(struct kv_store *store)
{
    if (store == NULL) {
        return;
    }
    for (size_t index = 0U; index < store->capacity; ++index) {
        struct entry *entry = &store->entries[index];
        if (entry->state == ENTRY_OCCUPIED) {
            store->allocator.release(entry->key, store->allocator.context);
            store->allocator.release(entry->value, store->allocator.context);
        }
    }
    store->allocator.release(store->entries, store->allocator.context);
    store->allocator.release(store, store->allocator.context);
}

enum kv_status kv_store_set(struct kv_store *store, const char *key, const char *value)
{
    if (store == NULL || key == NULL || value == NULL || key[0] == '\0' || value[0] == '\0') {
        return KV_STATUS_INVALID;
    }
    struct probe result = probe(store, key);
    if (result.state == PROBE_FOUND) {
        return KV_STATUS_EXISTS;
    }
    if (result.state == PROBE_FULL) {
        return KV_STATUS_FULL;
    }
    char *key_copy = copy_string(store, key);
    if (key_copy == NULL) {
        return KV_STATUS_NO_MEMORY;
    }
    char *value_copy = copy_string(store, value);
    if (value_copy == NULL) {
        store->allocator.release(key_copy, store->allocator.context);
        return KV_STATUS_NO_MEMORY;
    }
    store->entries[result.index] = (struct entry){ENTRY_OCCUPIED, key_copy, value_copy};
    return KV_STATUS_OK;
}

enum kv_status kv_store_get(const struct kv_store *store, const char *key, const char **value)
{
    if (value == NULL) {
        return KV_STATUS_INVALID;
    }
    *value = NULL;
    if (store == NULL || key == NULL || key[0] == '\0') {
        return KV_STATUS_INVALID;
    }
    struct probe result = probe(store, key);
    if (result.state != PROBE_FOUND) {
        return KV_STATUS_NOT_FOUND;
    }
    *value = store->entries[result.index].value;
    return KV_STATUS_OK;
}

enum kv_status kv_store_delete(struct kv_store *store, const char *key)
{
    if (store == NULL || key == NULL || key[0] == '\0') {
        return KV_STATUS_INVALID;
    }
    struct probe result = probe(store, key);
    if (result.state != PROBE_FOUND) {
        return KV_STATUS_NOT_FOUND;
    }
    struct entry *entry = &store->entries[result.index];
    store->allocator.release(entry->key, store->allocator.context);
    store->allocator.release(entry->value, store->allocator.context);
    *entry = (struct entry){ENTRY_DELETED, NULL, NULL};
    return KV_STATUS_OK;
}
