#include "kv.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct stress_config {
    uint32_t seed;
    size_t operations;
    size_t key_space;
};

enum operation_kind { OPERATION_SET, OPERATION_GET, OPERATION_DELETE };

struct operation {
    enum operation_kind kind;
    size_t key_index;
    char key[32];
    char value[32];
};

struct generator {
    uint32_t state;
    struct stress_config config;
};

struct model_entry {
    bool present;
    char value[32];
};

struct expected_result {
    enum kv_status status;
    const char *value;
};

struct actual_result {
    enum kv_status status;
    const char *value;
};

struct stress_report {
    size_t generated;
    size_t executed;
    size_t verified;
    size_t failures;
};

static uint32_t generator_next(struct generator *generator)
{
    generator->state = generator->state * UINT32_C(1664525) + UINT32_C(1013904223);
    return generator->state;
}

static struct operation generate_operation(struct generator *generator)
{
    struct operation operation = {0};
    operation.kind = (enum operation_kind)(generator_next(generator) % 3U);
    operation.key_index = generator_next(generator) % generator->config.key_space;
    int key_length = snprintf(operation.key, sizeof(operation.key), "key-%zu", operation.key_index);
    int value_length = snprintf(operation.value, sizeof(operation.value), "value-%u", generator_next(generator));
    assert(key_length > 0 && (size_t)key_length < sizeof(operation.key));
    assert(value_length > 0 && (size_t)value_length < sizeof(operation.value));
    return operation;
}

static struct expected_result apply_model(
    struct model_entry *model,
    const struct operation *operation
)
{
    struct model_entry *entry = &model[operation->key_index];
    if (operation->kind == OPERATION_SET) {
        if (entry->present) {
            return (struct expected_result){KV_STATUS_EXISTS, NULL};
        }
        entry->present = true;
        memcpy(entry->value, operation->value, sizeof(entry->value));
        return (struct expected_result){KV_STATUS_OK, NULL};
    }
    if (operation->kind == OPERATION_DELETE) {
        if (!entry->present) {
            return (struct expected_result){KV_STATUS_NOT_FOUND, NULL};
        }
        entry->present = false;
        return (struct expected_result){KV_STATUS_OK, NULL};
    }
    if (!entry->present) {
        return (struct expected_result){KV_STATUS_NOT_FOUND, NULL};
    }
    return (struct expected_result){KV_STATUS_OK, entry->value};
}

static struct actual_result apply_store(
    struct kv_store *store,
    const struct operation *operation
)
{
    const char *value = NULL;
    if (operation->kind == OPERATION_SET) {
        return (struct actual_result){kv_store_set(store, operation->key, operation->value), NULL};
    }
    if (operation->kind == OPERATION_DELETE) {
        return (struct actual_result){kv_store_delete(store, operation->key), NULL};
    }
    enum kv_status status = kv_store_get(store, operation->key, &value);
    return (struct actual_result){status, value};
}

static bool compare_results(struct expected_result expected, struct actual_result actual)
{
    if (expected.status != actual.status) {
        return false;
    }
    if (expected.value == NULL || actual.value == NULL) {
        return expected.value == actual.value;
    }
    return strcmp(expected.value, actual.value) == 0;
}

static void record_result(struct stress_report *report, bool matched)
{
    ++report->executed;
    if (matched) {
        ++report->verified;
    } else {
        ++report->failures;
    }
}

static struct stress_report run_stress_suite(struct stress_config config)
{
    struct generator generator = {config.seed, config};
    struct model_entry model[64] = {0};
    struct stress_report report = {0};
    struct kv_store *store = kv_store_create();

    assert(config.key_space <= sizeof(model) / sizeof(model[0]));
    assert(store != NULL);
    for (size_t index = 0U; index < config.operations; ++index) {
        struct operation operation = generate_operation(&generator);
        ++report.generated;
        struct expected_result expected = apply_model(model, &operation);
        struct actual_result actual = apply_store(store, &operation);
        record_result(&report, compare_results(expected, actual));
    }
    kv_store_destroy(store);
    return report;
}

static void print_report(const struct stress_report *report)
{
    printf(
        "generated=%zu executed=%zu verified=%zu failures=%zu\n",
        report->generated,
        report->executed,
        report->verified,
        report->failures
    );
}

int main(void)
{
    struct stress_config config = {UINT32_C(0x5eed), 10000U, 32U};
    struct stress_report report = run_stress_suite(config);
    print_report(&report);
    assert(report.generated == config.operations);
    assert(report.executed == config.operations);
    assert(report.verified == config.operations);
    assert(report.failures == 0U);
}
