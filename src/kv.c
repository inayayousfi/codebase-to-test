#include "kv.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static_assert((KV_CAPACITY & (KV_CAPACITY - 1U)) == 0U);

enum entry_state {
    ENTRY_EMPTY,
    ENTRY_OCCUPIED,
    ENTRY_DELETED,
};

struct entry {
    enum entry_state state;
    char *key;
    char *value;
};

struct kv_store {
    struct entry entries[KV_CAPACITY];
};

enum probe_state {
    PROBE_FOUND,
    PROBE_AVAILABLE,
    PROBE_FULL,
};

struct probe {
    enum probe_state state;
    size_t index;
};

static char *copy_string(const char *source)
{
    size_t size = strlen(source) + 1U;
    char *copy = malloc(size);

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
    size_t first_deleted = KV_CAPACITY;
    size_t start = (size_t)(hash(key) & (KV_CAPACITY - 1U));

    for (size_t offset = 0U; offset < KV_CAPACITY; ++offset) {
        size_t index = (start + offset) & (KV_CAPACITY - 1U);
        const struct entry *entry = &store->entries[index];

        if (entry->state == ENTRY_OCCUPIED) {
            if (strcmp(entry->key, key) == 0) {
                return (struct probe){PROBE_FOUND, index};
            }
            continue;
        }

        if (entry->state == ENTRY_DELETED) {
            if (first_deleted == KV_CAPACITY) {
                first_deleted = index;
            }
            continue;
        }

        index = first_deleted == KV_CAPACITY ? index : first_deleted;
        return (struct probe){PROBE_AVAILABLE, index};
    }

    if (first_deleted != KV_CAPACITY) {
        return (struct probe){PROBE_AVAILABLE, first_deleted};
    }
    return (struct probe){PROBE_FULL, 0U};
}

struct kv_store *kv_store_create(void)
{
    return calloc(1U, sizeof(struct kv_store));
}

void kv_store_destroy(struct kv_store *store)
{
    if (store == NULL) {
        return;
    }

    for (size_t index = 0U; index < KV_CAPACITY; ++index) {
        struct entry *entry = &store->entries[index];
        if (entry->state == ENTRY_OCCUPIED) {
            free(entry->key);
            free(entry->value);
        }
    }
    free(store);
}

enum kv_status kv_store_set(
    struct kv_store *store,
    const char *key,
    const char *value
)
{
    if (
        store == NULL || key == NULL || value == NULL ||
        key[0] == '\0' || value[0] == '\0'
    ) {
        return KV_STATUS_INVALID;
    }

    struct probe result = probe(store, key);
    if (result.state == PROBE_FOUND) {
        return KV_STATUS_EXISTS;
    }
    if (result.state == PROBE_FULL) {
        return KV_STATUS_FULL;
    }

    char *key_copy = copy_string(key);
    if (key_copy == NULL) {
        return KV_STATUS_NO_MEMORY;
    }
    char *value_copy = copy_string(value);
    if (value_copy == NULL) {
        free(key_copy);
        return KV_STATUS_NO_MEMORY;
    }

    struct entry *entry = &store->entries[result.index];
    entry->key = key_copy;
    entry->value = value_copy;
    entry->state = ENTRY_OCCUPIED;
    return KV_STATUS_OK;
}

enum kv_status kv_store_get(
    const struct kv_store *store,
    const char *key,
    const char **value
)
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
    free(entry->key);
    free(entry->value);
    entry->key = NULL;
    entry->value = NULL;
    entry->state = ENTRY_DELETED;
    return KV_STATUS_OK;
}

enum kv_status kv_store_rename(
    struct kv_store *store,
    const struct kv_rename_request *request,
    kv_copy_value_fn copy_value,
    void *copy_context
)
{
    if (
        store == NULL || request == NULL || copy_value == NULL ||
        request->source == NULL || request->destination == NULL ||
        request->source_value == NULL || request->source[0] == '\0' ||
        request->destination[0] == '\0' || request->source_value[0] == '\0'
    ) {
        return KV_STATUS_INVALID;
    }

    struct probe source = probe(store, request->source);
    if (source.state != PROBE_FOUND) {
        return KV_STATUS_NOT_FOUND;
    }
    if (store->entries[source.index].value != request->source_value) {
        return KV_STATUS_INVALID;
    }

    struct probe destination = probe(store, request->destination);
    if (destination.state == PROBE_FOUND) {
        return KV_STATUS_EXISTS;
    }

    char *key_copy = copy_string(request->destination);
    if (key_copy == NULL) {
        return KV_STATUS_NO_MEMORY;
    }
    char *value_copy = copy_value(request->source_value, copy_context);
    if (value_copy == NULL) {
        free(key_copy);
        return KV_STATUS_NO_MEMORY;
    }

    size_t destination_index = destination.state == PROBE_FULL
        ? source.index
        : destination.index;
    struct entry *source_entry = &store->entries[source.index];
    struct entry *destination_entry = &store->entries[destination_index];

    free(source_entry->key);
    free(source_entry->value);
    source_entry->key = NULL;
    source_entry->value = NULL;
    source_entry->state = ENTRY_DELETED;

    destination_entry->key = key_copy;
    destination_entry->value = value_copy;
    destination_entry->state = ENTRY_OCCUPIED;
    return KV_STATUS_OK;
}
