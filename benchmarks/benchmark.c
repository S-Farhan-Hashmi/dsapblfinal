#define _POSIX_C_SOURCE 200809L

#include "storage.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static kv_record_t make_record(const char *key, const char *value) {
    kv_record_t record = {0};
    snprintf(record.key, sizeof(record.key), "%s", key);
    snprintf(record.value, sizeof(record.value), "%s", value);
    return record;
}

static double elapsed_seconds(clock_t start) {
    return (double)(clock() - start) / (double)CLOCKS_PER_SEC;
}

int main(void) {
    char directory[] = "/tmp/pbl_benchmark_XXXXXX";
    assert(mkdtemp(directory) != NULL);

    Storage *one_table = NULL;
    assert(storage_open(directory, &one_table) == KV_OK);
    kv_record_t record = make_record("target", "value");
    assert(storage_flush(one_table, &record, 1) == KV_OK);

    const size_t iterations = 100000;
    char value[KV_MAX_VALUE_LEN];
    kv_lookup_t lookup;
    clock_t start = clock();
    for (size_t i = 0; i < iterations; ++i) {
        assert(storage_get(one_table, "target", value, &lookup) == KV_OK);
    }
    printf("GET, 1 SSTable: %.6f seconds for %zu lookups\n",
           elapsed_seconds(start), iterations);
    storage_close(one_table);

    char many_directory[] = "/tmp/pbl_benchmark_many_XXXXXX";
    assert(mkdtemp(many_directory) != NULL);
    Storage *many_tables = NULL;
    assert(storage_open(many_directory, &many_tables) == KV_OK);
    for (size_t i = 0; i < 4; ++i) {
        char key[32];
        char val[32];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(val, sizeof(val), "value%zu", i);
        kv_record_t item = make_record(key, val);
        assert(storage_flush(many_tables, &item, 1) == KV_OK);
    }
    start = clock();
    for (size_t i = 0; i < iterations; ++i) {
        assert(storage_get(many_tables, "key3", value, &lookup) == KV_OK);
    }
    printf("GET, 4 SSTables: %.6f seconds for %zu lookups\n",
           elapsed_seconds(start), iterations);
    storage_close(many_tables);

    char path[128];
    snprintf(path, sizeof(path), "%s/sstable-%020zu.sst", directory, (size_t)0);
    unlink(path);
    rmdir(directory);
    for (size_t i = 0; i < 4; ++i) {
        snprintf(path, sizeof(path), "%s/sstable-%020zu.sst",
                 many_directory, i);
        unlink(path);
    }
    rmdir(many_directory);
    return 0;
}
