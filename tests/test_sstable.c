#include "sstable.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SSTABLE_TEST_PATH "/tmp/mini_lsm_phase2.sst"
#define SSTABLE_EMPTY_PATH "/tmp/mini_lsm_phase2_empty.sst"
#define SSTABLE_PARTIAL_PATH "/tmp/mini_lsm_phase2_partial.sst"

int main(void) {
    kv_record_t records[3] = {0};
    strcpy(records[0].key, "alpha");
    strcpy(records[0].value, "first");
    strcpy(records[1].key, "middle");
    strcpy(records[1].value, "second");
    strcpy(records[2].key, "zeta");
    strcpy(records[2].value, "");
    records[2].is_tombstone = true;

    kv_record_t originals[3];
    memcpy(originals, records, sizeof(records));

    assert(sstable_write(NULL, records, 3) == KV_ERR_INVALID);
    assert(sstable_write("", records, 3) == KV_ERR_INVALID);
    assert(sstable_write(SSTABLE_TEST_PATH, NULL, 1) == KV_ERR_INVALID);
    assert(sstable_write(SSTABLE_TEST_PATH, records, 3) == KV_OK);
    assert(memcmp(records, originals, sizeof(records)) == 0);

    FILE *raw = fopen(SSTABLE_TEST_PATH, "rb");
    assert(raw != NULL);
    kv_record_t on_disk[3];
    assert(fread(on_disk, sizeof(on_disk[0]), 3, raw) == 3);
    assert(fgetc(raw) == EOF);
    assert(fclose(raw) == 0);
    assert(memcmp(on_disk, records, sizeof(records)) == 0);

    SSTable *sstable = NULL;
    assert(sstable_open(SSTABLE_TEST_PATH, &sstable) == KV_OK);
    assert(sstable != NULL);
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
    sstable_close(sstable);

    assert(sstable_open(NULL, &sstable) == KV_ERR_INVALID);
    assert(sstable_open(SSTABLE_TEST_PATH, NULL) == KV_ERR_INVALID);
    assert(sstable_open("/tmp/mini_lsm_missing_phase2.sst", &sstable) == KV_ERR_IO);

    assert(remove(SSTABLE_TEST_PATH) == 0);
    assert(remove(SSTABLE_EMPTY_PATH) == 0);
    assert(remove(SSTABLE_PARTIAL_PATH) == 0);
    return 0;
}
