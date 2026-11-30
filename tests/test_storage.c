#define _POSIX_C_SOURCE 200809L

#include "storage.h"

#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void make_test_directory(char path[64]) {
    strcpy(path, "/tmp/pbl_storage_XXXXXX");
    assert(mkdtemp(path) != NULL);
}

static void remove_test_directory(const char *path) {
    DIR *directory = opendir(path);
    assert(directory != NULL);

    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char file_path[512];
        int length = snprintf(file_path, sizeof(file_path), "%s/%s",
                              path, entry->d_name);
        assert(length >= 0 && (size_t)length < sizeof(file_path));
        assert(unlink(file_path) == 0);
    }

    assert(closedir(directory) == 0);
    assert(rmdir(path) == 0);
}

static kv_record_t make_record(const char *key,
                               const char *value,
                               bool is_tombstone) {
    kv_record_t record = {0};
    int key_length = snprintf(record.key, sizeof(record.key), "%s", key);
    int value_length =
        snprintf(record.value, sizeof(record.value), "%s", value);
    assert(key_length >= 0 && (size_t)key_length < sizeof(record.key));
    assert(value_length >= 0 &&
           (size_t)value_length < sizeof(record.value));
    record.is_tombstone = is_tombstone;
    return record;
}

static void assert_value(Storage *storage,
                         const char *key,
                         const char *expected_value) {
    char value[KV_MAX_VALUE_LEN] = {0};
    kv_lookup_t result = KV_NOT_FOUND;
    assert(storage_get(storage, key, value, &result) == KV_OK);
    assert(result == KV_FOUND);
    assert(strcmp(value, expected_value) == 0);
}

static void assert_not_found(Storage *storage, const char *key) {
    char value[KV_MAX_VALUE_LEN] = {0};
    kv_lookup_t result = KV_FOUND;
    assert(storage_get(storage, key, value, &result) == KV_OK);
    assert(result == KV_NOT_FOUND);
}

static size_t count_sstable_files(const char *path) {
    DIR *directory = opendir(path);
    assert(directory != NULL);

    size_t count = 0;
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        size_t name_length = strlen(entry->d_name);
        if (strncmp(entry->d_name, "sstable-", 8) == 0 &&
            name_length >= 4 &&
            strcmp(entry->d_name + name_length - 4, ".sst") == 0) {
            ++count;
        }
    }
    assert(closedir(directory) == 0);
    return count;
}

static size_t count_temporary_files(const char *path) {
    DIR *directory = opendir(path);
    assert(directory != NULL);

    size_t count = 0;
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strstr(entry->d_name, ".tmp.") != NULL) {
            ++count;
        }
    }
    assert(closedir(directory) == 0);
    return count;
}

static bool file_exists(const char *path) {
    struct stat file_info;
    return stat(path, &file_info) == 0;
}

