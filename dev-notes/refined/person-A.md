## Header Files

- **Why do we require them?**  
  Header files provide a contract for what a particular file/module exposes. Functions are declared in the header, while their definitions are left to the implementation files. This allows the users of the module to know what functionality exists without needing to know how it is implemented.

### `kv_types.h`

- This file mainly defines the format and common types used for each key-value record.
- `kv` stands for **key-value**.
- `#ifndef KV_TYPES_H` checks whether `KV_TYPES_H` has already been defined. If it has not, everything between `#ifndef` and `#endif` is compiled. This is called an **include guard** and ensures that the header is included only once.
- `bool` is used through the `<stdbool.h>` library.
- `inline` indicates that the function is small enough that, where appropriate, the compiler can replace a function call with the actual operations of the function.
- `static` means that this helper function has internal linkage. Since `kv_key_cmp()` is defined as `static inline` in the header, each `.c` file that includes this header gets its own private copy of the helper.
- The `kv_record_t` structure defined here is important for determining the size and format of records that will eventually be written to the SSTable/storage layer.

### `storage.h`

- `typedef struct Storage Storage;` is an **opaque type declaration**. It allows the storage implementation to hide its internal structure and provides abstraction for the memory-management/storage side.
- The functions declared here can be used by other components, such as `database.c`, without those components needing to know how `Storage` is internally implemented.
- This separates the **interface** from the **implementation**.

### `memtable.h`

- Once again, this file primarily contains declarations of the functions that the MemTable exposes.
- `typedef struct MemTable MemTable;` is an **opaque type declaration**, so users of the MemTable do not need to know its internal structure.
- The actual structure of `MemTable` is defined privately inside `memtable.c`.

## C Files

- These files contain the actual implementations of the functions and structures declared or exposed through the header files.
- This is the part that performs the actual work from the perspective of the caller.

### `memtable.c`

- The actual `MemTable` structure is defined here:
  - It contains a `SkipList *list`.
  - It also stores `max_entries`, which determines when the MemTable is considered full.
- `memtable_create()` creates the MemTable and internally creates its SkipList.
- `memtable_put()` and `memtable_delete()` do not directly implement the data structure operations themselves. They delegate the actual insertion/update operation to the SkipList through `skiplist_upsert()`.
- `memtable_get()` retrieves a record from the SkipList and interprets whether it represents:
  - a normal value,
  - a tombstone/deletion, or
  - a key that does not exist.
- `memtable_export()` converts the contents of the SkipList into an array of `kv_record_t` records. This is used when the MemTable needs to be flushed to storage.
- `memtable_clear()` clears the underlying SkipList while keeping the MemTable itself available for reuse.

### `database.c`

- This file provides the higher-level database interface.
- The actual `Database` structure contains:
  - a `MemTable *memtable`
  - a `Storage *storage`
- `database_open()` creates the MemTable and opens the Storage layer.
- `database_put()` and `database_delete()` first operate on the MemTable. If the MemTable becomes full, they trigger `database_flush()`.
- `database_flush()`:
  1. Gets the number of records in the MemTable.
  2. Allocates an array of `kv_record_t`.
  3. Exports the MemTable contents into that array.
  4. Passes the records to `storage_flush()`.
  5. Clears the MemTable only if the storage operation succeeds.
- `database_get()` first checks the MemTable. If the key is not found there, it falls back to the Storage layer.
- This makes `Database` the higher-level component that connects the **MemTable** and **Storage** layers.

### `skiplist.c`

- This file contains the actual implementation of the SkipList used internally by the MemTable.
- `SkipNode` stores:
  - a `kv_record_t`,
  - its level,
  - and an array of forward pointers.
- `SkipList` stores:
  - the head node,
  - the current highest level,
  - and the number of records.
- `node_create()` allocates a SkipList node with the required number of forward pointers.
- `random_level()` determines the level of a new node probabilistically.
- `skiplist_upsert()` searches for the correct position and either:
  - updates an existing record, or
  - creates and inserts a new node.
- `skiplist_find()` searches for a key and copies the matching record into the output structure.
- `skiplist_to_array()` walks through the bottom level of the SkipList and copies its records into an array. This is used by the MemTable during flushing.
- `skiplist_clear()` removes all nodes while keeping the SkipList itself available for reuse.
- `skiplist_destroy()` clears the SkipList and then frees the SkipList itself.
