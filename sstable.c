#include "sstable.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * SSTable files contain zero or more consecutive raw kv_record_t objects.
 * Each object occupies exactly sizeof(kv_record_t) bytes. The format has no
 * header, magic, version, record count, key/value length fields, index,
 * Bloom filter, or other metadata.
 */
struct SSTable {
	FILE *file;
	size_t record_count;
};

struct SSTableIterator {
    SSTable *sstable;
    size_t current_record;
};

// size_t is used here for count because it is standard type for object sizes and counts
kv_status_t sstable_write(const char *path, const kv_record_t *records, size_t count) {

    if(!path || path[0] == '\0' || (count != 0 && !records)) return KV_ERR_INVALID;

    FILE *file = fopen(path, "wb");
    if(!file) return KV_ERR_IO;

    kv_status_t status = KV_OK;
    for(size_t i = 0; i < count; i++) {
        // writes 1 item of data, of sizeof() bytes long to the file stream obtaining the items from the &records 
		if(fwrite(&records[i], sizeof(records[i]), 1, file) != 1) {
            status = KV_ERR_IO;
            break;
        }
    }

    if(fclose(file) != 0) status = KV_ERR_IO;
    return status;
}

kv_status_t sstable_open(const char *path, SSTable **out) {
    if (!path || path[0] == '\0' || !out) {
        return KV_ERR_INVALID;
    }

    *out = NULL;
    FILE *file = fopen(path, "rb");
    if (!file) {
        return KV_ERR_IO;
    }
	
	// fseek sets the file pos indicator pointed by file to the new position given by offset from EOF due to whence being SEEK_END
	// basically tells the file position indicator to move to end of the file 
    if (fseek(file, 0, SEEK_END) != 0) {
        (void)fclose(file);
        return KV_ERR_IO;
    }

	// file_size obtains the current value of the file position indicator for the stream pointed to by stream. | basically gives the file siz in bytes
    long file_size = ftell(file);
    if (file_size < 0) {
        (void)fclose(file);
        return KV_ERR_IO;
    }

	// Convert the validated file size to size_t for size/count calculations.
	size_t size =(size_t)file_size;

    if (size% sizeof(kv_record_t) != 0) {
        (void)fclose(file);
        return KV_ERR_INVALID;
    }

    SSTable *sstable = malloc(sizeof(*sstable));
    if (!sstable) {
        (void)fclose(file);
        return KV_ERR_NOMEM;
    }

    sstable->file = file;
    sstable->record_count = size/sizeof(kv_record_t);
    *out = sstable;
    return KV_OK;
}

void sstable_close(SSTable *sstable) {
    // if sstable itself is null 
	if (!sstable) {
        return;
    }
	// Close the FILE owned by the SSTable, if it is open.
    if (sstable->file) {
        (void)fclose(sstable->file);
    }
	// sstable also has record count other than file just to keep in mind
    free(sstable);
}
