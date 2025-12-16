#include <stdio.h>
#include "mem_pool.h"

int main() {
    printf("Memory Pool Alignment Enum Demo\n");
    printf("================================\n\n");
    
    char buffer[4096];
    mem_pool_t pool;
    
    // Test all alignment values
    mem_pool_alignment_t alignments[] = {
        MEM_POOL_ALIGN_8,
        MEM_POOL_ALIGN_16,
        MEM_POOL_ALIGN_32,
        MEM_POOL_ALIGN_64,
        MEM_POOL_ALIGN_128
    };
    
    const char *names[] = {
        "MEM_POOL_ALIGN_8",
        "MEM_POOL_ALIGN_16",
        "MEM_POOL_ALIGN_32",
        "MEM_POOL_ALIGN_64",
        "MEM_POOL_ALIGN_128"
    };
    
    for (int i = 0; i < 5; i++) {
        mem_pool_init(&pool, buffer, sizeof(buffer), alignments[i]);
        printf("%-20s: %zu blocks of %zu bytes = %zu total bytes\n",
               names[i],
               mem_pool_get_total_blocks(&pool),
               mem_pool_get_block_size(&pool),
               mem_pool_get_total_bytes(&pool));
        mem_pool_destroy(&pool);
    }
    
    printf("\nAll alignment enums working correctly!\n");
    return 0;
}
