#include <stdio.h>
#include "mem_pool.h"

int main() {
    printf("Starting simple test...\n");
    char buffer[1024];
    mem_pool_t pool;
    printf("Initializing pool...\n");
    mem_pool_init(&pool, buffer, sizeof(buffer), 8);
    printf("Pool initialized, blocks: %zu\n", mem_pool_get_total_blocks(&pool));
    
    printf("Allocating 1 byte...\n");
    void *ptr = mem_pool_alloc(&pool, 1, 1);
    printf("Allocated: %p\n", ptr);
    
    if (ptr) {
        printf("Freeing...\n");
        mem_pool_free(&pool, ptr, 0);
        printf("Freed\n");
    }
    
    printf("Test complete\n");
    return 0;
}
