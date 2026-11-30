#include "sstable.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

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
    if (!out) {
        return KV_ERR_INVALID;
    }

    *out = NULL;
    if (!path || path[0] == '\0') {
        return KV_ERR_INVALID;
    }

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

    if ((uintmax_t)file_size > SIZE_MAX) {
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

size_t sstable_record_count(const SSTable *sstable) {
    return sstable ? sstable->record_count : 0;
}

kv_status_t sstable_get(SSTable *sstable, const char *key, char *out_value, kv_lookup_t *result) {
	if (!sstable || !sstable->file || !key || key[0] == '\0' || strlen(key) >= KV_MAX_KEY_LEN || !result) {
	    return KV_ERR_INVALID;
	}

	kv_status_t status = KV_OK;
	if (fseek(sstable->file, 0, SEEK_SET) != 0) {
	    return KV_ERR_IO;
	}
	*result = KV_NOT_FOUND;

	for (size_t i = 0; i < sstable->record_count; ++i) {
	    kv_record_t record;
		// A failed read can mean EOF or an I/O error.
		// EOF means the key was not found among the remaining records.
	    if (fread(&record, sizeof(record), 1, sstable->file) != 1) {
	        status = ferror(sstable->file) ? KV_ERR_IO : KV_OK;
	        if (status == KV_OK) {
	            *result = KV_NOT_FOUND;
	        }
	        break;
	    }
		
		// so comparison gives -ve if value of current key is less than target key and vice versa for +ve
	    int comparison = kv_key_cmp(record.key, key);
	    if (comparison < 0) {
	        continue;
	    }
		// why do we stop here ? cuz if target is lower than the current then we know the keys after current will also be greater than target
	    if (comparison > 0) {
	        *result = KV_NOT_FOUND;
	        break;
	    }

		// this condition is when we find target == current
	    if (record.is_tombstone) {
	        *result = KV_DELETED;
	    } 
		else {
			// check if the output value where the value of target key is put is not null 
			if (!out_value) {
	            status = KV_ERR_INVALID;
	            break;
	        }
			// scans the initial max value len of the mem area pointer by value for the null char 
			// this if block only runs if the scan doesnt give a null char 
	        if (!memchr(record.value, '\0', KV_MAX_VALUE_LEN)) {
	            status = KV_ERR_INVALID;
	            break;
	        }
			// puts the strlen bytes + 1 (null char) from mem area value to mem area out_value
	        memcpy(out_value, record.value, strlen(record.value) + 1);
	        *result = KV_FOUND;
	    }
	    break;
	}

	// sets the file position indicator back to the start so that next time it starts from beginning and not where this call ended 
	// seems redundant again cuz in the beginning of func it sets to the start of file -> prevents keeping pos indicator at unknown position
	if (fseek(sstable->file, 0, SEEK_SET) != 0) {
	    return KV_ERR_IO;
	}
	return status;
}

kv_status_t sstable_iter_open(SSTable *sstable, SSTableIterator **out) {
    if (!out) {
        return KV_ERR_INVALID;
    }

    *out = NULL;
    if (!sstable || !sstable->file) {
        return KV_ERR_INVALID;
    }

    SSTableIterator *iterator = malloc(sizeof(*iterator));
    if (!iterator) {
        return KV_ERR_NOMEM;
    }

    iterator->sstable = sstable;
    iterator->current_record = 0;
    *out = iterator;
    return KV_OK;
}

bool sstable_iter_next(SSTableIterator *iterator, kv_record_t *out) {
    if (!iterator || !iterator->sstable || !iterator->sstable->file || !out) {
        return false;
    }
	// this case is when the iterator has gone past the last record of the file and hence reached eof
    if (iterator->current_record >= iterator->sstable->record_count) {
        return false;
    }
	
	// the position from which it has to iterate
    if (iterator->current_record > SIZE_MAX / sizeof(kv_record_t)) {
        return false;
    }
    size_t offset = iterator->current_record * sizeof(kv_record_t);
    if (offset > (size_t)LONG_MAX ||
        fseek(iterator->sstable->file, (long)offset, SEEK_SET) != 0) {
        return false;
    }
	
    kv_record_t record;
    if (fread(&record, sizeof(record), 1, iterator->sstable->file) != 1) {
        (void)fseek(iterator->sstable->file, 0, SEEK_SET);
        return false;
    }

    *out = record;
    ++iterator->current_record;
    // here we put the position indicator back to a known place instead of just leaving it there at the last record
	(void)fseek(iterator->sstable->file, 0, SEEK_SET);
    return true;
}

void sstable_iter_close(SSTableIterator *iterator) {
    free(iterator);
}
