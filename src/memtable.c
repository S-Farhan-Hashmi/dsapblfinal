#include "memtable.h"
#include "skiplist.h"

#include <string.h>
#include <stdlib.h>

struct MemTable { SkipList *list; size_t max_entries; };

MemTable *memtable_create(size_t max_entries) {
    if (!max_entries) return NULL;
    MemTable *m = malloc(sizeof(*m));
    if (!m) return NULL;
    m->list = skiplist_create();
    if (!m->list) { free(m); return NULL; }
    m->max_entries = max_entries;
    return m;
}

void memtable_destroy(MemTable *m) { if (m) { skiplist_destroy(m->list); free(m); } }

kv_status_t memtable_put(MemTable *m, const char *key, const char *value) {
    return m ? skiplist_upsert(m->list, key, value, false) : KV_ERR_INVALID;
}

kv_status_t memtable_delete(MemTable *m, const char *key) {
    return m ? skiplist_upsert(m->list, key, "", true) : KV_ERR_INVALID;
}

kv_status_t memtable_get(const MemTable *m, const char *key, char *out_value, kv_lookup_t *result) {
    if (!m || !key || !key[0] || strlen(key) >= KV_MAX_KEY_LEN || !result) return KV_ERR_INVALID;
    kv_record_t record;
    if (!skiplist_find(m->list, key, &record)) { *result = KV_NOT_FOUND; return KV_OK; }
    if (record.is_tombstone) { *result = KV_DELETED; return KV_OK; }
    if (!out_value) return KV_ERR_INVALID;
    memcpy(out_value, record.value, strlen(record.value) + 1);
    *result = KV_FOUND;
    return KV_OK;
}

size_t memtable_count(const MemTable *m) { return m ? skiplist_count(m->list) : 0; }
size_t memtable_capacity(const MemTable *m) { return m ? m->max_entries : 0; }
bool memtable_is_full(const MemTable *m) { return m && memtable_count(m) >= m->max_entries; }

kv_status_t memtable_export(const MemTable *m, kv_record_t *out, size_t out_cap, size_t *out_count) {
    if (!m || !out_count || (!out && out_cap)) return KV_ERR_INVALID;
    *out_count = 0;
    size_t count = memtable_count(m);
    if (out_cap < count) return KV_ERR_INVALID;
    if (count && !out) return KV_ERR_INVALID;
    size_t copied = skiplist_to_array(m->list, out, out_cap);
    if (copied != count) return KV_ERR_INVALID;
    *out_count = copied;
    return KV_OK;
}

kv_status_t memtable_show_skiplist(const MemTable *m, FILE *out) {
    if (!m || !out) return KV_ERR_INVALID;
    return skiplist_show(m->list, out);
}

void memtable_clear(MemTable *m) { if (m) skiplist_clear(m->list); }
