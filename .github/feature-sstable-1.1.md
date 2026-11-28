---
goal: Implement SSTable storage module for the Mini LSM database
version: 1.1
date_created: 2026-11-28
last_updated: 2026-11-28
owner: Person B
status: 'Planned'
tags: [feature, storage, sstable, mini-lsm]
---

# Introduction

![Status: Planned](https://img.shields.io/badge/status-Planned-blue)

This plan defines the baseline SSTable implementation after reviewing the repository contracts, the previous SSTable plan, the implementation-plan skill requirements, and the design decisions reached during the implementation walkthrough. The implementation intentionally uses fixed-size on-disk `kv_record_t` records, keeps the SSTable type opaque, reuses one open `FILE *` per SSTable, performs ordered sequential point lookup, and provides a cursor-style iterator for later compaction. No Bloom-filter or compaction policy is implemented inside SSTable.

## 1. Requirements & Constraints

- **REQ-001**: Implement only the SSTable component; do not change Person A's `kv_types.h`, `storage.h`, `database.*`, `memtable.*`, or `skiplist.*` contracts.
- **REQ-002**: Support write, open, close, point lookup, iterator open/next/close.
- **REQ-003**: Accept `kv_record_t` input already sorted in ascending key order; SSTable write must not sort or mutate caller-owned records.
- **REQ-004**: Preserve `kv_record_t.is_tombstone` exactly during write, read, lookup, and iteration.
- **REQ-005**: Use the existing `kv_status_t` and `kv_lookup_t` semantics from `kv_types.h`.
- **REQ-006**: A successful point lookup must return `KV_FOUND` for a non-tombstone matching key, `KV_DELETED` for a tombstone matching key, and `KV_NOT_FOUND` when the key is absent.
- **REQ-007**: Copy the stored value into the caller's output buffer only for `KV_FOUND`; do not copy a value for `KV_DELETED` or `KV_NOT_FOUND`.
- **CON-001**: The SSTable byte-level format is fixed for this baseline as a sequence of raw `kv_record_t` objects written with the current C representation. There is no header, magic, version field, explicit record count, key length, or value length field.
- **CON-002**: Each on-disk record occupies exactly `sizeof(kv_record_t)` bytes. The record count is derived as `file_size / sizeof(kv_record_t)`.
- **CON-003**: `sstable_open` must reject a file when `file_size % sizeof(kv_record_t) != 0`; such a file is considered truncated or malformed because it does not contain only complete records.
- **CON-004**: `storage.h` remains the Person A/Person B boundary. Storage callers must not depend on SSTable internals such as `FILE *`, record indexes, or file layout.
- **CON-005**: The SSTable owns its open `FILE *`; `sstable_open` performs file validation once and later lookup/iteration operations reuse that open file.
- **CON-006**: `sstable_iter_open` does not open a second file. It creates an iterator referencing an already-open `SSTable` and initializes its record position before the first record.
- **CON-007**: The iterator tracks a record number rather than a byte offset. The byte position for record `i` is calculated as `i * sizeof(kv_record_t)` when file positioning is required.
- **CON-008**: Empty SSTable files are valid. They have size zero and record count zero; lookup returns `KV_NOT_FOUND` and iteration immediately reaches end-of-table.
- **GUD-001**: Keep `SSTable` and `SSTableIterator` opaque in `sstable.h`; define their structures only in `sstable.c`.
- **GUD-002**: Keep the private `SSTable` state minimal: an open `FILE *` and the derived record count. Do not load the complete table into memory.
- **GUD-003**: Keep the private iterator state minimal: a pointer/reference to the parent `SSTable` and the current record number.
- **GUD-004**: Validate arguments and file boundaries explicitly. Do not rely on undefined behavior from malformed input or partial records.
- **PAT-001**: Use a sequential ordered scan for baseline point lookup. If the current record key is less than the target, continue; if equal, return the appropriate lookup status; if greater, stop with `KV_NOT_FOUND`; EOF also produces `KV_NOT_FOUND`.
- **PAT-002**: Preserve the source record sequence exactly during iteration: ascending keys, no skipped or duplicated records, tombstones included.
- **PAT-003**: Validate each implementation slice with focused tests before moving to the next slice.

## 2. Implementation Steps

### Implementation Phase 1

- GOAL-001: Freeze the public API and fixed-record SSTable contract before persistence implementation.

| Task | Description | Completed | Date |
|------|-------------|-----------|------|
| TASK-001 | In `sstable.h`, declare opaque `SSTable` and `SSTableIterator` types and expose only the SSTable operations required by the architecture. The public API must include write, open, close, point lookup, iterator open, iterator next, and iterator close. Use `kv_status_t`, `kv_lookup_t`, `kv_record_t`, `size_t`, and repository naming conventions from `kv_types.h`. | | |
| TASK-002 | In the private SSTable contract, define the file as zero or more consecutive raw `kv_record_t` objects, each exactly `sizeof(kv_record_t)` bytes. Do not add a header, magic, version, record count, length fields, timestamp, index, Bloom filter, or other metadata. Document that this format intentionally follows the current shared `kv_record_t` representation. | | |
| TASK-003 | Define the private structures in `sstable.c`: `struct SSTable` contains `FILE *file` and `size_t record_count`; `struct SSTableIterator` contains `SSTable *sstable` and `size_t current_record`. `sstable_iter_open` must reference the already-open parent SSTable rather than opening the file independently. | | |
| TASK-004 | Verify the Phase 1 API by compiling a minimal translation unit that includes `sstable.h`. Confirm no Person A source or public contract is modified. | | |

**Acceptance criterion:** The API and byte-level format are deterministic enough that an implementer can write `sstable.c` without choosing a file layout or ownership model.

**Validation:** Inspect `sstable.h` and the private format definition, compile with `-Wall -Wextra -Wpedantic`, and confirm only SSTable files are changed.

### Implementation Phase 2

- GOAL-002: Implement durable SSTable write, open, and close behavior.

| Task | Description | Completed | Date |
|------|-------------|-----------|------|
| TASK-005 | Implement `sstable_write` in `sstable.c` to validate its path/record arguments, create or truncate the target file, and write exactly one raw `kv_record_t` for each input record. Write records in the supplied order. Preserve all fields, including `is_tombstone`, and never modify the input array. Return project status values for invalid arguments, allocation failures if any are introduced, and I/O failures. | | |
| TASK-006 | Implement `sstable_open` to validate the path/output pointer, open the existing file, obtain its size, reject negative/error size results, reject sizes not divisible by `sizeof(kv_record_t)`, derive `record_count`, allocate the opaque `SSTable`, and retain the open `FILE *` in the object. On any failure, release resources already acquired. | | |
| TASK-007 | Implement `sstable_close` so `NULL` is a no-op, while a valid SSTable closes its owned `FILE *` and frees the `SSTable` object. Do not leave file descriptors or heap allocations owned by the SSTable after close. | | |
| TASK-008 | Add the Phase 2 round-trip test: write a temporary SSTable containing sorted normal records and at least one tombstone, close it, reopen it successfully, and verify that an empty table also opens successfully. | | |

**Acceptance criterion:** A valid fixed-record SSTable can be written, closed, reopened, and safely rejected when its file size is not a multiple of `sizeof(kv_record_t)`.

**Validation:** Run focused write/open/close tests with `-Wall -Wextra -Wpedantic` and AddressSanitizer/UndefinedBehaviorSanitizer.

### Implementation Phase 3

- GOAL-003: Implement ordered point lookup with exact tombstone semantics.

| Task | Description | Completed | Date |
|------|-------------|-----------|------|
| TASK-009 | Implement `sstable_get` using the open `FILE *` from `SSTable`. Validate arguments, scan records in ascending order, and compare `record.key` with the target using the project's `kv_key_cmp`. Continue when the current key is less than the target. Return immediately when equal. Stop with `KV_NOT_FOUND` when the current key is greater than the target because all following keys are also greater. Return `KV_NOT_FOUND` at EOF. | | |
| TASK-010 | For an equal key, return `KV_DELETED` when `record.is_tombstone` is true. Return `KV_FOUND` when it is false and copy the stored NUL-terminated value into the caller's output buffer. Do not reinterpret tombstones as missing keys and do not copy a value for `KV_DELETED`. | | |
| TASK-011 | Add focused lookup tests for the first, middle, and last keys; absent keys below, between, and above the stored range; empty tables; maximum-length valid keys/values; and tombstone records. | | |

**Acceptance criterion:** Every tested key produces the same logical `kv_lookup_t` result represented by the source `kv_record_t`, and ordered early termination never produces a false positive.

**Validation:** Run lookup tests against at least three sorted records and a tombstone under AddressSanitizer/UndefinedBehaviorSanitizer.

### Implementation Phase 4

- GOAL-004: Implement the SSTable iterator as a cursor over an already-open file.

| Task | Description | Completed | Date |
|------|-------------|-----------|------|
| TASK-012 | Implement `sstable_iter_open` to validate the parent `SSTable`, allocate an iterator, store the parent pointer, and initialize `current_record` to zero. Do not call `fopen`; the parent SSTable already owns the open `FILE *`. | | |
| TASK-013 | Implement `sstable_iter_next` to read the record at `current_record * sizeof(kv_record_t)`, return that complete `kv_record_t` through the API, then advance `current_record` by one. Preserve key, value, and `is_tombstone` exactly. When `current_record >= record_count`, signal deterministic end-of-table without reading past the file. | | |
| TASK-014 | Implement `sstable_iter_close` to release iterator-only memory without closing the parent SSTable file. Define `NULL` handling consistently with the rest of the API; closing an iterator must not invalidate the parent SSTable. | | |
| TASK-015 | Add an iterator round-trip test that writes N sorted records including tombstones, reopens the table, iterates all N records, compares every key/value/tombstone field, then verifies the next call reports end-of-table. | | |

**Acceptance criterion:** The iterator reproduces the exact sorted source sequence and uses the parent's already-open file without opening or closing an independent file handle.

**Validation:** Run iterator tests with sanitizers and verify no record is skipped, duplicated, reordered, or silently converted from tombstone to normal record.

### Implementation Phase 5

- GOAL-005: Harden the SSTable boundary and prove integration readiness.

| Task | Description | Completed | Date |
|------|-------------|-----------|------|
| TASK-016 | Add negative tests for `NULL`/invalid arguments, nonexistent files, zero-length files, non-multiple file sizes, read failures where deterministically reproducible, and write failures where deterministically reproducible. Do not test nonexistent header corruption because the chosen format intentionally has no header. | | |
| TASK-017 | Verify ownership and failure paths: caller-owned `kv_record_t` input is unchanged after `sstable_write`; every successful `fopen` is matched by `fclose`; every allocated `SSTable`/iterator is released on success and failure; `sstable_iter_close` never closes the parent file. | | |
| TASK-018 | Run the focused SSTable test suite under `-Wall -Wextra -Wpedantic`, AddressSanitizer, and UndefinedBehaviorSanitizer. | | |
| TASK-019 | Run the repository integration target once `storage.c`, `bloom.c`, `heap.c`, and `compaction.c` are available. Confirm the real-storage build links without changing Person A headers or sources. | | |

**Acceptance criterion:** SSTable passes functional, negative, ownership, and sanitizer tests and integrates without changes to Person A contracts.

**Validation:** Run the focused SSTable suite, the existing Person A regression/sanitize target when available, and the repository integration target when all required Person B modules exist.

## 3. Alternatives

- **ALT-001**: Serialize variable-length records using explicit key/value lengths. Rejected for the baseline because the project already uses fixed-size `kv_record_t`, and variable-length encoding adds parsing and format complexity without being required by the current operations.
- **ALT-002**: Write the entire `kv_record_t` array as one contiguous block instead of writing records individually. Rejected as the primary implementation description because record-by-record `fwrite` makes per-record progress and I/O failure handling explicit while retaining the same fixed-size file format.
- **ALT-003**: Add a header, magic value, version, or explicit record count. Rejected for the baseline because record boundaries and count are already determined by `sizeof(kv_record_t)` and file size; malformed files are detected by the divisibility check.
- **ALT-004**: Store an in-memory index or Bloom filter inside SSTable. Rejected because the baseline uses ordered sequential lookup and Bloom optimization is assigned to the separate Bloom/storage layer.
- **ALT-005**: Have each iterator open its own `FILE *`. Rejected because the parent `SSTable` already owns the open file and an iterator only needs cursor state; opening another handle adds unnecessary resource management.
- **ALT-006**: Implement binary search over the file as the first lookup strategy. Rejected for the baseline because sequential ordered scan is simpler and satisfies the current requirements; binary-search-compatible traversal can be introduced later without changing the public contract.

## 4. Dependencies

- **DEP-001**: `kv_types.h` provides `kv_record_t`, `kv_status_t`, `kv_lookup_t`, `KV_MAX_KEY_LEN`, `KV_MAX_VALUE_LEN`, and `kv_key_cmp`.
- **DEP-002**: `storage.h` defines the Person A/Person B boundary and must remain unchanged.
- **DEP-003**: `memtable.c`/`skiplist.c` guarantee that `memtable_export` produces records in ascending key order and preserves the `kv_record_t` tombstone field.
- **DEP-004**: `database.c` flushes the exported records through Storage and clears the MemTable only after a successful storage flush, so SSTable persistence must report failure accurately.
- **DEP-005**: Final integration depends on the remaining Person B modules: `storage.c`, `bloom.c`, `heap.c`, and `compaction.c`.

## 5. Files

- **FILE-001**: `sstable.h` — public opaque `SSTable`/`SSTableIterator` declarations and operation prototypes.
- **FILE-002**: `sstable.c` — fixed-record SSTable format, persistence, file validation, point lookup, and iterator implementation.
- **FILE-003**: `tests/test_sstable.c` — focused functional, corruption, ownership, and iterator tests.
- **FILE-004**: `Makefile` — modify only if required to add a focused SSTable test target; preserve existing Person A test semantics.

## 6. Testing

- **TEST-001**: Compile `sstable.h` through a minimal translation unit with `-Wall -Wextra -Wpedantic`.
- **TEST-002**: Write → close → open round-trip with sorted normal records and tombstones.
- **TEST-003**: Empty SSTable write/open/get/iterate behavior.
- **TEST-004**: Point lookup for found, deleted, and absent keys, including early termination on a greater current key.
- **TEST-005**: Iterator round-trip preserving exact key/value/tombstone sequence.
- **TEST-006**: Reject files whose size is not divisible by `sizeof(kv_record_t)`.
- **TEST-007**: Invalid argument, nonexistent file, and reproducible I/O failure tests.
- **TEST-008**: Caller-input immutability and resource-cleanup checks.
- **TEST-009**: AddressSanitizer/UndefinedBehaviorSanitizer run covering the SSTable test suite.
- **TEST-010**: Final real-storage integration build with the remaining Person B modules.

## 7. Risks & Assumptions

- **RISK-001**: The chosen raw-`kv_record_t` disk representation is intentionally coupled to the current C struct representation. If `kv_record_t` changes in a future version, old SSTables may not be readable without a migration or a new format.
- **RISK-002**: The fixed-record format relies on the project's current `kv_record_t` representation and is therefore a deliberately scoped baseline rather than a portable cross-platform storage format.
- **RISK-003**: A file whose size is not divisible by `sizeof(kv_record_t)` must be rejected before any record-level operation to avoid partial-record reads and undefined behavior.
- **RISK-004**: Shared-file-position behavior must be controlled so that `sstable_get` and iterator operations do not accidentally corrupt one another's cursor state if the API permits concurrent/interleaved use. The implementation must define and test the chosen file-position strategy.
- **ASSUMPTION-001**: `memtable_export` remains sorted by key and contains at most one record per key.
- **ASSUMPTION-002**: The existing fixed-size `kv_record_t` representation remains unchanged for the lifetime of this baseline SSTable format.
- **ASSUMPTION-003**: Keys and values are NUL-terminated within their fixed-size arrays, consistent with the existing `kv_types.h`/MemTable contracts.
- **ASSUMPTION-004**: Compaction will consume the iterator API and will not depend on SSTable-private structures.
- **ASSUMPTION-005**: A single-process baseline is sufficient; cross-process portability and concurrent multi-handle SSTable access are outside this implementation slice.

## 8. Related Specifications / Further Reading

- `kv_types.h` — shared `kv_record_t`, status, lookup, and key-comparison definitions.
- `storage.h` — shared Person A/Person B storage boundary.
- `memtable.h` / `memtable.c` — sorted export contract feeding SSTable writes.
- `skiplist.c` — source of the sorted level-0 traversal used by `memtable_export`.
- `database.c` — flush and lookup flow showing why SSTable persistence and tombstones must be correct.
- `Makefile` — existing test and real-storage integration targets.
- `implementation.md` — implementation-plan structure and validation requirements used for this plan.
