- **SSTable** abbreviates **Sorted String Table**.
- The header file contains the declarations of the functions exposed by the SSTable module.

### Doubts

1. **SSTable write:**  
   The `count` parameter tells the function how many records are being passed to it for writing.

2. **Open:**  
   The `**out` parameter is used to return the opened `SSTable` object through a pointer. Since a C function can directly return only one value, an output parameter such as `SSTable **out` can be used to return the created object while the function's normal return value is used for the status/error code.

3. **Iterator open:**  
   This follows the same pattern as above. The iterator is created inside the function and returned to the caller through the `**out` parameter.

4. **Iterator next:**  
   Here, it is important to note that `out` receives the record that was accessed during the current iteration. The iterator itself keeps track of its current position, allowing the next call to continue from the appropriate record rather than starting the iteration again.
