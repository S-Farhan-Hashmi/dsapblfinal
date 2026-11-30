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

static uint64_t bloom_mix_hash(uint64_t hash) {
    hash ^= hash >> 30;
    hash *= UINT64_C(0xbf58476d1ce4e5b9);
    hash ^= hash >> 27;
    hash *= UINT64_C(0x94d049bb133111eb);
    hash ^= hash >> 31;
    return hash;
}

static void bloom_hash_key(const char *key, uint64_t *first, uint64_t *second) {
    uint64_t hash1 = UINT64_C(14695981039346656037);
    uint64_t hash2 = UINT64_C(0x84222325cbf29ce4);

	// same key produce the same hashes everytime
    for (const unsigned char *byte = (const unsigned char *)key; *byte != '\0'; byte++) {
        hash1 = (hash1 ^ (uint64_t)*byte) * UINT64_C(1099511628211);
        hash2 = (hash2 ^ (uint64_t)*byte) * UINT64_C(0x9e3779b185ebca87);
    }

    *first = bloom_mix_hash(hash1);
    *second = bloom_mix_hash(hash2);
	// step size cant be 0 
	if (*second == 0) {
        *second = 1;
    }
}

static size_t bloom_hash_mod(uint64_t hash, size_t modulus) {
    if (modulus > UINT64_MAX) {
        return (size_t)hash;
    }
    return (size_t)(hash % (uint64_t)modulus);
}

static void bloom_probe_start(const BloomFilter *filter, const char *key, size_t *position,size_t *step) {
    uint64_t hash1;
    uint64_t hash2;
    bloom_hash_key(key, &hash1, &hash2);

    *position = bloom_hash_mod(hash1, filter->bit_count);
    *step = bloom_hash_mod(hash2, filter->bit_count);
    if (*step == 0) {
        *step = 1;
    }
}

static size_t bloom_next_position(size_t position,
                                  size_t step,
                                  size_t bit_count) {
    if (step >= bit_count) {
        step %= bit_count;
    }

    if (position >= bit_count - step) {
        return position - (bit_count - step);
    }
    return position + step;
}

static unsigned char bloom_bit_mask(size_t bit_index) {
    size_t bit_offset = bit_index % CHAR_BIT;
    return (unsigned char)((uintmax_t)1 << bit_offset);
}

static void bloom_set_bit(BloomFilter *filter, size_t bit_index) {
    if (bit_index < filter->bit_count) {
        size_t byte_index = bit_index / CHAR_BIT;
        filter->bits[byte_index] |= bloom_bit_mask(bit_index);
    }
}

static bool bloom_get_bit(const BloomFilter *filter, size_t bit_index) {
    if (bit_index >= filter->bit_count) {
        return false;
    }

    size_t byte_index = bit_index / CHAR_BIT;
    return (filter->bits[byte_index] & bloom_bit_mask(bit_index)) != 0;
}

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
        if (byte_count == SIZE_MAX) {
            return KV_ERR_INVALID;
        }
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

    size_t position;
    size_t step;
    bloom_probe_start(filter, key, &position, &step);

    for (size_t probe = 0; probe < filter->probe_count; ++probe) {
        bloom_set_bit(filter, position);
        position = bloom_next_position(position, step, filter->bit_count);
    }
    return KV_OK;
}

kv_status_t bloom_may_contain(const BloomFilter *filter,
                              const char *key,
                              bool *result) {
    if (!filter || !bloom_key_is_valid(key) || !result) {
        return KV_ERR_INVALID;
    }

    *result = false;
    size_t position;
    size_t step;
    bloom_probe_start(filter, key, &position, &step);

    for (size_t probe = 0; probe < filter->probe_count; ++probe) {
        if (!bloom_get_bit(filter, position)) {
            return KV_OK;
        }
        position = bloom_next_position(position, step, filter->bit_count);
    }

    *result = true;
    return KV_OK;
}
