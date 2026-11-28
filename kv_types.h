#ifndef KV_TYPES_H
#define KV_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define KV_MAX_KEY_LEN 64
#define KV_MAX_VALUE_LEN 256

typedef enum { KV_OK = 0, KV_ERR_INVALID, KV_ERR_NOMEM, KV_ERR_IO } kv_status_t;
typedef enum { KV_NOT_FOUND = 0, KV_FOUND, KV_DELETED } kv_lookup_t;

typedef struct {
    char key[KV_MAX_KEY_LEN];
    char value[KV_MAX_VALUE_LEN];
    bool is_tombstone;
} kv_record_t;

static inline int kv_key_cmp(const char *a, const char *b) { return strcmp(a, b); }

#endif
