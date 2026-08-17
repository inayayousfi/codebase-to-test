#include "kv.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define KV_CAPACITY 256U

static_assert((KV_CAPACITY & (KV_CAPACITY - 1U)) == 0U);

enum kv_entry_state {
    KV_ENTRY_EMPTY,
    KV_ENTRY_OCCUPIED,
    KV_ENTRY_DELETED,
};

struct kv_entry {
    enum kv_entry_state kv_entry_state;
    char *kv_entry_key;
    char *kv_entry_value;
};

struct kv_store {
    struct kv_entry kv_store_entries[KV_CAPACITY];
};

enum kv_probe_state {
    KV_PROBE_FOUND,
    KV_PROBE_AVAILABLE,
    KV_PROBE_FULL,
};

struct kv_probe {
    enum kv_probe_state kv_probe_state;
    size_t kv_probe_index;
};

static uint64_t kv_hash(const char *kv_key)
{
    const unsigned char *kv_byte = (const unsigned char *)kv_key;
    uint64_t kv_hash_value = UINT64_C(14695981039346656037);

    while (*kv_byte != '\0') {
        kv_hash_value ^= *kv_byte;
        kv_hash_value *= UINT64_C(1099511628211);
        ++kv_byte;
    }

    return kv_hash_value;
}

static struct kv_probe kv_probe(
    const struct kv_store *kv_store,
    const char *kv_key
)
{
    const size_t kv_missing_index = KV_CAPACITY;
    const size_t kv_start = (size_t)(kv_hash(kv_key) & (KV_CAPACITY - 1U));
    size_t kv_first_deleted = kv_missing_index;

    for (size_t kv_offset = 0U; kv_offset < KV_CAPACITY; ++kv_offset) {
        const size_t kv_index = (kv_start + kv_offset) & (KV_CAPACITY - 1U);
        const struct kv_entry *kv_entry = &kv_store->kv_store_entries[kv_index];

        if (kv_entry->kv_entry_state == KV_ENTRY_OCCUPIED) {
            if (strcmp(kv_entry->kv_entry_key, kv_key) == 0) {
                return (struct kv_probe){KV_PROBE_FOUND, kv_index};
            }
            continue;
        }

        if (kv_entry->kv_entry_state == KV_ENTRY_DELETED) {
            if (kv_first_deleted == kv_missing_index) {
                kv_first_deleted = kv_index;
            }
            continue;
        }

        if (kv_first_deleted != kv_missing_index) {
            return (struct kv_probe){KV_PROBE_AVAILABLE, kv_first_deleted};
        }
        return (struct kv_probe){KV_PROBE_AVAILABLE, kv_index};
    }

    if (kv_first_deleted != kv_missing_index) {
        return (struct kv_probe){KV_PROBE_AVAILABLE, kv_first_deleted};
    }
    return (struct kv_probe){KV_PROBE_FULL, 0U};
}

struct kv_store *kv_store_create(void)
{
    return calloc(1U, sizeof(struct kv_store));
}

void kv_store_destroy(struct kv_store *kv_store)
{
    if (kv_store == NULL) {
        return;
    }

    for (size_t kv_index = 0U; kv_index < KV_CAPACITY; ++kv_index) {
        struct kv_entry *kv_entry = &kv_store->kv_store_entries[kv_index];

        if (kv_entry->kv_entry_state == KV_ENTRY_OCCUPIED) {
            free(kv_entry->kv_entry_key);
            free(kv_entry->kv_entry_value);
        }
    }

    free(kv_store);
}

enum kv_status kv_store_set(
    struct kv_store *kv_store,
    char *kv_key,
    char *kv_value
)
{
    if (
        kv_store == NULL || kv_key == NULL || kv_value == NULL ||
        kv_key[0] == '\0' || kv_value[0] == '\0'
    ) {
        return KV_STATUS_INVALID;
    }

    const struct kv_probe kv_result = kv_probe(kv_store, kv_key);
    if (kv_result.kv_probe_state == KV_PROBE_FOUND) {
        return KV_STATUS_EXISTS;
    }
    if (kv_result.kv_probe_state == KV_PROBE_FULL) {
        return KV_STATUS_FULL;
    }

    struct kv_entry *kv_entry = &kv_store->kv_store_entries[kv_result.kv_probe_index];
    kv_entry->kv_entry_key = kv_key;
    kv_entry->kv_entry_value = kv_value;
    kv_entry->kv_entry_state = KV_ENTRY_OCCUPIED;
    return KV_STATUS_OK;
}

enum kv_status kv_store_get(
    const struct kv_store *kv_store,
    const char *kv_key,
    const char **kv_value
)
{
    if (kv_value == NULL) {
        return KV_STATUS_INVALID;
    }
    *kv_value = NULL;

    if (kv_store == NULL || kv_key == NULL || kv_key[0] == '\0') {
        return KV_STATUS_INVALID;
    }

    const struct kv_probe kv_result = kv_probe(kv_store, kv_key);
    if (kv_result.kv_probe_state != KV_PROBE_FOUND) {
        return KV_STATUS_NOT_FOUND;
    }

    *kv_value = kv_store->kv_store_entries[kv_result.kv_probe_index].kv_entry_value;
    return KV_STATUS_OK;
}

enum kv_status kv_store_delete(
    struct kv_store *kv_store,
    const char *kv_key
)
{
    if (kv_store == NULL || kv_key == NULL || kv_key[0] == '\0') {
        return KV_STATUS_INVALID;
    }

    const struct kv_probe kv_result = kv_probe(kv_store, kv_key);
    if (kv_result.kv_probe_state != KV_PROBE_FOUND) {
        return KV_STATUS_NOT_FOUND;
    }

    struct kv_entry *kv_entry = &kv_store->kv_store_entries[kv_result.kv_probe_index];
    free(kv_entry->kv_entry_key);
    free(kv_entry->kv_entry_value);
    kv_entry->kv_entry_key = NULL;
    kv_entry->kv_entry_value = NULL;
    kv_entry->kv_entry_state = KV_ENTRY_DELETED;
    return KV_STATUS_OK;
}
