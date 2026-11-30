#include "../bloom.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static void test_construction(void) {
    BloomFilter *filter = NULL;

    assert(bloom_create(1, 0.01, &filter) == KV_OK);
    assert(filter != NULL);
    bloom_destroy(filter);

    assert(bloom_create(128, 0.01, &filter) == KV_OK);
    assert(filter != NULL);
    bloom_destroy(filter);

    assert(bloom_create(1000000, 0.001, &filter) == KV_OK);
    assert(filter != NULL);
    bloom_destroy(filter);
    bloom_destroy(NULL);
}

static void test_invalid_construction(void) {
    BloomFilter *filter = (BloomFilter *)1;

    assert(bloom_create(0, 0.01, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(1, 0.0, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(1, -0.1, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(1, 1.0, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(1, 1.1, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(1, NAN, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(SIZE_MAX, 0.5, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);
    filter = (BloomFilter *)1;
    assert(bloom_create(SIZE_MAX, DBL_MIN, &filter) == KV_ERR_INVALID);
    assert(filter == NULL);

    assert(bloom_create(1, 0.01, NULL) == KV_ERR_INVALID);
}

static void test_key_validation(void) {
    BloomFilter *filter = NULL;
    assert(bloom_create(8, 0.01, &filter) == KV_OK);

    assert(bloom_add(filter, NULL) == KV_ERR_INVALID);
    assert(bloom_add(filter, "") == KV_ERR_INVALID);
    assert(bloom_may_contain(filter, NULL, &(bool){false}) == KV_ERR_INVALID);
    assert(bloom_may_contain(filter, "", &(bool){false}) == KV_ERR_INVALID);

    char one_character_key[] = "x";
    assert(bloom_add(filter, one_character_key) == KV_OK);
    bool result = false;
    assert(bloom_may_contain(filter, one_character_key, &result) == KV_OK);
    assert(result);

    char key[KV_MAX_KEY_LEN + 1];
    memset(key, 'k', KV_MAX_KEY_LEN);
    key[KV_MAX_KEY_LEN] = '\0';
    assert(bloom_add(filter, key) == KV_ERR_INVALID);
    assert(bloom_may_contain(filter, key, &(bool){false}) == KV_ERR_INVALID);

    key[KV_MAX_KEY_LEN - 1] = '\0';
    assert(strlen(key) == KV_MAX_KEY_LEN - 1);
    assert(bloom_add(filter, key) == KV_OK);

    assert(bloom_may_contain(filter, "valid", NULL) == KV_ERR_INVALID);
    assert(bloom_add(NULL, "valid") == KV_ERR_INVALID);
    assert(bloom_may_contain(NULL, "valid", &result) == KV_ERR_INVALID);
    assert(bloom_may_contain(filter, key, &result) == KV_OK && result);
    bloom_destroy(filter);
}

static void test_membership(void) {
    BloomFilter *filter = NULL;
    bool result = true;

    assert(bloom_create(32, 0.01, &filter) == KV_OK);
    assert(bloom_may_contain(filter, "apple", &result) == KV_OK);
    assert(!result);

    assert(bloom_add(filter, "apple") == KV_OK);
    result = false;
    assert(bloom_may_contain(filter, "apple", &result) == KV_OK);
    assert(result);

    const char *keys[] = {"banana", "cherry", "date", "elderberry"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        assert(bloom_add(filter, keys[i]) == KV_OK);
    }
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        assert(bloom_may_contain(filter, keys[i], &result) == KV_OK);
        assert(result);
    }

    for (int i = 0; i < 5; ++i) {
        assert(bloom_add(filter, "apple") == KV_OK);
    }
    assert(bloom_may_contain(filter, "apple", &result) == KV_OK);
    assert(result);

    assert(bloom_may_contain(filter, "not-inserted", &result) == KV_OK);
    bloom_destroy(filter);
}

static void test_determinism(void) {
    BloomFilter *first = NULL;
    BloomFilter *second = NULL;
    const char *inserted[] = {"alpha", "beta", "gamma", "delta"};
    const char *queried[] = {"alpha", "beta", "gamma", "delta",
                             "epsilon", "zeta", "eta"};

    assert(bloom_create(64, 0.005, &first) == KV_OK);
    assert(bloom_create(64, 0.005, &second) == KV_OK);
    for (size_t i = 0; i < sizeof(inserted) / sizeof(inserted[0]); ++i) {
        assert(bloom_add(first, inserted[i]) == KV_OK);
        assert(bloom_add(second, inserted[i]) == KV_OK);
    }
    for (size_t i = 0; i < sizeof(queried) / sizeof(queried[0]); ++i) {
        bool first_result = false;
        bool second_result = false;
        assert(bloom_may_contain(first, queried[i], &first_result) == KV_OK);
        assert(bloom_may_contain(second, queried[i], &second_result) == KV_OK);
        assert(first_result == second_result);
    }

    bloom_destroy(first);
    bloom_destroy(second);
}

static void test_tombstone_key(void) {
    BloomFilter *filter = NULL;
    kv_record_t record = {0};
    strcpy(record.key, "deleted-record");
    record.is_tombstone = true;

    assert(bloom_create(8, 0.01, &filter) == KV_OK);
    assert(bloom_add(filter, record.key) == KV_OK);

    bool result = false;
    assert(bloom_may_contain(filter, record.key, &result) == KV_OK);
    assert(result);
    assert(record.is_tombstone);
    assert(strcmp(record.key, "deleted-record") == 0);
    bloom_destroy(filter);
}

int main(void) {
    test_construction();
    test_invalid_construction();
    test_key_validation();
    test_membership();
    test_determinism();
    test_tombstone_key();
    return 0;
}
