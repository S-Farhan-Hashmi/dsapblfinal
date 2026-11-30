# Mini LSM-Tree Key-Value Database

This C11 project demonstrates the Person A portion of a small LSM-style key-value database. It has a sorted in-memory MemTable built from a manually implemented Skip List. A storage interface separates this work from Person B's SSTable implementation.

## Architecture

```text
CLI (main.c)
    |
    v
Database (database.c)
    |                 \
    v                  v
MemTable            Storage API
    |             (storage.h)
    v                  |
Skip List              v
                 Person B storage
```

The MemTable wraps the Skip List and stores one record per distinct key. Database reads check the MemTable first, then storage only when the key is absent. Deletes insert tombstones so an older on-disk value cannot reappear. Flush exports sorted records and clears the MemTable only after storage accepts the flush.

## Files

- `skiplist.h` / `skiplist.c`: opaque Skip List API and multilevel linked-list implementation.
- `memtable.h` / `memtable.c`: MemTable operations, capacity tracking, and sorted export over the Skip List.
- `database.h` / `database.c`: PUT, GET, DELETE, manual and threshold-triggered flush, and storage coordination.
- `kv_types.h`: shared status, lookup, and record definitions.
- `storage.h`: shared opaque storage API; Person A uses only these functions.
- `heap.h` / `heap.c`: opaque priority queue used by k-way compaction merging.
- `compaction.h` / `compaction.c`: merges SSTables and resolves duplicate keys and tombstones.
- `main.c`: simple whitespace-token CLI.
- `tests/`: assertions for the Skip List, MemTable, database, and a test-only fake storage implementation.
- `Makefile`: mock-backed demo and test targets, sanitizer target, and real-storage integration target.

## Operations and tombstones

- `PUT key value` inserts or replaces a value.
- `GET key` reads the newest value, reports a tombstone, or reports a missing key.
- `DELETE key` records a tombstone, including for a key not previously present.
- `FLUSH` exports all current records to storage. A successful flush clears the MemTable; a failed flush retains it.

Tombstones remain records until storage/compaction can safely remove older values. This prevents deletion from being undone by looking up an older storage version.

## Build and run

With GCC and Make installed:

```sh
make
./mini_lsm
```

The standalone CLI uses the real Storage implementation and persists SSTables under `./data`. Storage starts a deterministic compaction after more than four SSTables are present.

The CLI uses `./data` as the storage label and a MemTable capacity of 4. Closing the database does not implicitly flush remaining MemTable records. `SHOW MEMTABLE`, `SHOW SKIPLIST`, and `SHOW SSTABLES` provide read-only views for demonstrations.

## Tests

```sh
make test-skiplist
make test-memtable
make test-database
make test-heap
make test-compaction
make test-storage
make test
```

Tests include deterministic randomized Skip List insert/search/traversal coverage, boundary validation, tombstone behavior, MemTable export and reuse, repeated database flushes, auto-flush, and preservation of pending records after an injected storage failure.

An optional AddressSanitizer and UndefinedBehaviorSanitizer run is available when the compiler supports them:

```sh
make test-sanitize
```

## Benchmarks

```sh
make benchmark
```

The benchmark reports baseline GET latency for one SSTable and four SSTables. Compaction is conservative: tombstones are preserved, and the implementation does not provide advanced indexing or production-grade crash recovery.

## Independent development and integration

Person A modules depend on the shared `kv_types.h` and `storage.h` contract; database code does not include Person B's private headers. The fake storage is kept under `tests/` and only supports independent development and testing.

When Person B provides `storage.c`, `sstable.c`, `bloom.c`, `heap.c`, and `compaction.c` at the paths listed in `REAL_STORAGE_SOURCES` in the Makefile, run:

```sh
make integration
```

This target links Person A's production sources and CLI against those real storage sources, without fake storage. It reports any missing Person B source by filename. Keep the existing shared headers unchanged during integration.
