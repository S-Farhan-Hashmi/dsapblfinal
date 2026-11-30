#include "fake_storage.h"

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

struct Storage { kv_record_t *records; size_t count; };
static bool fail_next_flush;

void fake_storage_fail_next_flush(bool should_fail) { fail_next_flush = should_fail; }

kv_status_t storage_open(const char *dir_path, Storage **out) {
    if (!dir_path || !dir_path[0] || !out) return KV_ERR_INVALID;
    *out = calloc(1, sizeof(**out));
    return *out ? KV_OK : KV_ERR_NOMEM;
}

void storage_close(Storage *s) { if (s) { free(s->records); free(s); } }

kv_status_t storage_flush(Storage *s, const kv_record_t *records, size_t count) {
    if (!s || !records || !count) return KV_ERR_INVALID;
    if (fail_next_flush) { fail_next_flush = false; return KV_ERR_IO; }
    if (count > SIZE_MAX / sizeof(*records) || s->count > SIZE_MAX / sizeof(*records) - count) return KV_ERR_NOMEM;
    size_t cap = s->count + count;
    kv_record_t *merged = malloc(cap * sizeof(*merged));
    if (!merged) return KV_ERR_NOMEM;
    size_t i = 0, j = 0, n = 0;
    while (i < s->count || j < count) {
        if (i == s->count) merged[n++] = records[j++];
        else if (j == count) merged[n++] = s->records[i++];
        else {
            int cmp = kv_key_cmp(s->records[i].key, records[j].key);
            if (cmp < 0) merged[n++] = s->records[i++];
            else if (cmp > 0) merged[n++] = records[j++];
            else { merged[n++] = records[j++]; ++i; }
        }
    }
    free(s->records);
    s->records = merged;
    s->count = n;
    return KV_OK;
}

kv_status_t storage_get(Storage *s, const char *key, char *out_value, kv_lookup_t *result) {
    if (!s || !key || !result) return KV_ERR_INVALID;
    size_t lo = 0, hi = s->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int cmp = kv_key_cmp(s->records[mid].key, key);
        if (cmp < 0) lo = mid + 1;
        else hi = mid;
    }
    if (lo == s->count || kv_key_cmp(s->records[lo].key, key) != 0) { *result = KV_NOT_FOUND; return KV_OK; }
    if (s->records[lo].is_tombstone) { *result = KV_DELETED; return KV_OK; }
    if (!out_value) return KV_ERR_INVALID;
    memcpy(out_value, s->records[lo].value, strlen(s->records[lo].value) + 1);
    *result = KV_FOUND;
    return KV_OK;
}

kv_status_t storage_show_sstables(const Storage *s, FILE *out) {
    if (!s || !out) return KV_ERR_INVALID;
    fputs("No SSTables registered.\n", out);
    return ferror(out) ? KV_ERR_IO : KV_OK;
}
