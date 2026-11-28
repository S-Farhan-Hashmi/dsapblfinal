#ifndef BLOOM_H
#define BLOOM_H

#include "kv_types.h"

typedef struct BloomFilter BloomFilter;

kv_status_t bloom_create(size_t expected_items, double false_positive_rate, BloomFilter **out);

void bloom_destroy(BloomFilter *filter);

kv_status_t bloom_add(BloomFilter *filter, const char *key);

kv_status_t bloom_may_contain(const BloomFilter *filter, const char *key, bool *result);

#endif
