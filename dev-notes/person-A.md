## header files
- why do we require them ? : so that it gives a contract of what a particular file must contain, the functions are declared but the definitions are left to the ones who use it, it basically just opens the options to those who need to only know that it exists

### kv-types.h
- this file mainly defines the format of each record
- kv stands for key value 
- `#ifndef` : If KV-TYPES-H has not already been defined, compile everything between here and #endif | this is called an **include guard** | for single inclusion only
- bool is used with the library import stdbool 
- inline : so basically it says this function is tiny. If useful, consider replacing a function call with the function's actual operations 
- static : This little helper belongs privately to each .c file that includes this header.  
- this kv record defined here is useful to decide what the byte size shld be in sstable

### storage.h
- typedef struct Storage Storage; - opaque type declaration so this allows abstraction for the memory management side(person B) 
- these functions also declared can be used by the person A but they need not know how B implements
- 

### memtable.h
- once again these are just declarations of the functions
- the MemTable is also an opaque type declaration


## c files
- these files are the actual ones which implement or define the functions or structures given in the header file. this is the part who does the work in perspective of the caller 

### memtable.c
-  


### database.c

### skiplist.c


