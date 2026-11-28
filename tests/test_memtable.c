#include "memtable.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    assert(memtable_create(0) == NULL);
    MemTable *m = memtable_create(2); assert(m && !memtable_is_full(m));
    assert(memtable_put(m, "z", "last") == KV_OK);
    assert(memtable_put(m, "z", "updated") == KV_OK && memtable_count(m) == 1);
    assert(memtable_delete(m, "a") == KV_OK && memtable_is_full(m));
    char value[KV_MAX_VALUE_LEN]; kv_lookup_t result;
    assert(memtable_get(m, "z", value, &result) == KV_OK && result == KV_FOUND && strcmp(value, "updated") == 0);
    assert(memtable_get(m, "a", value, &result) == KV_OK && result == KV_DELETED);
    kv_record_t rows[2]; size_t n;
    assert(memtable_export(m, rows, 2, &n) == KV_OK && n == 2);
    assert(strcmp(rows[0].key, "a") == 0 && rows[0].is_tombstone && strcmp(rows[1].key, "z") == 0);
    assert(memtable_export(m, rows, 1, &n) == KV_ERR_INVALID && n == 0);
    assert(memtable_put(NULL, "a", "b") == KV_ERR_INVALID);
    assert(memtable_put(m, NULL, "b") == KV_ERR_INVALID);
    assert(memtable_put(m, "", "b") == KV_ERR_INVALID);
    assert(memtable_put(m, "a", NULL) == KV_ERR_INVALID);
    char long_key[KV_MAX_KEY_LEN + 1];
    memset(long_key, 'k', sizeof(long_key) - 1); long_key[sizeof(long_key) - 1] = '\0';
    assert(memtable_put(m, long_key, "v") == KV_ERR_INVALID);
    char full_value[KV_MAX_VALUE_LEN];
    memset(full_value, 'v', sizeof(full_value) - 1); full_value[sizeof(full_value) - 1] = '\0';
    assert(memtable_put(m, "max-value", full_value) == KV_OK);
    char oversized_value[KV_MAX_VALUE_LEN + 1];
    memset(oversized_value, 'v', sizeof(oversized_value) - 1); oversized_value[sizeof(oversized_value) - 1] = '\0';
    assert(memtable_put(m, "too-long", oversized_value) == KV_ERR_INVALID);
    assert(memtable_get(m, "", value, &result) == KV_ERR_INVALID);
    assert(memtable_get(m, "z", NULL, &result) == KV_ERR_INVALID);
    assert(memtable_export(m, NULL, 0, &n) == KV_ERR_INVALID);
    assert(memtable_export(m, rows, 2, NULL) == KV_ERR_INVALID);
    memtable_clear(m); assert(memtable_count(m) == 0 && !memtable_is_full(m));
    assert(memtable_put(m, "reused", "value") == KV_OK);
    assert(memtable_count(m) == 1);
    memtable_destroy(m);

    srand(12345u);
    MemTable *random_table = memtable_create(64);
    assert(random_table);
    for (int i = 63; i >= 0; --i) {
        char key[KV_MAX_KEY_LEN], text[KV_MAX_VALUE_LEN];
        (void)snprintf(key, sizeof(key), "random-%03d", i);
        (void)snprintf(text, sizeof(text), "initial-%03d", i);
        assert(memtable_put(random_table, key, text) == KV_OK);
    }
    for (int i = 0; i < 64; ++i) {
        char key[KV_MAX_KEY_LEN], text[KV_MAX_VALUE_LEN];
        (void)snprintf(key, sizeof(key), "random-%03d", i);
        (void)snprintf(text, sizeof(text), "updated-%03d", i);
        assert(memtable_put(random_table, key, text) == KV_OK);
    }
    assert(memtable_count(random_table) == 64);
    kv_record_t random_rows[64];
    assert(memtable_export(random_table, random_rows, 64, &n) == KV_OK && n == 64);
    for (int i = 0; i < 64; ++i) {
        char key[KV_MAX_KEY_LEN], expected[KV_MAX_VALUE_LEN];
        (void)snprintf(key, sizeof(key), "random-%03d", i);
        (void)snprintf(expected, sizeof(expected), "updated-%03d", i);
        assert(strcmp(random_rows[i].key, key) == 0);
        assert(strcmp(random_rows[i].value, expected) == 0);
    }
    memtable_destroy(random_table);
    return 0;
}
