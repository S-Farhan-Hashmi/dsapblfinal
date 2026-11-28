## bloom filter theory 
### procedure
- basically you have an array of bits 
- each key is hashed to give a certain set of probe bits 
- then this key present in sstable gives the probe bits position, these positions are used to make the values 1 in the array of bits 
- if multiple key give the same position the bit still remains 1 

### now how does search tell if it contains or maybe ?
- the target key is hashed and its probe bit positions are checked in the bit array, if all of them are 1 then it might contain the target key 
- but if even one position is 0, it is 100% guaranteed tht this target does not exist in this sstable 

### now hashing technique and effect of false positive rate with number of keys
- the lower the fp rate -> the more bits you have to store -> the more the memory used
- the higher the number of keys to store  -> the higher the fp rate (for a constant bit array size) 
- there are some mathematical formulas which do this shit (yet to look into) 
- hashing technique not yet looked into  

## Code 

BloomFilter
│
├── bits
│     └── actual bit array
│
├── bit count
│     └── how many bits are available
│
└── probe count
      └── how many positions each key gets

### bloom.h 
- this gives the contract where it uses opaque declaration 
- the functions are 
	1. bloom create : creates the bloom filter and on how many expected items and with what fp rate -> this matters due to the memory of the bit array used, so lower fp rate meaning more memory used 
	2. bloom destory : deallocates the bit array, basically frees the memory 
	3. bloom add : adds new keys to the bloom filter 
	4. bloom may contain : this is the main function of it and tells whether the sstable needs to be search or not 
- the key point is also to look at the arguments or parameters

### bloom.c 
- size from ceil : Take a positive fractional number, round it UP to a whole number, make sure that whole number can fit in size t, and return it.
- Give me a positive floating-point size. I'll round it upward to the next whole number, check that it can safely fit into size t, put the result in `*out`, and tell you whether I succeeded
