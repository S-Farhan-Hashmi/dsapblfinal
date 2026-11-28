#include "database.h"
#include "fake_storage.h"
#include <assert.h>
#include <string.h>

int main(void) {
    Database *db = NULL; char value[KV_MAX_VALUE_LEN]; kv_lookup_t result;
    Storage *fake = NULL;
    assert(storage_open("fake", &fake) == KV_OK && fake);
    kv_record_t first = {0}, second = {0};
    strcpy(first.key, "copy-check"); strcpy(first.value, "original");
    strcpy(second.key, "copy-check"); strcpy(second.value, "replacement");
    assert(storage_flush(fake, &first, 1) == KV_OK);
    first.value[0] = 'X'; /* The mock must have copied the input record. */
    fake_storage_fail_next_flush(true);
    assert(storage_flush(fake, &second, 1) == KV_ERR_IO);
    assert(storage_get(fake, "copy-check", value, &result) == KV_OK);
    assert(result == KV_FOUND && strcmp(value, "original") == 0);
    storage_close(fake);

    assert(database_open("fake", 10, &db) == KV_OK && db);
    assert(database_put(db, "k", "old") == KV_OK);
    assert(database_flush(db) == KV_OK);
    assert(database_get(db, "k", value, &result) == KV_OK && result == KV_FOUND && strcmp(value, "old") == 0);
    assert(database_put(db, "k", "new") == KV_OK);
    assert(database_get(db, "k", value, &result) == KV_OK && result == KV_FOUND && strcmp(value, "new") == 0);
    assert(database_delete(db, "k") == KV_OK);
    assert(database_get(db, "k", value, &result) == KV_OK && result == KV_DELETED);
    assert(database_flush(db) == KV_OK);
    assert(database_get(db, "k", value, &result) == KV_OK && result == KV_DELETED);
    assert(database_flush(db) == KV_OK); /* empty flush */
    assert(database_delete(db, "never-seen") == KV_OK);
    assert(database_get(db, "never-seen", value, &result) == KV_OK && result == KV_DELETED);
    assert(database_put(db, "x", "keep") == KV_OK);
    fake_storage_fail_next_flush(true);
    assert(database_flush(db) == KV_ERR_IO);
    assert(database_get(db, "x", value, &result) == KV_OK && result == KV_FOUND && strcmp(value, "keep") == 0);
    assert(database_put(db, "y", "pending") == KV_OK);
    assert(database_flush(db) == KV_OK);
    assert(database_get(db, "x", value, &result) == KV_OK && result == KV_FOUND && strcmp(value, "keep") == 0);
    database_close(db); database_close(NULL);
    assert(database_open("fake", 3, &db) == KV_OK);
    assert(database_put(db, "a", "1") == KV_OK);
    assert(database_put(db, "b", "2") == KV_OK);
    assert(database_put(db, "c", "3") == KV_OK); /* threshold auto-flush */
    assert(database_get(db, "a", value, &result) == KV_OK && result == KV_FOUND);
    database_close(db);
    assert(database_open("fake", 0, &db) == KV_ERR_INVALID);
    assert(db == NULL);
    assert(database_open("", 2, &db) == KV_ERR_INVALID && db == NULL);
    assert(database_put(NULL, "a", "b") == KV_ERR_INVALID);
    assert(database_open("fake", 2, NULL) == KV_ERR_INVALID);
    assert(database_get(NULL, "a", value, &result) == KV_ERR_INVALID);
    assert(database_get(db, "", value, &result) == KV_ERR_INVALID);
    assert(database_put(db, NULL, "v") == KV_ERR_INVALID);
    assert(database_put(db, "", "v") == KV_ERR_INVALID);
    assert(database_put(db, "a", NULL) == KV_ERR_INVALID);
    assert(database_delete(db, NULL) == KV_ERR_INVALID);
    assert(database_flush(NULL) == KV_ERR_INVALID);
    result = KV_FOUND;
    value[0] = 'Q';
    assert(database_get(db, "", value, &result) == KV_ERR_INVALID);
    assert(result == KV_FOUND && value[0] == 'Q');
    return 0;
}