static void test_basic_flush_get_and_missing_key(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    assert(storage != NULL);

    kv_record_t records[] = {
        make_record("alpha", "one", false),
        make_record("beta", "two", false),
    };
    assert(storage_flush(storage, records, 2) == KV_OK);
    assert_value(storage, "beta", "two");
    assert_not_found(storage, "does-not-exist");

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_newest_value_wins(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t old_record = make_record("foo", "old", false);
    kv_record_t new_record = make_record("foo", "new", false);
    assert(storage_flush(storage, &old_record, 1) == KV_OK);
    assert(storage_flush(storage, &new_record, 1) == KV_OK);
    assert_value(storage, "foo", "new");

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_tombstone_masks_older_value(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t value_record = make_record("foo", "hello", false);
    kv_record_t tombstone = make_record("foo", "", true);
    assert(storage_flush(storage, &value_record, 1) == KV_OK);
    assert(storage_flush(storage, &tombstone, 1) == KV_OK);

    kv_lookup_t result = KV_NOT_FOUND;
    assert(storage_get(storage, "foo", NULL, &result) == KV_OK);
    assert(result == KV_DELETED);

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_keys_across_sstables(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t first[] = {
        make_record("a", "1", false),
        make_record("b", "2", false),
    };
    kv_record_t second[] = {
        make_record("c", "3", false),
        make_record("d", "4", false),
    };
    assert(storage_flush(storage, first, 2) == KV_OK);
    assert(storage_flush(storage, second, 2) == KV_OK);

    assert_value(storage, "a", "1");
    assert_value(storage, "b", "2");
    assert_value(storage, "c", "3");
    assert_value(storage, "d", "4");
    assert_not_found(storage, "missing");

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_persistence_and_generation_recovery(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t first = make_record("persist", "first", false);
    kv_record_t second = make_record("other", "second", false);
    assert(storage_flush(storage, &first, 1) == KV_OK);
    assert(storage_flush(storage, &second, 1) == KV_OK);
    storage_close(storage);

    assert(storage_open(directory, &storage) == KV_OK);
    assert_value(storage, "persist", "first");
    kv_record_t third = make_record("persist", "after-reopen", false);
    assert(storage_flush(storage, &third, 1) == KV_OK);
    assert_value(storage, "persist", "after-reopen");

    char generation_two[512];
    int length = snprintf(generation_two, sizeof(generation_two),
                          "%s/sstable-%020zu.sst", directory, (size_t)2);
    assert(length >= 0 && (size_t)length < sizeof(generation_two));
    assert(file_exists(generation_two));
    assert(count_sstable_files(directory) == 3);

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_empty_flush_creates_no_sstable(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    assert(storage_flush(storage, NULL, 0) == KV_OK);
    assert(count_sstable_files(directory) == 0);
    assert(count_temporary_files(directory) == 0);

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_invalid_arguments(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t record = make_record("key", "value", false);
    char value[KV_MAX_VALUE_LEN];
    kv_lookup_t result = KV_FOUND;

    assert(storage_flush(NULL, &record, 1) == KV_ERR_INVALID);
    assert(storage_flush(storage, NULL, 1) == KV_ERR_INVALID);
    assert(storage_get(NULL, "key", value, &result) == KV_ERR_INVALID);
    assert(result == KV_NOT_FOUND);
    assert(storage_get(storage, NULL, value, &result) == KV_ERR_INVALID);
    assert(storage_get(storage, "key", value, NULL) == KV_ERR_INVALID);

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_malformed_sstable_recovery(void) {
    char directory[64];
    make_test_directory(directory);

    char malformed_path[512];
    int length = snprintf(malformed_path, sizeof(malformed_path),
                          "%s/sstable-%020zu.sst", directory, (size_t)0);
    assert(length >= 0 && (size_t)length < sizeof(malformed_path));

    FILE *malformed_file = fopen(malformed_path, "wb");
    assert(malformed_file != NULL);
    assert(fputc('x', malformed_file) != EOF);
    assert(fclose(malformed_file) == 0);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_ERR_INVALID);
    assert(storage == NULL);
    remove_test_directory(directory);
}

static void test_failed_flush_cleanup(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    kv_record_t existing = make_record("stable", "value", false);
    assert(storage_flush(storage, &existing, 1) == KV_OK);

    kv_record_t invalid = make_record("", "invalid-key", false);
    assert(storage_flush(storage, &invalid, 1) == KV_ERR_INVALID);
    assert_value(storage, "stable", "value");
    assert(count_sstable_files(directory) == 1);
    assert(count_temporary_files(directory) == 0);

    kv_record_t next = make_record("next", "value", false);
    assert(storage_flush(storage, &next, 1) == KV_OK);
    assert(count_sstable_files(directory) == 2);

    char generation_one[512];
    int length = snprintf(generation_one, sizeof(generation_one),
                          "%s/sstable-%020zu.sst", directory, (size_t)1);
    assert(length >= 0 && (size_t)length < sizeof(generation_one));
    assert(file_exists(generation_one));
    assert(count_temporary_files(directory) == 0);

    storage_close(storage);
    remove_test_directory(directory);
}

static void test_automatic_compaction(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    for (size_t i = 0; i < 5; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i == 1 ? 0 : i);
        snprintf(value, sizeof(value), "value%zu", i);
        kv_record_t record =
            make_record(key, value, i == 1);
        assert(storage_flush(storage, &record, 1) == KV_OK);
    }

    assert(count_sstable_files(directory) == 1);
    assert(count_temporary_files(directory) == 0);
    kv_lookup_t result = KV_NOT_FOUND;
    assert(storage_get(storage, "key0", NULL, &result) == KV_OK);
    assert(result == KV_DELETED);
    for (size_t i = 2; i < 5; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(value, sizeof(value), "value%zu", i);
        assert_value(storage, key, value);
    }

    storage_close(storage);
    assert(storage_open(directory, &storage) == KV_OK);
    assert_value(storage, "key4", "value4");
    result = KV_NOT_FOUND;
    assert(storage_get(storage, "key0", NULL, &result) == KV_OK);
    assert(result == KV_DELETED);
    storage_close(storage);
    remove_test_directory(directory);
}

static void test_flush_succeeds_when_automatic_compaction_fails(void) {
    char directory[64];
    make_test_directory(directory);

    Storage *storage = NULL;
    assert(storage_open(directory, &storage) == KV_OK);
    for (size_t i = 0; i < 4; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(value, sizeof(value), "value%zu", i);
        kv_record_t record = make_record(key, value, false);
        assert(storage_flush(storage, &record, 1) == KV_OK);
    }

    char blocker_path[512];
    int length = snprintf(blocker_path, sizeof(blocker_path),
                          "%s/sstable-%020zu.sst", directory, (size_t)5);
    assert(length >= 0 && (size_t)length < sizeof(blocker_path));
    FILE *blocker = fopen(blocker_path, "wb");
    assert(blocker != NULL);
    assert(fclose(blocker) == 0);

    kv_record_t fifth = make_record("key4", "value4", false);
    assert(storage_flush(storage, &fifth, 1) == KV_OK);
    assert(count_temporary_files(directory) == 0);
    assert(count_sstable_files(directory) == 6);
    for (size_t i = 0; i < 5; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(value, sizeof(value), "value%zu", i);
        assert_value(storage, key, value);
    }

    assert(unlink(blocker_path) == 0);
    storage_close(storage);
    assert(storage_open(directory, &storage) == KV_OK);
    assert_value(storage, "key4", "value4");
    storage_close(storage);
    remove_test_directory(directory);
}

int main(void) {
    test_basic_flush_get_and_missing_key();
    test_newest_value_wins();
    test_tombstone_masks_older_value();
    test_keys_across_sstables();
    test_persistence_and_generation_recovery();
    test_empty_flush_creates_no_sstable();
    test_invalid_arguments();
    test_malformed_sstable_recovery();
    test_failed_flush_cleanup();
    test_automatic_compaction();
    test_flush_succeeds_when_automatic_compaction_fails();
    storage_close(NULL);

    puts("Storage tests passed");
    return 0;
}
