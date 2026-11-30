#define _POSIX_C_SOURCE 200809L

#include "storage.h"
#include "sstable.h"
#include "bloom.h"
#include "compaction.h"

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define SSTABLE_FILENAME_FORMAT "sstable-%020zu.sst"
#define STORAGE_INITIAL_TABLE_CAPACITY 4
#define STORAGE_BLOOM_FALSE_POSITIVE_RATE 0.01
#define STORAGE_COMPACTION_THRESHOLD 4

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

static char *storage_build_sstable_path(const char *directory_path,
                                        size_t generation) {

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

static char *storage_build_temporary_path(const char *directory_path,
                                          size_t generation) {
    if (!directory_path || directory_path[0] == '\0') {
        return NULL;
    }

    char filename[64];
    int filename_length =
        snprintf(filename, sizeof(filename),
                 "sstable-%020zu.sst.tmp.XXXXXX", generation);
    if (filename_length < 0 ||
        (size_t)filename_length >= sizeof(filename)) {
        return NULL;
    }

    size_t directory_length = strlen(directory_path);
    if (directory_length == SIZE_MAX) {
        return NULL;
    }

    const char *separator =
        directory_path[directory_length - 1] == '/' ? "" : "/";
    size_t separator_length = strlen(separator);
    if (directory_length > SIZE_MAX - separator_length ||
        directory_length + separator_length >
            SIZE_MAX - (size_t)filename_length - 1) {
        return NULL;
    }

    size_t path_length = directory_length + separator_length +
                         (size_t)filename_length;
    char *path = malloc(path_length + 1);
    if (!path) {
        return NULL;
    }

    int written = snprintf(path, path_length + 1, "%s%s%s",
                           directory_path, separator, filename);
    if (written < 0 || (size_t)written != path_length) {
        free(path);
        return NULL;
    }
    return path;
}

static kv_status_t storage_grow_tables(Storage *storage, size_t required_capacity) {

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

static void storage_release_table_entry(StorageTableEntry *entry) {
    if (!entry) {
        return;
    }

    free(entry->path);
    sstable_close(entry->sstable);
    bloom_destroy(entry->bloom);
    // Clear the entry after releasing its owned resources so it no longer contains stale pointers or metadata.
	memset(entry, 0, sizeof(*entry));
}

static kv_status_t storage_parse_generation(const char *filename, size_t *generation, bool *matches) {

	static const char prefix[] = "sstable-";
    static const char suffix[] = ".sst";
    const size_t digit_count = 20;

    if (!filename || !generation || !matches) {
        return KV_ERR_INVALID;
    }
    *matches = false;
    if (strlen(filename) != sizeof(prefix) - 1 + digit_count + sizeof(suffix) - 1 ||
		memcmp(filename, prefix, sizeof(prefix) - 1) != 0 ||
        memcmp(filename + sizeof(prefix) - 1 + digit_count, suffix,sizeof(suffix)) != 0) {

		return KV_OK;
    }

    const char *digits = filename + sizeof(prefix) - 1;
    for (size_t i = 0; i < digit_count; ++i) {
        if (digits[i] < '0' || digits[i] > '9') {
            return KV_OK;
        }
    }
    *matches = true;

    size_t value = 0;
    for (size_t i = 0; i < digit_count; ++i) {
        size_t digit = (size_t)(digits[i] - '0');
        if (value > (SIZE_MAX - digit) / 10) {
            return KV_ERR_IO;
        }
        value = value * 10 + digit;
    }

    char canonical_name[33];
    int written = snprintf(canonical_name, sizeof(canonical_name), SSTABLE_FILENAME_FORMAT, value);
    if (written < 0 || (size_t)written >= sizeof(canonical_name) || strcmp(filename, canonical_name) != 0) {
        return KV_ERR_IO;
    }

    *generation = value;
    return KV_OK;
}

static int storage_compare_entries(const void *left, const void *right) {
    const StorageTableEntry *left_entry = left;
    const StorageTableEntry *right_entry = right;

    if (left_entry->generation < right_entry->generation) {
        return -1;
    }
    if (left_entry->generation > right_entry->generation) {
        return 1;
    }
    return 0;
}

// this function is used to rebuild the bloom filter for the sstable once it is taken from disk
static kv_status_t storage_rebuild_bloom(SSTable *sstable, BloomFilter **out_filter) {
    if (!sstable || !out_filter) {
        return KV_ERR_INVALID;
    }
    *out_filter = NULL;

    SSTableIterator *iterator = NULL;
    kv_status_t status = sstable_iter_open(sstable, &iterator);
    if (status != KV_OK) {
        return status;
    }

    size_t record_count = 0;
    kv_record_t record;
    while (sstable_iter_next(iterator, &record)) {
        if (record_count == SIZE_MAX) {
            sstable_iter_close(iterator);
            return KV_ERR_IO;
        }
        ++record_count;
    }
    sstable_iter_close(iterator);

    /* bloom_create rejects zero; an empty table needs no inserted keys. */
    size_t expected_items = record_count ? record_count : 1;
    BloomFilter *filter = NULL;
    status = bloom_create(expected_items,
                          STORAGE_BLOOM_FALSE_POSITIVE_RATE, &filter);
    if (status != KV_OK) {
        return status;
    }

    iterator = NULL;
    status = sstable_iter_open(sstable, &iterator);
    if (status != KV_OK) {
        bloom_destroy(filter);
        return status;
    }

    size_t inserted_count = 0;
    while (sstable_iter_next(iterator, &record)) {
        status = bloom_add(filter, record.key);
        if (status != KV_OK) {
            sstable_iter_close(iterator);
            bloom_destroy(filter);
            return status;
        }
        if (inserted_count == SIZE_MAX) {
            sstable_iter_close(iterator);
            bloom_destroy(filter);
            return KV_ERR_IO;
        }
        ++inserted_count;
    }
    sstable_iter_close(iterator);

    if (inserted_count != record_count) {
        bloom_destroy(filter);
        return KV_ERR_IO;
    }

    *out_filter = filter;
    return KV_OK;
}

static kv_status_t storage_compact_all(Storage *storage) {
    if (!storage) {
        return KV_ERR_INVALID;
    }
    if (storage->table_count <= STORAGE_COMPACTION_THRESHOLD ||
        storage->table_count == 0) {
        return KV_OK;
    }
	printf("Compacting %zu SSTables \n",storage->table_count);
    if (storage->next_generation == SIZE_MAX) {
        return KV_ERR_IO;
    }
    if (storage->table_count > SIZE_MAX / sizeof(CompactionInput)) {
        return KV_ERR_NOMEM;
    }

    CompactionInput *inputs =
        malloc(storage->table_count * sizeof(*inputs));
    if (!inputs) {
        return KV_ERR_NOMEM;
    }
    for (size_t i = 0; i < storage->table_count; ++i) {
        inputs[i].sstable = storage->tables[i].sstable;
        inputs[i].generation = storage->tables[i].generation;
    }

    size_t generation = storage->next_generation;
    char *temporary_path =
        storage_build_temporary_path(storage->directory_path, generation);
    char *final_path =
        storage_build_sstable_path(storage->directory_path, generation);
    if (!temporary_path || !final_path) {
        free(inputs);
        free(temporary_path);
        free(final_path);
        return KV_ERR_NOMEM;
    }

    kv_status_t status = KV_OK;
    int temporary_fd = mkstemp(temporary_path);
    if (temporary_fd < 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }
    if (close(temporary_fd) != 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }

    status = compaction_merge(inputs, storage->table_count,
                              temporary_path);
    if (status != KV_OK) {
        goto cleanup;
    }

    SSTable *temporary_table = NULL;
    status = sstable_open(temporary_path, &temporary_table);
    if (status != KV_OK) {
        goto cleanup;
    }
    BloomFilter *temporary_bloom = NULL;
    status = storage_rebuild_bloom(temporary_table, &temporary_bloom);
    sstable_close(temporary_table);
    if (status != KV_OK) {
        bloom_destroy(temporary_bloom);
        goto cleanup;
    }
    bloom_destroy(temporary_bloom);

    struct stat final_file_info;
    if (lstat(final_path, &final_file_info) == 0 || errno != ENOENT) {
        status = KV_ERR_IO;
        goto cleanup;
    }
    if (rename(temporary_path, final_path) != 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }

    StorageTableEntry replacement = {0};
    replacement.path = final_path;
    replacement.generation = generation;
    status = sstable_open(replacement.path, &replacement.sstable);
    if (status != KV_OK) {
        if (unlink(final_path) != 0 && errno != ENOENT) {
            status = KV_ERR_IO;
        }
        storage_release_table_entry(&replacement);
        final_path = NULL;
        goto cleanup;
    }
    status =
        storage_rebuild_bloom(replacement.sstable, &replacement.bloom);
    if (status != KV_OK) {
        if (unlink(final_path) != 0 && errno != ENOENT) {
            status = KV_ERR_IO;
        }
        storage_release_table_entry(&replacement);
        final_path = NULL;
        goto cleanup;
    }

    status = storage_grow_tables(storage, storage->table_count + 1);
    if (status != KV_OK) {
        if (unlink(final_path) != 0 && errno != ENOENT) {
            status = KV_ERR_IO;
        }
        storage_release_table_entry(&replacement);
        final_path = NULL;
        goto cleanup;
    }

    final_path = NULL;

    bool deletion_error = false;
    for (size_t i = 0; i < storage->table_count; ++i) {
        char *old_path = storage->tables[i].path;
        if (old_path && unlink(old_path) != 0 && errno != ENOENT) {
            deletion_error = true;
        }
        storage_release_table_entry(&storage->tables[i]);
    }

    storage->tables[0] = replacement;
    storage->table_count = 1;
    ++storage->next_generation;
    status = deletion_error ? KV_ERR_IO : KV_OK;

cleanup:
    free(inputs);
    if (final_path) {
        free(final_path);
    }
    if (temporary_path) {
        if (unlink(temporary_path) != 0 && errno != ENOENT && status == KV_OK) {
            status = KV_ERR_IO;
        }
        free(temporary_path);
    }
    return status;
}

// this is one of the main function declared in storage.h which opens the storage to the database.c 
kv_status_t storage_open(const char *dir_path, Storage **out) {
    if (!out) {
        return KV_ERR_INVALID;
    }
    *out = NULL;

    if (!dir_path || dir_path[0] == '\0') {
        return KV_ERR_INVALID;
    }

    if (mkdir(dir_path, 0777) != 0) {
        if (errno != EEXIST) {
            return KV_ERR_IO;
        }
        struct stat directory_info;
        if (stat(dir_path, &directory_info) != 0 ||
            !S_ISDIR(directory_info.st_mode)) {
            return KV_ERR_IO;
        }
    }

    Storage *storage = calloc(1, sizeof(*storage));
    if (!storage) {
        return KV_ERR_NOMEM;
    }

    size_t directory_length = strlen(dir_path);
    if (directory_length == SIZE_MAX) {
        free(storage);
        return KV_ERR_NOMEM;
    }
    storage->directory_path = malloc(directory_length + 1);
    if (!storage->directory_path) {
        free(storage);
        return KV_ERR_NOMEM;
    }
    memcpy(storage->directory_path, dir_path, directory_length + 1);

    DIR *directory = opendir(dir_path);
    if (!directory) {
        storage_close(storage);
        return KV_ERR_IO;
    }

    bool has_generation = false;
    size_t maximum_generation = 0;
    kv_status_t status = KV_OK;

    for (;;) {
        errno = 0;
		// readdir reads one directory entry at a time from a directory opened using opendir().
        struct dirent *directory_entry = readdir(directory);
        if (!directory_entry) {
            if (errno != 0) {
                status = KV_ERR_IO;
            }
            break;
        }

        size_t generation;
        bool matches;
		// matches is basically a yes/no answer from storage_parse_generation() to the question of if the filename looks like the sstable filename
        status = storage_parse_generation(directory_entry->d_name, &generation, &matches);
        if (status != KV_OK) {
            break;
        }
        if (!matches) {
            continue;
        }

        StorageTableEntry recovered = {0};
        recovered.generation = generation;
        recovered.path = storage_build_sstable_path(dir_path, generation);
        if (!recovered.path) {
            status = KV_ERR_NOMEM;
            storage_release_table_entry(&recovered);
            break;
        }

        status = sstable_open(recovered.path, &recovered.sstable);
        if (status != KV_OK) {
            storage_release_table_entry(&recovered);
            break;
        }

        status = storage_rebuild_bloom(recovered.sstable, &recovered.bloom);
        if (status != KV_OK) {
            storage_release_table_entry(&recovered);
            break;
        }

        if (storage->table_count == SIZE_MAX) {
            storage_release_table_entry(&recovered);
            status = KV_ERR_NOMEM;
            break;
        }
        status = storage_grow_tables(storage, storage->table_count + 1);
        if (status != KV_OK) {
            storage_release_table_entry(&recovered);
            break;
        }
		// grow tables only increases the size of table to make sure to hold one more table using realloc and now we put the new sstable in tht place 
        storage->tables[storage->table_count++] = recovered;
        // has generation : This tracks whether we found at least one valid SSTable during recovery.
		if (!has_generation || generation > maximum_generation) {
            maximum_generation = generation;
            has_generation = true;
        }
    }

    if (closedir(directory) != 0 && status == KV_OK) {
        status = KV_ERR_IO;
    }
    if (status != KV_OK) {
        storage_close(storage);
        return status;
    }
	// This is about what generation number the next newly-created SSTable should get.
    if (has_generation) {
        if (maximum_generation == SIZE_MAX) {
            storage_close(storage);
            return KV_ERR_IO;
        }
        storage->next_generation = maximum_generation + 1;
    }
	//qsort : quick sort (more precisely, the C standard library's generic sorting function).
    if (storage->table_count > 1) {
        qsort(storage->tables, storage->table_count, sizeof(*storage->tables), storage_compare_entries);
    }
    *out = storage;
    return KV_OK;
}

void storage_close(Storage *storage) {
    if (!storage) {
        return;
    }

    for (size_t i = 0; i < storage->table_count; ++i) {
        storage_release_table_entry(&storage->tables[i]);
    }
    free(storage->tables);
    free(storage->directory_path);
    free(storage);
}

kv_status_t storage_flush(Storage *storage,
                          const kv_record_t *records,
                          size_t count) {
    if (!storage) {
        return KV_ERR_INVALID;
    }
    if (count == 0) {
        return KV_OK;
    }
    if (!records) {
        return KV_ERR_INVALID;
    }
    if (storage->next_generation == SIZE_MAX) {
        return KV_ERR_IO;
    }
    if (storage->table_count == SIZE_MAX) {
        return KV_ERR_NOMEM;
    }

    size_t generation = storage->next_generation;
    StorageTableEntry entry = {0};
    char *temporary_path = NULL;
    bool renamed = false;
    kv_status_t status = KV_OK;

    entry.generation = generation;
    entry.path = storage_build_sstable_path(storage->directory_path,
                                            generation);
    if (!entry.path) {
        return KV_ERR_NOMEM;
    }

    struct stat final_file_info;
    if (lstat(entry.path, &final_file_info) == 0 || errno != ENOENT) {
        storage_release_table_entry(&entry);
        return KV_ERR_IO;
    }

    temporary_path = storage_build_temporary_path(storage->directory_path,
                                                  generation);
    if (!temporary_path) {
        storage_release_table_entry(&entry);
        return KV_ERR_NOMEM;
    }

    int temporary_fd = mkstemp(temporary_path);
    if (temporary_fd < 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }
    if (close(temporary_fd) != 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }

    status = sstable_write(temporary_path, records, count);
    if (status != KV_OK) {
        goto cleanup;
    }

    status = bloom_create(count, STORAGE_BLOOM_FALSE_POSITIVE_RATE,
                          &entry.bloom);
    if (status != KV_OK) {
        goto cleanup;
    }
    for (size_t i = 0; i < count; ++i) {
        status = bloom_add(entry.bloom, records[i].key);
        if (status != KV_OK) {
            goto cleanup;
        }
    }

    if (rename(temporary_path, entry.path) != 0) {
        status = KV_ERR_IO;
        goto cleanup;
    }
    renamed = true;

    status = sstable_open(entry.path, &entry.sstable);
    if (status != KV_OK) {
        goto cleanup;
    }

    status = storage_grow_tables(storage, storage->table_count + 1);
    if (status != KV_OK) {
        goto cleanup;
    }

    storage->tables[storage->table_count++] = entry;
    ++storage->next_generation;
    free(temporary_path);
    (void)storage_compact_all(storage);
    return KV_OK;

cleanup:
    {
        const char *cleanup_path = renamed ? entry.path : temporary_path;
        if (cleanup_path && unlink(cleanup_path) != 0 && errno != ENOENT) {
            status = KV_ERR_IO;
        }
    }
    free(temporary_path);
    storage_release_table_entry(&entry);
    return status;
}

kv_status_t storage_get(Storage *storage,
                        const char *key,
                        char *out_value,
                        kv_lookup_t *result) {
    if (!result) {
        return KV_ERR_INVALID;
    }
    *result = KV_NOT_FOUND;

    if (!storage || !key || key[0] == '\0' ||
        strlen(key) >= KV_MAX_KEY_LEN) {
        return KV_ERR_INVALID;
    }

    for (size_t i = storage->table_count; i > 0; --i) {
        const StorageTableEntry *entry = &storage->tables[i - 1];
        bool may_contain = false;
        kv_status_t status =
            bloom_may_contain(entry->bloom, key, &may_contain);
        if (status != KV_OK) {
            return status;
        }
        if (!may_contain) {
            continue;
        }

        kv_lookup_t lookup = KV_NOT_FOUND;
        status = sstable_get(entry->sstable, key, out_value, &lookup);
        if (status != KV_OK) {
            return status;
        }
        if (lookup == KV_FOUND || lookup == KV_DELETED) {
            *result = lookup;
            return KV_OK;
        }
        if (lookup != KV_NOT_FOUND) {
            return KV_ERR_INVALID;
        }
    }

    return KV_OK;
}

kv_status_t storage_show_sstables(const Storage *storage, FILE *out) {
    if (!storage || !out) return KV_ERR_INVALID;
    if (storage->table_count == 0) {
        fputs("No SSTables registered.\n", out);
        return ferror(out) ? KV_ERR_IO : KV_OK;
    }

    fputs("SSTables:\n", out);
    for (size_t i = 0; i < storage->table_count; ++i) {
        const StorageTableEntry *entry = &storage->tables[i];
        fprintf(out, "Generation %zu | Records: %zu | Path: %s\n",
                entry->generation, sstable_record_count(entry->sstable),
                entry->path);
    }
    return ferror(out) ? KV_ERR_IO : KV_OK;
}
