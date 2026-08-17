#ifndef KV_H
#define KV_H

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

typedef char *(*kv_copy_value_fn)(const char *value, void *context);

struct kv_rename_request {
    const char *source;
    const char *destination;
    const char *source_value;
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

/* source_value must be the current value returned for source. */
enum kv_status kv_store_rename(
    struct kv_store *kv_store,
    const struct kv_rename_request *request,
    kv_copy_value_fn copy_value,
    void *copy_context
);

#endif
