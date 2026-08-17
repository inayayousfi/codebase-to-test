#ifndef KV_H
#define KV_H

#include <stdbool.h>
#include <stddef.h>

#define KV_CAPACITY 256U

enum kv_status {
    KV_STATUS_OK,
    KV_STATUS_NOT_FOUND,
    KV_STATUS_EXISTS,
    KV_STATUS_FULL,
    KV_STATUS_INVALID,
    KV_STATUS_NO_MEMORY,
};

struct kv_store;

typedef bool (*kv_key_predicate)(const char *key, void *context);
typedef void (*kv_key_visitor)(const char *key, void *context);

struct kv_iterator {
    const struct kv_store *store;
    size_t index;
    kv_key_predicate predicate;
    kv_key_visitor visitor;
    void *context;
};

struct kv_store *kv_store_create(void);
void kv_store_destroy(struct kv_store *kv_store);

/* The store copies both strings on success. */
enum kv_status kv_store_set(
    struct kv_store *kv_store,
    const char *kv_key,
    const char *kv_value
);

/* The returned value remains valid until the store changes or is destroyed. */
enum kv_status kv_store_get(
    const struct kv_store *kv_store,
    const char *kv_key,
    const char **kv_value
);

enum kv_status kv_store_delete(
    struct kv_store *kv_store,
    const char *kv_key
);

struct kv_iterator kv_iterator_create(
    const struct kv_store *store,
    kv_key_predicate predicate,
    kv_key_visitor visitor,
    void *context
);
bool kv_iterator_next(struct kv_iterator *iterator);
void kv_iterator_destroy(struct kv_iterator *iterator);

#endif
