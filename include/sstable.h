#ifndef SSTABLE_H
#define SSTABLE_H

#include "kv_types.h"

typedef struct SSTable SSTable;
typedef struct SSTableIterator SSTableIterator;

kv_status_t sstable_write(const char *path, const kv_record_t *records, size_t count);
kv_status_t sstable_open(const char *path, SSTable **out);
void sstable_close(SSTable *sstable);
size_t sstable_record_count(const SSTable *sstable);
kv_status_t sstable_get(SSTable *sstable, const char *key, char *out_value,
                        kv_lookup_t *result);

kv_status_t sstable_iter_open(SSTable *sstable, SSTableIterator **out);
bool sstable_iter_next(SSTableIterator *iterator, kv_record_t *out);
void sstable_iter_close(SSTableIterator *iterator);

#endif
