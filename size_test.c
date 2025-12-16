#include <stdio.h>
#include <stdint.h>
#include "mem_pool.h"

int main() {
    printf("Size of memory_block_t: %zu\n", sizeof(memory_block_t));
    printf("Size of size_t: %zu\n", sizeof(size_t));
    printf("Size of pointer: %zu\n", sizeof(void*));
    
    char buffer[2048];
    mem_pool_t pool;
    printf("Initializing pool...\n");
    mem_pool_init(&pool, buffer, sizeof(buffer), 4);
    printf("Pool initialized, blocks: %zu, block_size: %zu\n", 
           mem_pool_get_total_blocks(&pool),
           mem_pool_get_block_size(&pool));
    
    printf("Testing allocation of 6 bytes...\n");
    fflush(stdout);
    void *ptr = mem_pool_alloc(&pool, 6, 1);
    printf("Result: %p\n", ptr);
    
    return 0;
}
