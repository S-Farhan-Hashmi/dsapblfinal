#include "bloom.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct BloomFilter {
    unsigned char *bits;
    size_t bit_count;
    size_t probe_count;
};

static bool bloom_key_is_valid(const char *key) {
    return key && key[0] != '\0' && strlen(key) < KV_MAX_KEY_LEN;
}

static bool bloom_size_from_ceil(long double value, size_t *out) {
    // is it a valid number 
	if (!isfinite(value) || value <= 0.0L) {
        return false;
    }

	// convert the fractional number to whole number  
    long double rounded = ceill(value);

	// basically finds the max size of size t
    long double size_max = (long double)SIZE_MAX;

	// bool x = (integer precision which long double has) >= number of bits for size t | this is relevant due to the conversion done above 
    bool size_max_is_exact = (size_t)LDBL_MANT_DIG >= sizeof(size_t) * (size_t)CHAR_BIT;
	if (!isfinite(rounded) || rounded <= 0.0L || rounded > size_max || (!size_max_is_exact && rounded == size_max)) {
        return false;
    }

    *out = (size_t)rounded;
    return *out != 0;
}

kv_status_t bloom_create(size_t expected_items, double false_positive_rate, BloomFilter **out) {
    
	if (!out) return KV_ERR_INVALID;
    *out = NULL;

    if (expected_items == 0 || !isfinite(false_positive_rate) ||
        false_positive_rate <= 0.0 || false_positive_rate >= 1.0) {
        return KV_ERR_INVALID;
    }

    const long double ln2 = logl(2.0L);
    const long double n = (long double)expected_items;
    const long double p = (long double)false_positive_rate;
    long double calculated_bits = -(n * logl(p)) / (ln2 * ln2);
    size_t bit_count;
    if (!isfinite(calculated_bits) || calculated_bits <= 0.0L ||
        !bloom_size_from_ceil(calculated_bits, &bit_count)) {
        return KV_ERR_INVALID;
    }

    long double calculated_probes =
        ((long double)bit_count / n) * ln2;
    size_t probe_count;
    if (!isfinite(calculated_probes) || calculated_probes <= 0.0L ||
        !bloom_size_from_ceil(calculated_probes, &probe_count)) {
        return KV_ERR_INVALID;
    }
	
	// since the bit array is done in char which uses byte we convert the bits to byte and add an extra if the division gives out a remainder 
    size_t byte_count = bit_count / CHAR_BIT;
    if (bit_count % CHAR_BIT != 0) {
        ++byte_count;
    }
    if (byte_count == 0) {
        return KV_ERR_INVALID;
    }

	// this gives us the array of bytes and initializes them to 0 
    BloomFilter *filter = malloc(sizeof(*filter));
    if (!filter) {
        return KV_ERR_NOMEM;
    }

    filter->bits = calloc(byte_count, sizeof(*filter->bits));
    if (!filter->bits) {
        free(filter);
        return KV_ERR_NOMEM;
    }

    filter->bit_count = bit_count;
    filter->probe_count = probe_count;
    *out = filter;
    return KV_OK;
}

void bloom_destroy(BloomFilter *filter) {
    if (!filter) {
        return;
    }

    free(filter->bits);
    free(filter);
}

kv_status_t bloom_add(BloomFilter *filter, const char *key) {
    if (!filter || !bloom_key_is_valid(key)) {
        return KV_ERR_INVALID;
    }

    /* Phase 3 will add hashing and bit updates. */
    return KV_ERR_INVALID;
}

kv_status_t bloom_may_contain(const BloomFilter *filter,
                              const char *key,
                              bool *result) {
    if (!filter || !bloom_key_is_valid(key) || !result) {
        return KV_ERR_INVALID;
    }

    /* Phase 3 will add hashing and probe-position checks. */
    return KV_ERR_INVALID;
}
