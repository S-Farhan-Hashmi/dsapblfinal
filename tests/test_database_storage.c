#define _POSIX_C_SOURCE 200809L

#include "database.h"

#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void make_test_directory(char path[64]) {
    strcpy(path, "/tmp/pbl_database_storage_XXXXXX");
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

static void assert_value(Database *database,
                         const char *key,
                         const char *expected_value) {
    char value[KV_MAX_VALUE_LEN] = {0};
    kv_lookup_t result = KV_NOT_FOUND;
    assert(database_get(database, key, value, &result) == KV_OK);
    assert(result == KV_FOUND);
    assert(strcmp(value, expected_value) == 0);
}

static void test_put_flush_get(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "key", "value") == KV_OK);
    assert_value(database, "key", "value");
    assert(database_flush(database) == KV_OK);
    assert_value(database, "key", "value");

    database_close(database);
    remove_test_directory(directory);
    puts("PASS database PUT/flush/GET");
}

static void test_delete_flush_masks_old_value(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "key", "value") == KV_OK);
    assert(database_flush(database) == KV_OK);
    assert(database_delete(database, "key") == KV_OK);

    char value[KV_MAX_VALUE_LEN] = {0};
    kv_lookup_t result = KV_NOT_FOUND;
    assert(database_get(database, "key", value, &result) == KV_OK);
    assert(result == KV_DELETED);
    assert(database_flush(database) == KV_OK);
    assert(database_get(database, "key", value, &result) == KV_OK);
    assert(result == KV_DELETED);

    database_close(database);
    remove_test_directory(directory);
    puts("PASS database DELETE/flush/tombstone");
}

static void test_updates_across_flushes(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "key", "old") == KV_OK);
    assert(database_flush(database) == KV_OK);
    assert(database_put(database, "key", "new") == KV_OK);
    assert_value(database, "key", "new");
    assert(database_flush(database) == KV_OK);
    assert_value(database, "key", "new");

    database_close(database);
    remove_test_directory(directory);
    puts("PASS database newest update across flushes");
}

static void test_multiple_keys_across_flushes(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "a", "1") == KV_OK);
    assert(database_put(database, "b", "2") == KV_OK);
    assert(database_flush(database) == KV_OK);
    assert(database_put(database, "c", "3") == KV_OK);
    assert(database_put(database, "d", "4") == KV_OK);
    assert(database_flush(database) == KV_OK);

    assert_value(database, "a", "1");
    assert_value(database, "b", "2");
    assert_value(database, "c", "3");
    assert_value(database, "d", "4");

    database_close(database);
    remove_test_directory(directory);
    puts("PASS database multiple keys across flushes");
}

static void test_failed_flush_preserves_memtable(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "pending", "still-here") == KV_OK);

    assert(rmdir(directory) == 0);
    FILE *blocking_file = fopen(directory, "wb");
    assert(blocking_file != NULL);
    assert(fclose(blocking_file) == 0);

    assert(database_flush(database) == KV_ERR_IO);
    assert_value(database, "pending", "still-here");

    assert(unlink(directory) == 0);
    assert(mkdir(directory, 0700) == 0);
    assert(database_flush(database) == KV_OK);
    assert_value(database, "pending", "still-here");

    database_close(database);
    remove_test_directory(directory);
    puts("PASS failed Storage flush preserves MemTable");
}

static void test_restart_persistence(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 16, &database) == KV_OK);
    assert(database_put(database, "durable", "after-restart") == KV_OK);
    assert(database_flush(database) == KV_OK);
    database_close(database);

    assert(database_open(directory, 16, &database) == KV_OK);
    assert_value(database, "durable", "after-restart");
    database_close(database);
    remove_test_directory(directory);
    puts("PASS database restart persistence");
}

static void test_database_flush_survives_automatic_compaction_failure(void) {
    char directory[64];
    make_test_directory(directory);

    Database *database = NULL;
    assert(database_open(directory, 1, &database) == KV_OK);
    for (size_t i = 0; i < 4; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(value, sizeof(value), "value%zu", i);
        assert(database_put(database, key, value) == KV_OK);
    }

    char blocker_path[512];
    int length = snprintf(blocker_path, sizeof(blocker_path),
                          "%s/sstable-%020zu.sst", directory, (size_t)5);
    assert(length >= 0 && (size_t)length < sizeof(blocker_path));
    FILE *blocker = fopen(blocker_path, "wb");
    assert(blocker != NULL);
    assert(fclose(blocker) == 0);

    assert(database_put(database, "key4", "value4") == KV_OK);
    assert_value(database, "key4", "value4");
    assert(unlink(blocker_path) == 0);

    database_close(database);
    assert(database_open(directory, 1, &database) == KV_OK);
    for (size_t i = 0; i < 5; ++i) {
        char key[16];
        char value[16];
        snprintf(key, sizeof(key), "key%zu", i);
        snprintf(value, sizeof(value), "value%zu", i);
        assert_value(database, key, value);
    }
    database_close(database);
    remove_test_directory(directory);
    puts("PASS database flush survives automatic compaction failure");
}

int main(void) {
    test_put_flush_get();
    test_delete_flush_masks_old_value();
    test_updates_across_flushes();
    test_multiple_keys_across_flushes();
    test_failed_flush_preserves_memtable();
    test_restart_persistence();
    test_database_flush_survives_automatic_compaction_failure();
    return 0;
}
