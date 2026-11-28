- Q : When we later call sstable-open(), how does it know where the valid SSTable data ends?
  A : If we deliberately define the SSTable format as fixed 321-byte records and the file contains only complete records, then EOF + file size is sufficient; a record count isn't necessary.
- the size or representation of records on disk is completely same as the one in memtable so we r matching it for now for extreme simplicity 
- 
