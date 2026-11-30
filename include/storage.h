#ifndef STORAGE_H
#define STORAGE_H

#include "kv_types.h"

#include <stdio.h>

typedef struct Storage Storage;

// open the storage and fill it with array of sstables from the directory and correspondingly build the bloom filters for each sstable
kv_status_t storage_open(const char *dir_path, Storage **out);

// close the storage and is called only when existing the system
void storage_close(Storage *s);

// flush is used to take records ready to be persisted into new sstable on disk and creates corresponding bloom filter and registers sstable inside storage
kv_status_t storage_flush(Storage *s, const kv_record_t *records, size_t count);

// checks sstable from newest to oldest and uses bloom filters to search for a particular key
kv_status_t storage_get(Storage *s, const char *key, char *out_value, kv_lookup_t *result);
kv_status_t storage_show_sstables(const Storage *s, FILE *out);

#endif
