#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    assert(system("./test_skiplist") == 0);
    assert(system("./test_memtable") == 0);
    assert(system("./test_database") == 0);
    puts("All Person A tests passed.");
    return 0;
}
