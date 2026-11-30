#include "database.h"
#include "memtable.h"
#include "storage.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct Database { MemTable *memtable; Storage *storage; };

kv_status_t database_open(const char *dir_path, size_t capacity, Database **out) {
    if (!out) return KV_ERR_INVALID;
    *out = NULL;
    if (!dir_path || !dir_path[0] || !capacity) return KV_ERR_INVALID;
    Database *db = calloc(1, sizeof(*db));
    if (!db) return KV_ERR_NOMEM;
    db->memtable = memtable_create(capacity);
    if (!db->memtable) { free(db); return KV_ERR_NOMEM; }
    kv_status_t status = storage_open(dir_path, &db->storage);
    if (status != KV_OK) { memtable_destroy(db->memtable); free(db); return status; }
    *out = db;
    return KV_OK;
}

void database_close(Database *db) {
    if (!db) return;
    storage_close(db->storage);
    memtable_destroy(db->memtable);
    free(db);
}

kv_status_t database_flush(Database *db) {
    if (!db) return KV_ERR_INVALID;
    size_t count = memtable_count(db->memtable);
    if (!count) return KV_OK;
    if (count > SIZE_MAX / sizeof(kv_record_t)) return KV_ERR_NOMEM;
    kv_record_t *records = malloc(count * sizeof(*records));
    if (!records) return KV_ERR_NOMEM;
    size_t exported = 0;
    kv_status_t status = memtable_export(db->memtable, records, count, &exported);
    if (status == KV_OK && exported != count) status = KV_ERR_INVALID;
    if (status == KV_OK) status = storage_flush(db->storage, records, count);
    if (status == KV_OK) memtable_clear(db->memtable);
    free(records);
    return status;
}

kv_status_t database_put(Database *db, const char *key, const char *value) {
    if (!db) return KV_ERR_INVALID;
    kv_status_t status = memtable_put(db->memtable, key, value);
    if (status == KV_OK && memtable_is_full(db->memtable)) return database_flush(db);
    return status;
}

kv_status_t database_delete(Database *db, const char *key) {
    if (!db) return KV_ERR_INVALID;
    kv_status_t status = memtable_delete(db->memtable, key);
    if (status == KV_OK && memtable_is_full(db->memtable)) return database_flush(db);
    return status;
}

kv_status_t database_get(Database *db, const char *key, char *out_value, kv_lookup_t *result) {
    if (!db || !key || !key[0] || strlen(key) >= KV_MAX_KEY_LEN || !result) return KV_ERR_INVALID;
    char value[KV_MAX_VALUE_LEN];
    kv_lookup_t lookup;
    kv_status_t status = memtable_get(db->memtable, key, value, &lookup);
    if (status != KV_OK) return status;
    if (lookup == KV_NOT_FOUND) {
        status = storage_get(db->storage, key, value, &lookup);
        if (status != KV_OK) return status;
    }
    if (lookup != KV_FOUND && lookup != KV_DELETED && lookup != KV_NOT_FOUND) return KV_ERR_INVALID;
    if (lookup == KV_FOUND) {
        if (!out_value) return KV_ERR_INVALID;
        memcpy(out_value, value, strlen(value) + 1);
    }
    *result = lookup;
    return KV_OK;
}

size_t database_memtable_count(const Database *db) {
    return db ? memtable_count(db->memtable) : 0;
}

kv_status_t database_show_memtable(const Database *db, FILE *out) {
    if (!db || !out) return KV_ERR_INVALID;
    size_t count = memtable_count(db->memtable);
    fprintf(out, "MemTable:\n--------------------\n");
    if (count == 0) {
        fputs("Empty.\n", out);
    } else {
        if (count > SIZE_MAX / sizeof(kv_record_t)) return KV_ERR_NOMEM;
        kv_record_t *records = malloc(count * sizeof(*records));
        if (!records) return KV_ERR_NOMEM;
        size_t exported = 0;
        kv_status_t status = memtable_export(db->memtable, records, count, &exported);
        if (status != KV_OK || exported != count) {
            free(records);
            return status != KV_OK ? status : KV_ERR_INVALID;
        }
        for (size_t i = 0; i < count; ++i) {
            if (records[i].is_tombstone)
                fprintf(out, "%s -> <deleted>\n", records[i].key);
            else
                fprintf(out, "%s -> %s\n", records[i].key, records[i].value);
        }
        free(records);
    }
    fprintf(out, "Records: %zu / %zu\n--------------------\n",
            count, memtable_capacity(db->memtable));
    return ferror(out) ? KV_ERR_IO : KV_OK;
}

kv_status_t database_show_skiplist(const Database *db, FILE *out) {
    if (!db || !out) return KV_ERR_INVALID;
    return memtable_show_skiplist(db->memtable, out);
}

kv_status_t database_show_sstables(const Database *db, FILE *out) {
    if (!db || !out) return KV_ERR_INVALID;
    return storage_show_sstables(db->storage, out);
}
