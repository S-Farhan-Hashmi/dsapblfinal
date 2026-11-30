CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -I.
SANITIZER_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer -g

PERSON_A_SOURCES = skiplist.c memtable.c database.c
MOCK_STORAGE_SOURCES = tests/fake_storage.c
DATABASE_STORAGE_SOURCES = storage.c sstable.c bloom.c heap.c compaction.c
REAL_STORAGE_SOURCES = storage.c sstable.c bloom.c heap.c compaction.c

.PHONY: all test test-skiplist test-memtable test-database test-database-storage test-sstable test-bloom test-storage test-heap test-compaction test-bloom-sanitize test-database-storage-sanitize test-sanitize benchmark integration clean
all: mini_lsm

# The standalone demonstration uses the real Storage implementation.
mini_lsm: $(PERSON_A_SOURCES) main.c $(DATABASE_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o $@ $(PERSON_A_SOURCES) main.c $(DATABASE_STORAGE_SOURCES) -lm

test-skiplist: skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) -o test_skiplist skiplist.c tests/test_skiplist.c
	./test_skiplist

test-memtable: skiplist.c memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) -o test_memtable skiplist.c memtable.c tests/test_memtable.c
	./test_memtable

test-database: $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o test_database $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	./test_database

test-database-storage: $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c
	$(CC) $(CFLAGS) -o test_database_storage $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c -lm
	./test_database_storage

test-sstable: sstable.c tests/test_sstable.c
	$(CC) $(CFLAGS) -o test_sstable sstable.c tests/test_sstable.c
	./test_sstable

test-bloom: tests/test_bloom.c bloom.c bloom.h kv_types.h
	$(CC) $(CFLAGS) -o test_bloom bloom.c tests/test_bloom.c -lm
	./test_bloom

test-storage: storage.c sstable.c bloom.c heap.c compaction.c tests/test_storage.c
	$(CC) $(CFLAGS) -o test_storage storage.c sstable.c bloom.c heap.c compaction.c tests/test_storage.c -lm
	./test_storage

test-heap: heap.c tests/test_heap.c
	$(CC) $(CFLAGS) -o test_heap heap.c tests/test_heap.c
	./test_heap

test-compaction: compaction.c heap.c sstable.c bloom.c tests/test_compaction.c
	$(CC) $(CFLAGS) -o test_compaction compaction.c heap.c sstable.c bloom.c tests/test_compaction.c -lm
	./test_compaction

test: test-skiplist test-memtable test-database test-database-storage test-sstable test-bloom test-storage test-heap test-compaction

test-bloom-sanitize:
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_bloom_san bloom.c tests/test_bloom.c -lm
	./test_bloom_san

test-database-storage-sanitize:
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_database_storage_san $(PERSON_A_SOURCES) $(DATABASE_STORAGE_SOURCES) tests/test_database_storage.c -lm
	./test_database_storage_san

test-sanitize: test-bloom-sanitize test-database-storage-sanitize
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_skiplist_san skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_memtable_san skiplist.c memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_database_san $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_sstable_san sstable.c tests/test_sstable.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_heap_san heap.c tests/test_heap.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_compaction_san compaction.c heap.c sstable.c tests/test_compaction.c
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
	$(CC) $(CFLAGS) -o mini_lsm_real $(PERSON_A_SOURCES) main.c $(REAL_STORAGE_SOURCES) -lm

clean:
	rm -f mini_lsm mini_lsm_real test_skiplist test_memtable test_database \
		test_database_storage test_database_storage_san test_sstable test_bloom test_storage test_skiplist_san test_memtable_san test_database_san \
		test_sstable_san test_bloom_san test_heap test_compaction test_heap_san test_compaction_san mini_lsm_benchmark
