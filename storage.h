#ifndef STORAGE_H
#define STORAGE_H

#include "kv_types.h"

typedef struct Storage Storage;
kv_status_t storage_open(const char *dir_path, Storage **out);
void storage_close(Storage *s);
kv_status_t storage_flush(Storage *s, const kv_record_t *records, size_t count);
kv_status_t storage_get(Storage *s, const char *key, char *out_value, kv_lookup_t *result);

#endif
