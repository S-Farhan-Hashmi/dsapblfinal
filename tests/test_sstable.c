#include "sstable.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SSTABLE_TEST_PATH "/tmp/mini_lsm_phase2.sst"
#define SSTABLE_EMPTY_PATH "/tmp/mini_lsm_phase2_empty.sst"
#define SSTABLE_PARTIAL_PATH "/tmp/mini_lsm_phase2_partial.sst"

int main(void) {
    kv_record_t records[5] = {0};
    strcpy(records[0].key, "alpha");
    strcpy(records[0].value, "first");
    strcpy(records[1].key, "middle");
    strcpy(records[1].value, "second");
    records[1].is_tombstone = true;
    strcpy(records[2].key, "omega");
    strcpy(records[2].value, "third");
    memset(records[3].key, 'y', KV_MAX_KEY_LEN - 1);
    records[3].key[KV_MAX_KEY_LEN - 1] = '\0';
    memset(records[3].value, 'v', KV_MAX_VALUE_LEN - 1);
    records[3].value[KV_MAX_VALUE_LEN - 1] = '\0';
    strcpy(records[4].key, "zeta");
    strcpy(records[4].value, "");
    records[4].is_tombstone = true;

    kv_record_t originals[5];
    memcpy(originals, records, sizeof(records));
    SSTable *sstable = NULL;

    assert(sstable_write(NULL, records, 5) == KV_ERR_INVALID);
    assert(sstable_write("", records, 5) == KV_ERR_INVALID);
    assert(sstable_write(SSTABLE_TEST_PATH, NULL, 1) == KV_ERR_INVALID);
    assert(sstable_write(SSTABLE_TEST_PATH, records, 5) == KV_OK);
    assert(memcmp(records, originals, sizeof(records)) == 0);

    FILE *full_probe = fopen("/dev/full", "wb");
    if (full_probe) {
        assert(fclose(full_probe) == 0);
        assert(sstable_write("/dev/full", records, 1) == KV_ERR_IO);
    }

    sstable = (SSTable *)1;
    assert(sstable_open(NULL, &sstable) == KV_ERR_INVALID);
    assert(sstable == NULL);
    sstable = (SSTable *)1;
    assert(sstable_open("", &sstable) == KV_ERR_INVALID);
    assert(sstable == NULL);

    FILE *raw = fopen(SSTABLE_TEST_PATH, "rb");
    assert(raw != NULL);
    kv_record_t on_disk[5];
    assert(fread(on_disk, sizeof(on_disk[0]), 5, raw) == 5);
    assert(fgetc(raw) == EOF);
    assert(fclose(raw) == 0);
    assert(memcmp(on_disk, records, sizeof(records)) == 0);

    assert(sstable_open(SSTABLE_TEST_PATH, &sstable) == KV_OK);
    assert(sstable != NULL);

    char value[KV_MAX_VALUE_LEN];
    kv_lookup_t lookup;

    assert(sstable_get(sstable, "alpha", value, &lookup) == KV_OK);
    assert(lookup == KV_FOUND && strcmp(value, "first") == 0);
    assert(sstable_get(sstable, "omega", value, &lookup) == KV_OK);
    assert(lookup == KV_FOUND && strcmp(value, "third") == 0);
    assert(sstable_get(sstable, "middle", NULL, &lookup) == KV_OK);
    assert(lookup == KV_DELETED);
    assert(sstable_get(sstable, "zeta", NULL, &lookup) == KV_OK);
    assert(lookup == KV_DELETED);
    assert(sstable_get(sstable, records[3].key, value, &lookup) == KV_OK);
    assert(lookup == KV_FOUND && strcmp(value, records[3].value) == 0);
    strcpy(value, "unchanged");
    assert(sstable_get(sstable, "missing", value, &lookup) == KV_OK);
    assert(lookup == KV_NOT_FOUND && strcmp(value, "unchanged") == 0);
    assert(sstable_get(sstable, "before", value, &lookup) == KV_OK);
    assert(lookup == KV_NOT_FOUND);
    assert(sstable_get(sstable, "zzzz", value, &lookup) == KV_OK);
    assert(lookup == KV_NOT_FOUND);

    assert(sstable_get(sstable, "alpha", value, &lookup) == KV_OK);
    assert(lookup == KV_FOUND && strcmp(value, "first") == 0);
    assert(sstable_get(sstable, "middle", value, &lookup) == KV_OK);
    assert(lookup == KV_DELETED);

    SSTableIterator *iterator = NULL;
    assert(sstable_iter_open(NULL, &iterator) == KV_ERR_INVALID);
    assert(iterator == NULL);
    assert(sstable_iter_open(sstable, NULL) == KV_ERR_INVALID);
    iterator = (SSTableIterator *)1;
    assert(sstable_iter_open(NULL, &iterator) == KV_ERR_INVALID);
    assert(iterator == NULL);
    iterator = NULL;
    assert(sstable_iter_open(sstable, &iterator) == KV_OK);
    assert(iterator != NULL);

    for (size_t i = 0; i < 5; ++i) {
        kv_record_t iter_record;
        assert(sstable_iter_next(iterator, &iter_record));
        assert(strcmp(iter_record.key, records[i].key) == 0);
        assert(strcmp(iter_record.value, records[i].value) == 0);
        assert(iter_record.is_tombstone == records[i].is_tombstone);
    }
    kv_record_t iter_record;
    assert(!sstable_iter_next(iterator, &iter_record));
    assert(!sstable_iter_next(NULL, &iter_record));

    assert(sstable_iter_next(NULL, NULL) == false);
    assert(sstable_iter_next(iterator, NULL) == false);
    sstable_iter_close(iterator);
    sstable_iter_close(NULL);

    SSTableIterator *first = NULL;
    SSTableIterator *second = NULL;
    assert(sstable_iter_open(sstable, &first) == KV_OK);
    assert(sstable_iter_open(sstable, &second) == KV_OK);
    assert(sstable_iter_next(first, &iter_record));
    assert(strcmp(iter_record.key, "alpha") == 0);
    assert(sstable_iter_next(second, &iter_record));
    assert(strcmp(iter_record.key, "alpha") == 0);
    assert(sstable_iter_next(first, &iter_record));
    assert(strcmp(iter_record.key, "middle") == 0);
    assert(sstable_iter_next(second, &iter_record));
    assert(strcmp(iter_record.key, "middle") == 0);
    sstable_iter_close(first);
    sstable_iter_close(second);

    SSTableIterator *interaction = NULL;
    assert(sstable_iter_open(sstable, &interaction) == KV_OK);
    assert(sstable_iter_next(interaction, &iter_record));
    assert(strcmp(iter_record.key, "alpha") == 0);
    assert(sstable_get(sstable, "zeta", NULL, &lookup) == KV_OK);
    assert(lookup == KV_DELETED);
    assert(sstable_iter_next(interaction, &iter_record));
    assert(strcmp(iter_record.key, "middle") == 0);
    assert(sstable_iter_next(interaction, &iter_record));
    assert(strcmp(iter_record.key, "omega") == 0);
    sstable_iter_close(interaction);
    assert(sstable_get(sstable, "alpha", value, &lookup) == KV_OK);
    assert(lookup == KV_FOUND && strcmp(value, "first") == 0);

    assert(sstable_get(NULL, "alpha", value, &lookup) == KV_ERR_INVALID);
    assert(sstable_get(sstable, NULL, value, &lookup) == KV_ERR_INVALID);
    assert(sstable_get(sstable, "", value, &lookup) == KV_ERR_INVALID);
    assert(sstable_get(sstable, "alpha", value, NULL) == KV_ERR_INVALID);
    char too_long[KV_MAX_KEY_LEN + 1];
    memset(too_long, 'k', sizeof(too_long) - 1);
    too_long[sizeof(too_long) - 1] = '\0';
    assert(sstable_get(sstable, too_long, value, &lookup) == KV_ERR_INVALID);
    assert(sstable_get(sstable, "alpha", NULL, &lookup) == KV_ERR_INVALID);

    sstable_close(sstable);
    sstable_close(NULL);

    FILE *partial = fopen(SSTABLE_PARTIAL_PATH, "wb");
    assert(partial != NULL);
    assert(fputc('x', partial) != EOF);
    assert(fclose(partial) == 0);
    sstable = (SSTable *)1;
    assert(sstable_open(SSTABLE_PARTIAL_PATH, &sstable) == KV_ERR_INVALID);
    assert(sstable == NULL);

    assert(sstable_write(SSTABLE_EMPTY_PATH, NULL, 0) == KV_OK);
    sstable = NULL;
    assert(sstable_open(SSTABLE_EMPTY_PATH, &sstable) == KV_OK);
    assert(sstable != NULL);
    assert(sstable_get(sstable, "any-key", value, &lookup) == KV_OK);
    assert(lookup == KV_NOT_FOUND);

    SSTableIterator *empty_iterator = NULL;
    assert(sstable_iter_open(sstable, &empty_iterator) == KV_OK);
    assert(empty_iterator != NULL);
    kv_record_t empty_record;
    assert(!sstable_iter_next(empty_iterator, &empty_record));
    sstable_iter_close(empty_iterator);
    sstable_close(sstable);

    assert(sstable_open(NULL, &sstable) == KV_ERR_INVALID);
    assert(sstable == NULL);
    assert(sstable_open(SSTABLE_TEST_PATH, NULL) == KV_ERR_INVALID);
    sstable = (SSTable *)1;
    assert(sstable_open("/tmp/mini_lsm_missing_phase2.sst", &sstable) == KV_ERR_IO);
    assert(sstable == NULL);

    assert(remove(SSTABLE_TEST_PATH) == 0);
    assert(remove(SSTABLE_EMPTY_PATH) == 0);
    assert(remove(SSTABLE_PARTIAL_PATH) == 0);
    return 0;
}
