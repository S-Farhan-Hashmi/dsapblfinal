#ifndef COMPACTION_H
#define COMPACTION_H

#include "heap.h"
#include "sstable.h"

/*
 * CompactionInput wraps a caller-owned, already-open SSTable and its
 * generation.  Compaction owns neither the inputs nor the iterators after
 * the function returns.  output_path is caller-owned and may be a temporary
 * path; Compaction creates/truncates it but does not rename or remove it.
 */
typedef struct {
    SSTable *sstable;
    size_t generation;
} CompactionInput;

kv_status_t compaction_merge(const CompactionInput *inputs,
                             size_t input_count,
                             const char *output_path);

#endif
