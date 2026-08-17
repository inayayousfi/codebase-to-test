#ifndef KV_H
#define KV_H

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

typedef void *(*kv_allocate_fn)(size_t size, void *context);
typedef void (*kv_release_fn)(void *address, void *context);

struct kv_allocator {
    kv_allocate_fn allocate;
    kv_release_fn release;
    void *context;
};

struct kv_options {
    size_t capacity;
    struct kv_allocator allocator;
};

struct kv_options_builder {
    struct kv_options options;
    int has_capacity;
};

struct kv_store;

void kv_options_builder_init(struct kv_options_builder *builder);
enum kv_status kv_options_builder_set_capacity(
    struct kv_options_builder *builder,
    size_t capacity
);
enum kv_status kv_options_builder_set_allocator(
    struct kv_options_builder *builder,
    struct kv_allocator allocator
);
enum kv_status kv_options_builder_build(
    const struct kv_options_builder *builder,
    struct kv_options *options
);

struct kv_store *kv_store_create(void);
struct kv_store *kv_store_create_with_options(const struct kv_options *options);
void kv_store_destroy(struct kv_store *store);
enum kv_status kv_store_set(struct kv_store *store, const char *key, const char *value);
enum kv_status kv_store_get(
    const struct kv_store *store,
    const char *key,
    const char **value
);
enum kv_status kv_store_delete(struct kv_store *store, const char *key);

#endif
