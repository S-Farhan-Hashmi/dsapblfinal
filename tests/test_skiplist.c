#include "skiplist.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RANDOM_RECORDS 300

int main(void) {
    srand(0xC0FFEEu);
    SkipList *s = skiplist_create();
    assert(s && skiplist_count(s) == 0);
    kv_record_t record;
    assert(!skiplist_find(s, "absent", &record));
    assert(skiplist_to_array(s, NULL, 0) == 0);

    char keys[RANDOM_RECORDS][KV_MAX_KEY_LEN];
    int order[RANDOM_RECORDS];
    for (int i = 0; i < RANDOM_RECORDS; ++i) {
        (void)snprintf(keys[i], sizeof(keys[i]), "key-%04d", i);
        order[i] = i;
    }
    for (int i = RANDOM_RECORDS - 1; i > 0; --i) {
        int j = rand() % (i + 1);
        int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
    }
    for (int i = 0; i < RANDOM_RECORDS; ++i) {
        char value[KV_MAX_VALUE_LEN];
        (void)snprintf(value, sizeof(value), "value-%04d", order[i]);
        assert(skiplist_upsert(s, keys[order[i]], value, false) == KV_OK);
    }
    assert(skiplist_count(s) == RANDOM_RECORDS);
    kv_record_t *rows = malloc(RANDOM_RECORDS * sizeof(*rows));
    assert(rows);
    assert(skiplist_to_array(s, rows, RANDOM_RECORDS) == RANDOM_RECORDS);
    for (int i = 0; i < RANDOM_RECORDS; ++i) {
        assert(strcmp(rows[i].key, keys[i]) == 0);
        assert(!rows[i].is_tombstone);
        assert(skiplist_find(s, keys[i], &record));
        assert(strcmp(record.key, keys[i]) == 0);
    }
    free(rows);

    assert(skiplist_upsert(s, "key-0100", "updated", false) == KV_OK);
    assert(skiplist_count(s) == RANDOM_RECORDS);
    assert(skiplist_find(s, "key-0100", &record) && strcmp(record.value, "updated") == 0);
    assert(skiplist_upsert(s, "key-0100", "", true) == KV_OK);
    assert(skiplist_find(s, "key-0100", &record) && record.is_tombstone);
    kv_record_t limited[3];
    assert(skiplist_to_array(s, limited, 3) == 3);
    assert(strcmp(limited[0].key, "key-0000") == 0);
    assert(strcmp(limited[1].key, "key-0001") == 0);
    assert(strcmp(limited[2].key, "key-0002") == 0);

    char longest_key[KV_MAX_KEY_LEN];
    memset(longest_key, 'k', KV_MAX_KEY_LEN - 1);
    longest_key[KV_MAX_KEY_LEN - 1] = '\0';
    assert(skiplist_upsert(s, longest_key, "v", false) == KV_OK);
    char oversized_key[KV_MAX_KEY_LEN + 1];
    memset(oversized_key, 'k', sizeof(oversized_key) - 1);
    oversized_key[sizeof(oversized_key) - 1] = '\0';
    assert(skiplist_upsert(s, oversized_key, "v", false) == KV_ERR_INVALID);
    assert(skiplist_upsert(s, "", "v", false) == KV_ERR_INVALID);
    assert(skiplist_upsert(s, "ok", NULL, false) == KV_ERR_INVALID);
    char oversized_value[KV_MAX_VALUE_LEN + 1];
    memset(oversized_value, 'v', sizeof(oversized_value) - 1);
    oversized_value[sizeof(oversized_value) - 1] = '\0';
    assert(skiplist_upsert(s, "ok", oversized_value, false) == KV_ERR_INVALID);
    assert(skiplist_upsert(NULL, "a", "b", false) == KV_ERR_INVALID);
    assert(!skiplist_find(s, NULL, &record));
    assert(!skiplist_find(s, "a", NULL));

    skiplist_clear(s);
    assert(skiplist_count(s) == 0);
    assert(skiplist_upsert(s, "reuse", "yes", false) == KV_OK);
    assert(skiplist_find(s, "reuse", &record));
    skiplist_destroy(s);
    skiplist_destroy(NULL);
    return 0;
}
