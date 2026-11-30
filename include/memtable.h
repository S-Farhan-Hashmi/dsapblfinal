#ifndef MEMTABLE_H
#define MEMTABLE_H

#include "kv_types.h"

#include <stdio.h>

typedef struct MemTable MemTable;
MemTable *memtable_create(size_t max_entries);
void memtable_destroy(MemTable *m);
kv_status_t memtable_put(MemTable *m, const char *key, const char *value);
kv_status_t memtable_delete(MemTable *m, const char *key);
kv_status_t memtable_get(const MemTable *m, const char *key, char *out_value, kv_lookup_t *result);
size_t memtable_count(const MemTable *m);
size_t memtable_capacity(const MemTable *m);
bool memtable_is_full(const MemTable *m);
kv_status_t memtable_export(const MemTable *m, kv_record_t *out, size_t out_cap, size_t *out_count);
kv_status_t memtable_show_skiplist(const MemTable *m, FILE *out);
void memtable_clear(MemTable *m);

#endif
