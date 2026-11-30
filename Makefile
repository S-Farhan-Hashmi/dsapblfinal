CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Iinclude
SANITIZER_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer -g

PERSON_A_SOURCES = src/skiplist.c src/memtable.c src/database.c
MOCK_STORAGE_SOURCES = tests/fake_storage.c
DATABASE_STORAGE_SOURCES = src/storage.c src/sstable.c src/bloom.c src/heap.c src/compaction.c
REAL_STORAGE_SOURCES = src/storage.c src/sstable.c src/bloom.c src/heap.c src/compaction.c

.PHONY: all test test-skiplist test-memtable test-database test-database-storage test-sstable test-bloom test-storage test-heap test-compaction test-bloom-sanitize test-database-storage-sanitize test-sanitize benchmark integration clean
all: mini_lsm

# The standalone demonstration uses the real Storage implementation.
mini_lsm: $(PERSON_A_SOURCES) src/main.c $(DATABASE_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o $@ $(PERSON_A_SOURCES) src/main.c $(DATABASE_STORAGE_SOURCES) -lm

test-skiplist: src/skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) -o test_skiplist src/skiplist.c tests/test_skiplist.c
	./test_skiplist

test-memtable: src/skiplist.c src/memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) -o test_memtable src/skiplist.c src/memtable.c tests/test_memtable.c
	./test_memtable

test-database: $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o test_database $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	./test_database

test-database-storage: $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c
	$(CC) $(CFLAGS) -o test_database_storage $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c -lm
	./test_database_storage

test-sstable: src/sstable.c tests/test_sstable.c
	$(CC) $(CFLAGS) -o test_sstable src/sstable.c tests/test_sstable.c
	./test_sstable

test-bloom: tests/test_bloom.c src/bloom.c include/bloom.h include/kv_types.h
	$(CC) $(CFLAGS) -o test_bloom src/bloom.c tests/test_bloom.c -lm
	./test_bloom

test-storage: $(DATABASE_STORAGE_SOURCES) tests/test_storage.c
	$(CC) $(CFLAGS) -o test_storage $(DATABASE_STORAGE_SOURCES) tests/test_storage.c -lm
	./test_storage

test-heap: src/heap.c tests/test_heap.c
	$(CC) $(CFLAGS) -o test_heap src/heap.c tests/test_heap.c
	./test_heap

test-compaction: src/compaction.c src/heap.c src/sstable.c src/bloom.c tests/test_compaction.c
	$(CC) $(CFLAGS) -o test_compaction src/compaction.c src/heap.c src/sstable.c src/bloom.c tests/test_compaction.c -lm
	./test_compaction

test: test-skiplist test-memtable test-database test-database-storage test-sstable test-bloom test-storage test-heap test-compaction

test-bloom-sanitize:
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_bloom_san src/bloom.c tests/test_bloom.c -lm
	./test_bloom_san

test-database-storage-sanitize:
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_database_storage_san $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c -lm
	./test_database_storage_san

test-sanitize: test-bloom-sanitize test-database-storage-sanitize
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_skiplist_san src/skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_memtable_san src/skiplist.c src/memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_database_san $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_sstable_san src/sstable.c tests/test_sstable.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_heap_san src/heap.c tests/test_heap.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_compaction_san src/compaction.c src/heap.c src/sstable.c tests/test_compaction.c
	./test_skiplist_san
	./test_memtable_san
	./test_database_san
	./test_sstable_san
	./test_heap_san
	./test_compaction_san

benchmark: benchmarks/benchmark.c $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o mini_lsm_benchmark benchmarks/benchmark.c $(DATABASE_STORAGE_SOURCES) -lm
	./mini_lsm_benchmark

# Check explicitly so a missing Person B file produces an actionable message.
integration:
	@for file in $(REAL_STORAGE_SOURCES); do \
		if [ ! -f "$$file" ]; then echo "Missing Person B source: $$file"; exit 1; fi; \
	done
	$(CC) $(CFLAGS) -o mini_lsm_real $(PERSON_A_SOURCES) src/main.c $(REAL_STORAGE_SOURCES) -lm

clean:
	rm -f mini_lsm mini_lsm_real test_skiplist test_memtable test_database \
		test_database_storage test_database_storage_san test_sstable test_bloom test_storage test_skiplist_san test_memtable_san test_database_san \
		test_sstable_san test_bloom_san test_heap test_compaction test_heap_san test_compaction_san mini_lsm_benchmark
