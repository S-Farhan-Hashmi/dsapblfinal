#include "heap.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static HeapElement make_element(const char *key, size_t generation,
                                size_t source) {
    HeapElement element = {0};
    snprintf(element.record.key, sizeof(element.record.key), "%s", key);
    element.generation = generation;
    element.source_index = source;
    return element;
}

int main(void) {
    assert(heap_create(0, NULL) == KV_ERR_INVALID);
    Heap *heap = NULL;
    assert(heap_create(2, &heap) == KV_OK);
    assert(heap != NULL);
    assert(heap_empty(heap));
    assert(heap_size(heap) == 0);
    assert(heap_peek(heap, &(HeapElement){0}) == KV_ERR_INVALID);
    assert(heap_pop(heap, &(HeapElement){0}) == KV_ERR_INVALID);

    HeapElement elements[] = {
        make_element("delta", 1, 0),
        make_element("alpha", 2, 1),
        make_element("charlie", 4, 2),
        make_element("alpha", 5, 3),
        make_element("bravo", 3, 4),
    };
    for (size_t i = 0; i < sizeof(elements) / sizeof(elements[0]); ++i) {
        assert(heap_push(heap, &elements[i]) == KV_OK);
    }
    assert(heap_size(heap) == 5);

    HeapElement result;
    assert(heap_pop(heap, &result) == KV_OK);
    assert(strcmp(result.record.key, "alpha") == 0);
    assert(result.generation == 5);
    assert(heap_pop(heap, &result) == KV_OK);
    assert(strcmp(result.record.key, "alpha") == 0);
    assert(result.generation == 2);
    assert(heap_pop(heap, &result) == KV_OK);
    assert(strcmp(result.record.key, "bravo") == 0);
    assert(heap_pop(heap, &result) == KV_OK);
    assert(strcmp(result.record.key, "charlie") == 0);
    assert(heap_pop(heap, &result) == KV_OK);
    assert(strcmp(result.record.key, "delta") == 0);
    assert(heap_empty(heap));
    heap_destroy(heap);
    heap_destroy(NULL);
    return 0;
}
