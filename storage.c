#include "storage.h"
#include "sstable.h"
#include "bloom.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SSTABLE_FILENAME_FORMAT "sstable-%020zu.sst"
#define STORAGE_INITIAL_TABLE_CAPACITY 4

typedef struct StorageTableEntry {
    char *path;
    size_t generation;
    SSTable *sstable;
    BloomFilter *bloom;
} StorageTableEntry;

struct Storage {
    char *directory_path;
    StorageTableEntry *tables;
    size_t table_count;
    size_t table_capacity;
    size_t next_generation;
};

static __attribute__((unused)) char *storage_build_sstable_path(const char *directory_path, size_t generation) {

	if (!directory_path || directory_path[0] == '\0') {
        return NULL;
    }

    char filename[33];
	// snprintf() returns the number of characters that would have been written for the filename, excluding '\0'. | Format some data into a string, but don't write more than N bytes  
    int filename_length = snprintf(filename, sizeof(filename), SSTABLE_FILENAME_FORMAT, generation);
    // if formation failed or filename didnt fit
	if (filename_length < 0 || (size_t)filename_length >= sizeof(filename)) {
        return NULL;
    }

    size_t directory_length = strlen(directory_path);
    if (directory_length == SIZE_MAX) {
        return NULL;
    }

    const char *separator = directory_path[directory_length - 1] == '/' ? "" : "/";
    size_t separator_length = strlen(separator);
    // checking if the length of the directory or the file path formed is greater than size_max but it is practically not possible so chill
	if (directory_length > SIZE_MAX - separator_length || directory_length + separator_length > SIZE_MAX - (size_t)filename_length - 1) {
        return NULL;
    }
	
    size_t path_length = directory_length + separator_length + (size_t)filename_length;
    char *path = malloc(path_length + 1);
    if (!path) return NULL;

    int written = snprintf(path, path_length + 1, "%s%s%s",directory_path, separator, filename);
    if (written < 0 || (size_t)written != path_length) {
        free(path);
        return NULL;
    }
    return path;
}

static __attribute__((unused)) kv_status_t storage_grow_tables(Storage *storage,size_t required_capacity) {

	if (!storage) return KV_ERR_INVALID;
    if (required_capacity <= storage->table_capacity) return KV_OK;
    if (required_capacity > SIZE_MAX / sizeof(*storage->tables)) return KV_ERR_NOMEM;

    size_t new_capacity = storage->table_capacity ? storage->table_capacity : STORAGE_INITIAL_TABLE_CAPACITY;
    if (new_capacity > required_capacity) {
        new_capacity = required_capacity;
    }

    while (new_capacity < required_capacity) {
        if (new_capacity > SIZE_MAX / 2) {
            new_capacity = required_capacity;
            break;
        }
        new_capacity *= 2;
        if (new_capacity > SIZE_MAX / sizeof(*storage->tables)) {
            new_capacity = required_capacity;
            break;
        }
    }

    if (new_capacity > SIZE_MAX / sizeof(*storage->tables)) {
        return KV_ERR_NOMEM;
    }

    StorageTableEntry *new_tables = realloc(storage->tables, new_capacity * sizeof(*new_tables));
    if (!new_tables) {
        return KV_ERR_NOMEM;
    }

    size_t old_capacity = storage->table_capacity;
    storage->tables = new_tables;
    storage->table_capacity = new_capacity;
	// what does memset do ? The newly added array slots should start completely empty.  
    memset(storage->tables + old_capacity, 0, (new_capacity - old_capacity) * sizeof(*storage->tables));
    return KV_OK;
}

static __attribute__((unused)) void storage_release_table_entry(StorageTableEntry *entry) {
    if (!entry) {
        return;
    }

    free(entry->path);
    sstable_close(entry->sstable);
    bloom_destroy(entry->bloom);
    // Clear the entry after releasing its owned resources so it no longer contains stale pointers or metadata.
	memset(entry, 0, sizeof(*entry));
}
