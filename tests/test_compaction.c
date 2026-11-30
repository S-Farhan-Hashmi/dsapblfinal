#include "compaction.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define FIRST_PATH "/tmp/mini_lsm_compaction_first.sst"
#define SECOND_PATH "/tmp/mini_lsm_compaction_second.sst"
#define THIRD_PATH "/tmp/mini_lsm_compaction_third.sst"
#define OUTPUT_PATH "/tmp/mini_lsm_compaction_output.sst"

static kv_record_t make_record(const char *key, const char *value,
                               bool tombstone) {
    kv_record_t record = {0};
    snprintf(record.key, sizeof(record.key), "%s", key);
    snprintf(record.value, sizeof(record.value), "%s", value);
    record.is_tombstone = tombstone;
    return record;
}

int main(void) {
    kv_record_t first[] = {
        make_record("alpha", "old-a", false),
        make_record("charlie", "old-c", false),
        make_record("echo", "", true),
    };
    kv_record_t second[] = {
        make_record("bravo", "second-b", false),
        make_record("charlie", "new-c", false),
        make_record("delta", "second-d", false),
    };
    kv_record_t third[] = {
        make_record("alpha", "", true),
        make_record("echo", "new-e", false),
        make_record("foxtrot", "third-f", false),
    };

    assert(sstable_write(FIRST_PATH, first, 3) == KV_OK);
    assert(sstable_write(SECOND_PATH, second, 3) == KV_OK);
    assert(sstable_write(THIRD_PATH, third, 3) == KV_OK);

    SSTable *tables[3] = {0};
    assert(sstable_open(FIRST_PATH, &tables[0]) == KV_OK);
    assert(sstable_open(SECOND_PATH, &tables[1]) == KV_OK);
    assert(sstable_open(THIRD_PATH, &tables[2]) == KV_OK);

    CompactionInput inputs[] = {
        {tables[0], 10},
        {tables[1], 20},
        {tables[2], 30},
    };
    assert(compaction_merge(inputs, 3, OUTPUT_PATH) == KV_OK);

    SSTable *output = NULL;
    assert(sstable_open(OUTPUT_PATH, &output) == KV_OK);
    SSTableIterator *iterator = NULL;
    assert(sstable_iter_open(output, &iterator) == KV_OK);

    kv_record_t record;
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "alpha") == 0 && record.is_tombstone);
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "bravo") == 0 &&
           strcmp(record.value, "second-b") == 0);
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "charlie") == 0 &&
           strcmp(record.value, "new-c") == 0);
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "delta") == 0);
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "echo") == 0 &&
           !record.is_tombstone &&
           strcmp(record.value, "new-e") == 0);
    assert(sstable_iter_next(iterator, &record));
    assert(strcmp(record.key, "foxtrot") == 0);
    assert(!sstable_iter_next(iterator, &record));

    sstable_iter_close(iterator);
    sstable_close(output);
    for (size_t i = 0; i < 3; ++i) {
        sstable_close(tables[i]);
    }

    assert(unlink(FIRST_PATH) == 0);
    assert(unlink(SECOND_PATH) == 0);
    assert(unlink(THIRD_PATH) == 0);
    assert(unlink(OUTPUT_PATH) == 0);
    return 0;
}
