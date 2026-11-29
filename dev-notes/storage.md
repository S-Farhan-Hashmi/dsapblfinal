## code 

- SSTable and Bloom are consumed through their public APIs, not their internals. 
- so the filename format is %020 to get 0's padding
- initial table capacity is ? 

### storage table entry 
- it basically represents one SSTable on disk + everything storage needs to use this sstable 
- path is okay to keep track of which file this entry belongs to | generation is to keep track of which sstable is the latest generated so that the search can start from newest to oldest 

### storage 
- this is the actual object or structure which contains multiple sstable or as much required 
- directory path is the path of the dir containing the sstable on disk 
- we hv a dynamic array of storage table entry 
- table count is the number of entries being used
- table capacity : how many entries can the allocated array currently hold ? 
- next generation is the counter used when creating a new or next sstable 

### storable build sstable path 
- so basically it builds the sstable path for a new sstable when  
- static is used so that this function belong to only this file and no one outside this file can it. basically acts as a private helper function 
- what is __attribute__ and unused ? 
- why 33 and wht is this filename length calc using snprintf what is this now 
- 

### grow tables 
- this func job is to make sure storage-> tables has enough slots.
- it checks if the required capacity is below the current one. if it is then return ok
- if it is not then it starts from the intial table capacity if it is 0 and then keeps on doubling until the required is satisfied 
- once it is satisfied it realloc a new dynamic array of tables and we use a temp variable to save the existing table in case failure of allocation 
- 

### release table entry 
- Destroy everything this entry owns
