#ifndef DATABASE_H
#define DATABASE_H

#include "kv_types.h"

#include <stdio.h>

typedef struct Database Database;
kv_status_t database_open(const char *dir_path, size_t memtable_max_entries, Database **out);
void database_close(Database *db);
kv_status_t database_put(Database *db, const char *key, const char *value);
kv_status_t database_delete(Database *db, const char *key);
kv_status_t database_get(Database *db, const char *key, char *out_value, kv_lookup_t *result);
kv_status_t database_flush(Database *db);
size_t database_memtable_count(const Database *db);
kv_status_t database_show_memtable(const Database *db, FILE *out);
kv_status_t database_show_skiplist(const Database *db, FILE *out);
kv_status_t database_show_sstables(const Database *db, FILE *out);

#endif
