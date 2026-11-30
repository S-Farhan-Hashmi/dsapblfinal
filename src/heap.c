#include "heap.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HEAP_INITIAL_CAPACITY 8

struct Heap {
    HeapElement *elements;
    size_t size;
    size_t capacity;
};

static int heap_compare(const HeapElement *left,
                        const HeapElement *right) {
    int key_comparison = kv_key_cmp(left->record.key, right->record.key);
    if (key_comparison != 0) {
        return key_comparison;
    }
    if (left->generation > right->generation) {
        return -1;
    }
    if (left->generation < right->generation) {
        return 1;
    }
    if (left->source_index < right->source_index) {
        return -1;
    }
    if (left->source_index > right->source_index) {
        return 1;
    }
    return 0;
}

static void heap_swap(HeapElement *left, HeapElement *right) {
    HeapElement temporary = *left;
    *left = *right;
    *right = temporary;
}

kv_status_t heap_create(size_t initial_capacity, Heap **out) {
    if (!out) {
        return KV_ERR_INVALID;
    }
    *out = NULL;

    Heap *heap = calloc(1, sizeof(*heap));
    if (!heap) {
        return KV_ERR_NOMEM;
    }
    heap->capacity =
        initial_capacity > 0 ? initial_capacity : HEAP_INITIAL_CAPACITY;
    if (heap->capacity > SIZE_MAX / sizeof(*heap->elements)) {
        free(heap);
        return KV_ERR_NOMEM;
    }
    heap->elements = malloc(heap->capacity * sizeof(*heap->elements));
    if (!heap->elements) {
        free(heap);
        return KV_ERR_NOMEM;
    }
    *out = heap;
    return KV_OK;
}

void heap_destroy(Heap *heap) {
    if (!heap) {
        return;
    }
    free(heap->elements);
    free(heap);
}

kv_status_t heap_push(Heap *heap, const HeapElement *element) {
    if (!heap || !element) {
        return KV_ERR_INVALID;
    }
    if (heap->size == heap->capacity) {
        if (heap->capacity > SIZE_MAX / 2) {
            return KV_ERR_NOMEM;
        }
        size_t new_capacity = heap->capacity * 2;
        if (new_capacity > SIZE_MAX / sizeof(*heap->elements)) {
            return KV_ERR_NOMEM;
        }
        HeapElement *new_elements =
            realloc(heap->elements, new_capacity * sizeof(*heap->elements));
        if (!new_elements) {
            return KV_ERR_NOMEM;
        }
        heap->elements = new_elements;
        heap->capacity = new_capacity;
    }

    size_t index = heap->size++;
    heap->elements[index] = *element;
    while (index > 0) {
        size_t parent = (index - 1) / 2;
        if (heap_compare(&heap->elements[index],
                         &heap->elements[parent]) >= 0) {
            break;
        }
        heap_swap(&heap->elements[index], &heap->elements[parent]);
        index = parent;
    }
    return KV_OK;
}

kv_status_t heap_peek(const Heap *heap, HeapElement *out) {
    if (!heap || !out) {
        return KV_ERR_INVALID;
    }
    if (heap->size == 0) {
        return KV_ERR_INVALID;
    }
    *out = heap->elements[0];
    return KV_OK;
}

kv_status_t heap_pop(Heap *heap, HeapElement *out) {
    if (!heap || !out) {
        return KV_ERR_INVALID;
    }
    if (heap->size == 0) {
        return KV_ERR_INVALID;
    }

    *out = heap->elements[0];
    heap->size--;
    if (heap->size == 0) {
        return KV_OK;
    }

    heap->elements[0] = heap->elements[heap->size];
    size_t index = 0;
    for (;;) {
        size_t left = index * 2 + 1;
        if (left >= heap->size) {
            break;
        }
        size_t right = left + 1;
        size_t smallest = left;
        if (right < heap->size &&
            heap_compare(&heap->elements[right],
                         &heap->elements[left]) < 0) {
            smallest = right;
        }
        if (heap_compare(&heap->elements[index],
                         &heap->elements[smallest]) <= 0) {
            break;
        }
        heap_swap(&heap->elements[index], &heap->elements[smallest]);
        index = smallest;
    }
    return KV_OK;
}

bool heap_empty(const Heap *heap) {
    return !heap || heap->size == 0;
}

size_t heap_size(const Heap *heap) {
    return heap ? heap->size : 0;
}
