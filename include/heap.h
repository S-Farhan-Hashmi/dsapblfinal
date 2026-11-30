#ifndef HEAP_H
#define HEAP_H

#include "kv_types.h"

/*
 * HeapElement is copied into the Heap.  Caller-owned SSTable and iterator
 * objects are never retained or freed by the Heap.
 *
 * Heap ordering is: key ascending, generation descending, source_index
 * ascending.  This makes the smallest current key and newest equal-key
 * generation deterministic to Compaction.
 */
typedef struct {
    kv_record_t record;
    size_t generation;
    size_t source_index;
} HeapElement;

typedef struct Heap Heap;

kv_status_t heap_create(size_t initial_capacity, Heap **out);
void heap_destroy(Heap *heap);
kv_status_t heap_push(Heap *heap, const HeapElement *element);
kv_status_t heap_peek(const Heap *heap, HeapElement *out);
kv_status_t heap_pop(Heap *heap, HeapElement *out);
bool heap_empty(const Heap *heap);
size_t heap_size(const Heap *heap);

#endif
