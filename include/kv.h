#ifndef KV_H
#define KV_H

enum kv_status {
    KV_STATUS_OK,
    KV_STATUS_NOT_FOUND,
    KV_STATUS_EXISTS,
    KV_STATUS_FULL,
    KV_STATUS_INVALID,
};

struct kv_store;

struct kv_store *kv_store_create(void);
void kv_store_destroy(struct kv_store *kv_store);

/* On success, the store takes ownership of both strings. */
enum kv_status kv_store_set(
    struct kv_store *kv_store,
    char *kv_key,
    char *kv_value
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

#endif
