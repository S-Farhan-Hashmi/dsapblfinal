#ifndef SKIPLIST_H
#define SKIPLIST_H

#include "kv_types.h"

#include <stdio.h>

typedef struct SkipList SkipList;
SkipList *skiplist_create(void);
void skiplist_destroy(SkipList *sl);
kv_status_t skiplist_upsert(SkipList *sl, const char *key, const char *value, bool is_tombstone);
bool skiplist_find(const SkipList *sl, const char *key, kv_record_t *out);
size_t skiplist_count(const SkipList *sl);
size_t skiplist_to_array(const SkipList *sl, kv_record_t *out, size_t cap);
kv_status_t skiplist_show(const SkipList *sl, FILE *out);
void skiplist_clear(SkipList *sl);

#endif
