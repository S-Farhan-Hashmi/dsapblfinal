CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -I.
SANITIZER_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer -g

PERSON_A_SOURCES = skiplist.c memtable.c database.c
MOCK_STORAGE_SOURCES = tests/fake_storage.c
REAL_STORAGE_SOURCES = storage.c sstable.c bloom.c heap.c compaction.c

.PHONY: all test test-skiplist test-memtable test-database test-sstable test-bloom test-storage test-bloom-sanitize test-sanitize integration clean
all: mini_lsm

# Standalone demonstration uses the test-only in-memory storage substitute.
mini_lsm: $(PERSON_A_SOURCES) main.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o $@ $(PERSON_A_SOURCES) main.c $(MOCK_STORAGE_SOURCES)

test-skiplist: skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) -o test_skiplist skiplist.c tests/test_skiplist.c
	./test_skiplist

test-memtable: skiplist.c memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) -o test_memtable skiplist.c memtable.c tests/test_memtable.c
	./test_memtable

test-database: $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) -o test_database $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	./test_database

test-sstable: sstable.c tests/test_sstable.c
	$(CC) $(CFLAGS) -o test_sstable sstable.c tests/test_sstable.c
	./test_sstable

test-bloom: tests/test_bloom.c bloom.c bloom.h kv_types.h
	$(CC) $(CFLAGS) -o test_bloom bloom.c tests/test_bloom.c -lm
	./test_bloom

test-storage: storage.c sstable.c bloom.c tests/test_storage.c
	$(CC) $(CFLAGS) -o test_storage storage.c sstable.c bloom.c tests/test_storage.c -lm
	./test_storage

test: test-skiplist test-memtable test-database test-sstable test-bloom test-storage

test-bloom-sanitize:
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_bloom_san bloom.c tests/test_bloom.c -lm
	./test_bloom_san

test-sanitize: test-bloom-sanitize
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_skiplist_san skiplist.c tests/test_skiplist.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_memtable_san skiplist.c memtable.c tests/test_memtable.c
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_database_san $(PERSON_A_SOURCES) tests/test_database.c $(MOCK_STORAGE_SOURCES)
	$(CC) $(CFLAGS) $(SANITIZER_FLAGS) -o test_sstable_san sstable.c tests/test_sstable.c
	./test_skiplist_san
	./test_memtable_san
	./test_database_san
	./test_sstable_san

# Check explicitly so a missing Person B file produces an actionable message.
integration:
	@for file in $(REAL_STORAGE_SOURCES); do \
		if [ ! -f "$$file" ]; then echo "Missing Person B source: $$file"; exit 1; fi; \
	done
	$(CC) $(CFLAGS) -o mini_lsm_real $(PERSON_A_SOURCES) main.c $(REAL_STORAGE_SOURCES)

clean:
	rm -f mini_lsm mini_lsm_real test_skiplist test_memtable test_database \
		test_sstable test_bloom test_storage test_skiplist_san test_memtable_san test_database_san \
		test_sstable_san test_bloom_san
