#include "sstable.h"

#include <stdio.h>

/*
 * SSTable files contain zero or more consecutive raw kv_record_t objects.
 * Each object occupies exactly sizeof(kv_record_t) bytes. The format has no
 * header, magic, version, record count, key/value length fields, index,
 * Bloom filter, or other metadata.
 */
struct SSTable {
    FILE *file;
    size_t record_count;
};

struct SSTableIterator {
    SSTable *sstable;
    size_t current_record;
};
