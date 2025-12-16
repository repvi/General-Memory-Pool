#include <stdio.h>
#include "mem_pool.h"

int main() {
    printf("Test 1: Basic test\n");
    static char buffer[2048] __attribute__((aligned(16)));
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), 4);
    printf("Pool initialized with %zu blocks\n", mem_pool_get_total_blocks(&pool));
    
    printf("Allocating 6 bytes...\n");
    void *ptr = mem_pool_alloc(&pool, 6, 1);
    printf("Allocated at %p\n", ptr);
    
    if (ptr) {
        printf("Free blocks before free: %zu\n", mem_pool_get_free_blocks(&pool));
        printf("Freeing with count=0...\n");
        mem_pool_free(&pool, ptr, 0);
        printf("Free blocks after free: %zu\n", mem_pool_get_free_blocks(&pool));
    }
    
    return 0;
}
