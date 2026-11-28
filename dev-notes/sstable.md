- sstable abbreviates : sorted string table 
- the header file contains the declarations 

### doubts

1. sstable write : has the count to know how many records are passed to be written 
2. open : the `**out` here is used to give the SSTable opened as the output since only one value can be returned 
3. iter open :same format as above but gives the iterator object to the pointer
4. iter next : here its important to note that out here matches the record which last accessed to keep track of which record to start the next iteration from 


