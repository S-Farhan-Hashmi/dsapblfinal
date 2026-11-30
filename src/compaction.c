#include "compaction.h"

#include <stdint.h>
#include <stdlib.h>

typedef struct {
    SSTableIterator *iterator;
} CompactionIterator;

kv_status_t compaction_merge(const CompactionInput *inputs,
                             size_t input_count,
                             const char *output_path) {
    if (!output_path || output_path[0] == '\0' ||
        (input_count != 0 && !inputs)) {
        return KV_ERR_INVALID;
    }

    Heap *heap = NULL;
    kv_status_t status = heap_create(input_count ? input_count : 1, &heap);
    if (status != KV_OK) {
        return status;
    }

    CompactionIterator *iterators =
        calloc(input_count ? input_count : 1,
               sizeof(*iterators));
    if (!iterators) {
        heap_destroy(heap);
        return KV_ERR_NOMEM;
    }

    kv_record_t *output = NULL;
    size_t output_count = 0;
    size_t output_capacity = 0;

    for (size_t i = 0; i < input_count; ++i) {
        if (!inputs[i].sstable) {
            status = KV_ERR_INVALID;
            goto cleanup;
        }
        status = sstable_iter_open(inputs[i].sstable,
                                   &iterators[i].iterator);
        if (status != KV_OK) {
            goto cleanup;
        }
        kv_record_t record;
        if (sstable_iter_next(iterators[i].iterator, &record)) {
            HeapElement element = {0};
            element.generation = inputs[i].generation;
            element.source_index = i;
            element.record = record;
            status = heap_push(heap, &element);
            if (status != KV_OK) {
                goto cleanup;
            }
        }
    }

    while (!heap_empty(heap)) {
        HeapElement first;
        status = heap_pop(heap, &first);
        if (status != KV_OK) {
            goto cleanup;
        }

        HeapElement *matches = NULL;
        size_t match_count = 0;
        size_t match_capacity = 0;

        for (;;) {
            if (match_count == match_capacity) {
                size_t new_capacity =
                    match_capacity == 0 ? 4 : match_capacity * 2;
                if (new_capacity < match_capacity ||
                    new_capacity > SIZE_MAX / sizeof(*matches)) {
                    free(matches);
                    status = KV_ERR_NOMEM;
                    goto cleanup;
                }
                HeapElement *new_matches =
                    realloc(matches, new_capacity * sizeof(*matches));
                if (!new_matches) {
                    free(matches);
                    status = KV_ERR_NOMEM;
                    goto cleanup;
                }
                matches = new_matches;
                match_capacity = new_capacity;
            }
            matches[match_count++] = first;

            HeapElement next;
            if (heap_peek(heap, &next) != KV_OK ||
                kv_key_cmp(next.record.key, first.record.key) != 0) {
                break;
            }
            status = heap_pop(heap, &next);
            if (status != KV_OK) {
                free(matches);
                goto cleanup;
            }
            first = next;
        }

        HeapElement winner = matches[0];
        for (size_t i = 1; i < match_count; ++i) {
            if (matches[i].generation > winner.generation ||
                (matches[i].generation == winner.generation &&
                 matches[i].source_index < winner.source_index)) {
                winner = matches[i];
            }
        }

        if (output_count == output_capacity) {
            size_t new_capacity =
                output_capacity == 0 ? 16 : output_capacity * 2;
            if (new_capacity < output_capacity ||
                new_capacity > SIZE_MAX / sizeof(*output)) {
                free(matches);
                status = KV_ERR_NOMEM;
                goto cleanup;
            }
            kv_record_t *new_output =
                realloc(output, new_capacity * sizeof(*output));
            if (!new_output) {
                free(matches);
                status = KV_ERR_NOMEM;
                goto cleanup;
            }
            output = new_output;
            output_capacity = new_capacity;
        }
        output[output_count++] = winner.record;

        for (size_t i = 0; i < match_count; ++i) {
            size_t source = matches[i].source_index;
            kv_record_t record;
            if (sstable_iter_next(iterators[source].iterator, &record)) {
                HeapElement element = {0};
                element.generation = inputs[source].generation;
                element.source_index = source;
                element.record = record;
                status = heap_push(heap, &element);
                if (status != KV_OK) {
                    free(matches);
                    goto cleanup;
                }
            }
        }
        free(matches);
    }

    status = sstable_write(output_path, output, output_count);

cleanup:
    for (size_t i = 0; i < input_count; ++i) {
        sstable_iter_close(iterators[i].iterator);
    }
    free(iterators);
    free(output);
    heap_destroy(heap);
    return status;
}
