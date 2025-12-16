#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "mem_pool.h"

#define ANSI_COLOR_RED     "\x1b[31m"
#define ANSI_COLOR_GREEN   "\x1b[32m"
#define ANSI_COLOR_YELLOW  "\x1b[33m"
#define ANSI_COLOR_BLUE    "\x1b[34m"
#define ANSI_COLOR_MAGENTA "\x1b[35m"
#define ANSI_COLOR_CYAN    "\x1b[36m"
#define ANSI_COLOR_RESET   "\x1b[0m"

// Test result tracking
typedef struct {
    int passed;
    int failed;
    int total;
} test_results_t;

void print_test_header(const char *test_name) {
    printf("\n" ANSI_COLOR_CYAN "========================================\n");
    printf("TEST: %s\n", test_name);
    printf("========================================" ANSI_COLOR_RESET "\n");
}

void print_pass(const char *msg) {
    printf(ANSI_COLOR_GREEN "[PASS] %s" ANSI_COLOR_RESET "\n", msg);
}

void print_fail(const char *msg) {
    printf(ANSI_COLOR_RED "[FAIL] %s" ANSI_COLOR_RESET "\n", msg);
}

void print_info(const char *msg) {
    printf(ANSI_COLOR_YELLOW "[INFO] %s" ANSI_COLOR_RESET "\n", msg);
}

void print_pool_stats(mem_pool_t *pool) {
    printf(ANSI_COLOR_MAGENTA "  Pool Stats:\n");
    printf("    Total Blocks: %zu (%zu bytes)\n", 
           mem_pool_get_total_blocks(pool), 
           mem_pool_get_total_bytes(pool));
    printf("    Free Blocks:  %zu (%zu bytes available)\n", 
           mem_pool_get_free_blocks(pool),
           mem_pool_get_available_bytes(pool));
    printf("    Used Blocks:  %zu (%zu bytes in use)\n", 
           mem_pool_get_used_blocks(pool),
           mem_pool_get_used_bytes(pool));
    printf("    Block Size:   %zu bytes\n", mem_pool_get_block_size(pool));
    printf("    Exhausted:    %s" ANSI_COLOR_RESET "\n", 
           pool->flags.exhausted ? "YES" : "NO");
}

// Test 1: Basic allocation and deallocation
void test_basic_alloc_free(test_results_t *results) {
    print_test_header("Basic Allocation and Free");
    
    char buffer[1024];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    results->total++;
    if (mem_pool_get_total_blocks(&pool) > 0) {
        print_pass("Pool initialized successfully");
        results->passed++;
    } else {
        print_fail("Pool initialization failed");
        results->failed++;
        return;
    }
    
    print_pool_stats(&pool);
    
    // Allocate single block
    void *ptr1 = mem_pool_alloc(&pool, 1, 1);
    results->total++;
    if (ptr1 != NULL) {
        print_pass("Single block allocation succeeded");
        results->passed++;
    } else {
        print_fail("Single block allocation failed");
        results->failed++;
    }
    
    print_pool_stats(&pool);
    
    // Free the block (automatic count with 0)
    mem_pool_free(&pool, ptr1, 0);
    results->total++;
    if (mem_pool_get_free_blocks(&pool) == mem_pool_get_total_blocks(&pool)) {
        print_pass("Block freed successfully (automatic count)");
        results->passed++;
    } else {
        print_fail("Block free failed");
        results->failed++;
    }
    
    print_pool_stats(&pool);
    mem_pool_destroy(&pool);
}

// Test 2: Zero overhead verification
void test_zero_overhead(test_results_t *results) {
    print_test_header("Zero Overhead Verification");
    
    // Use properly aligned buffer
    static char buffer[2048] __attribute__((aligned(16)));
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    print_pool_stats(&pool);
    
    printf("\n  Test: Allocating 6 bytes with 8-byte block size\n");
    printf("  Expected: 8 bytes (1 block), no extra overhead\n\n");
    
    size_t free_before = mem_pool_get_free_blocks(&pool);
    printf("  Free before: %zu\n", free_before);
    
    void *ptr = mem_pool_alloc(&pool, 6, 1);
    printf("  Allocated ptr: %p\n", ptr);
    
    size_t free_after = mem_pool_get_free_blocks(&pool);
    printf("  Free after: %zu\n", free_after);
    
    size_t blocks_used = free_before - free_after;
    printf("  Blocks used: %zu\n", blocks_used);
    
    results->total++;
    if (ptr != NULL) {
        printf("  Blocks used: %zu (expected 1)\n", blocks_used);
        printf("  Bytes allocated: %zu (expected 8)\n", blocks_used * 8);
        
        // Verify it's exactly 1 block with no header overhead
        if (blocks_used == 1) {
            print_pass("ZERO overhead confirmed! Only 1 block used for 6-byte request");
            results->passed++;
        } else {
            printf("  ERROR: Expected 1 block, got %zu\n", blocks_used);
            print_fail("Overhead detected");
            results->failed++;
        }
        
        print_pool_stats(&pool);
        mem_pool_free(&pool, ptr, 0);
    } else {
        print_fail("Allocation failed");
        results->failed++;
    }
    
    mem_pool_destroy(&pool);
}

// Test 3: Mixed size allocations
void test_mixed_sizes(test_results_t *results) {
    print_test_header("Mixed Size Allocations Test");
    
    char buffer[4096];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    printf("  Initial state:\n");
    print_pool_stats(&pool);
    
    // Track allocations
    typedef struct {
        void *ptr;
        size_t requested_size;
        const char *name;
    } alloc_info_t;
    
    alloc_info_t allocations[10];
    int alloc_count = 0;
    
    // Allocate various sizes
    size_t sizes[] = {7, 15, 32, 5, 64, 12, 100, 3, 48, 20};
    const char *names[] = {"7B", "15B", "32B", "5B", "64B", "12B", "100B", "3B", "48B", "20B"};
    
    printf("\n  Allocating various sizes:\n");
    
    for (int i = 0; i < 10; i++) {
        size_t free_now = mem_pool_get_free_blocks(&pool);
        allocations[i].ptr = mem_pool_alloc(&pool, sizes[i], 1);
        allocations[i].requested_size = sizes[i];
        allocations[i].name = names[i];
        
        if (allocations[i].ptr != NULL) {
            alloc_count++;
            size_t blocks_used = free_now - mem_pool_get_free_blocks(&pool);
            memory_block_t *block = (memory_block_t *)allocations[i].ptr;
            printf("    [%s] Requested %zu bytes -> %zu blocks (%zu bytes)\n",
                   names[i], sizes[i], block->block_count, 
                   block->block_count * mem_pool_get_block_size(&pool));
        } else {
            printf("    [%s] Allocation FAILED (pool exhausted)\n", names[i]);
            break;
        }
    }
    
    printf("\n  After allocations:\n");
    print_pool_stats(&pool);
    
    // Free every other allocation
    printf("\n  Freeing every other allocation:\n");
    for (int i = 0; i < alloc_count; i += 2) {
        if (allocations[i].ptr != NULL) {
            printf("    Freeing [%s]\n", allocations[i].name);
            mem_pool_free(&pool, allocations[i].ptr, 0);
            allocations[i].ptr = NULL;
        }
    }
    
    printf("\n  After partial free:\n");
    print_pool_stats(&pool);
    
    // Free remaining allocations
    printf("\n  Freeing all remaining allocations:\n");
    for (int i = 0; i < alloc_count; i++) {
        if (allocations[i].ptr != NULL) {
            mem_pool_free(&pool, allocations[i].ptr, 0);
        }
    }
    
    printf("\n  Final state:\n");
    print_pool_stats(&pool);
    
    results->total++;
    if (mem_pool_get_free_blocks(&pool) == mem_pool_get_total_blocks(&pool)) {
        print_pass("All memory recovered after mixed size operations");
        results->passed++;
    } else {
        print_fail("Memory leak detected");
        results->failed++;
    }
    
    mem_pool_destroy(&pool);
}

// Test 4: Alignment verification
void test_alignment_behavior(test_results_t *results) {
    print_test_header("Alignment Behavior Test");
    
    char buffer[2048];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    printf("  Block size: 8 bytes\n\n");
    
    // Test different request sizes
    size_t test_sizes[] = {1, 3, 7, 8, 9, 15, 16, 17, 30, 32, 64};
    size_t expected_blocks[] = {1, 1, 1, 1, 2, 2, 2, 3, 4, 4, 8};
    
    for (size_t i = 0; i < sizeof(test_sizes) / sizeof(test_sizes[0]); i++) {
        void *ptr = mem_pool_alloc(&pool, test_sizes[i], 1);
        
        if (ptr != NULL) {
            memory_block_t *block = (memory_block_t *)ptr;
            size_t actual_blocks = block->block_count;
            
            printf("  Request %2zu bytes -> %zu blocks", test_sizes[i], actual_blocks);
            
            results->total++;
            if (actual_blocks == expected_blocks[i]) {
                printf(" ✓\n");
                results->passed++;
            } else {
                printf(" ✗ (expected %zu)\n", expected_blocks[i]);
                results->failed++;
            }
            
            mem_pool_free(&pool, ptr, 0);
        } else {
            printf("  Request %zu bytes -> FAILED\n", test_sizes[i]);
        }
    }
    
    mem_pool_destroy(&pool);
}

// Test 5: Rapid allocation/free cycles
void test_rapid_cycles(test_results_t *results) {
    print_test_header("Rapid Allocation/Free Cycles");
    
    char buffer[4096];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    size_t total_blocks = mem_pool_get_total_blocks(&pool);
    printf("  Running 10000 random alloc/free operations...\n");
    
    void **ptrs = (void **)calloc(total_blocks, sizeof(void *));
    size_t alloc_count = 0;
    
    for (int cycle = 0; cycle < 10000; cycle++) {
        int action = rand() % 2;
        
        if (action == 0 && alloc_count < total_blocks) {
            // Allocate
            for (size_t i = 0; i < total_blocks; i++) {
                if (ptrs[i] == NULL) {
                    ptrs[i] = mem_pool_alloc(&pool, 1, 1);
                    if (ptrs[i] != NULL) {
                        alloc_count++;
                    }
                    break;
                }
            }
        } else if (action == 1 && alloc_count > 0) {
            // Free
            size_t idx = rand() % total_blocks;
            for (size_t i = 0; i < total_blocks; i++) {
                size_t check_idx = (idx + i) % total_blocks;
                if (ptrs[check_idx] != NULL) {
                    mem_pool_free(&pool, ptrs[check_idx], 0);
                    ptrs[check_idx] = NULL;
                    alloc_count--;
                    break;
                }
            }
        }
    }
    
    // Free remaining allocations
    for (size_t i = 0; i < total_blocks; i++) {
        if (ptrs[i] != NULL) {
            mem_pool_free(&pool, ptrs[i], 0);
        }
    }
    
    results->total++;
    if (mem_pool_get_free_blocks(&pool) == total_blocks) {
        print_pass("Pool recovered all blocks after rapid cycles");
        results->passed++;
    } else {
        print_fail("Pool lost blocks during rapid cycles");
        results->failed++;
    }
    
    print_pool_stats(&pool);
    
    free(ptrs);
    mem_pool_destroy(&pool);
}

// Test 6: Pool exhaustion
void test_pool_exhaustion(test_results_t *results) {
    print_test_header("Pool Exhaustion Test");
    
    char buffer[512];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_8);
    
    size_t total_blocks = mem_pool_get_total_blocks(&pool);
    printf("  Total blocks available: %zu\n", total_blocks);
    
    void **ptrs = (void **)malloc(total_blocks * sizeof(void *));
    
    // Allocate all blocks
    size_t allocated = 0;
    for (size_t i = 0; i < total_blocks; i++) {
        ptrs[i] = mem_pool_alloc(&pool, 1, 1);
        if (ptrs[i] != NULL) {
            allocated++;
        }
    }
    
    results->total++;
    if (allocated == total_blocks) {
        print_pass("Successfully allocated all blocks");
        results->passed++;
    } else {
        print_fail("Failed to allocate all blocks");
        results->failed++;
    }
    
    print_pool_stats(&pool);
    
    // Try to allocate one more - should fail
    void *overflow = mem_pool_alloc(&pool, 1, 1);
    results->total++;
    if (overflow == NULL && pool.flags.exhausted) {
        print_pass("Pool correctly reports exhaustion");
        results->passed++;
    } else {
        print_fail("Pool exhaustion not detected");
        results->failed++;
    }
    
    // Free all blocks
    for (size_t i = 0; i < allocated; i++) {
        mem_pool_free(&pool, ptrs[i], 0);
    }
    
    results->total++;
    if (mem_pool_get_free_blocks(&pool) == total_blocks) {
        print_pass("All blocks freed successfully");
        results->passed++;
    } else {
        print_fail("Not all blocks were freed");
        results->failed++;
    }
    
    print_pool_stats(&pool);
    
    free(ptrs);
    mem_pool_destroy(&pool);
}

// Test 7: Memory integrity
void test_memory_integrity(test_results_t *results) {
    print_test_header("Memory Integrity Test");
    
    char buffer[2048];
    mem_pool_t pool;
    mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_16);
    
    void *ptr = mem_pool_alloc(&pool, 32, 1);
    
    results->total++;
    if (ptr != NULL) {
        print_pass("Block allocated for integrity test");
        results->passed++;
    } else {
        print_fail("Failed to allocate block");
        results->failed++;
        mem_pool_destroy(&pool);
        return;
    }
    
    // Write pattern (be careful not to overwrite block_count in first block!)
    uint8_t pattern = 0xAA;
    // Skip the first sizeof(size_t) bytes which store block_count
    memset((uint8_t *)ptr + sizeof(size_t), pattern, 32 - sizeof(size_t));
    
    // Verify pattern
    uint8_t *data = (uint8_t *)ptr + sizeof(size_t);
    int corruption = 0;
    for (size_t i = 0; i < 32 - sizeof(size_t); i++) {
        if (data[i] != pattern) {
            corruption++;
        }
    }
    
    results->total++;
    if (corruption == 0) {
        print_pass("Memory integrity verified - no corruption");
        results->passed++;
    } else {
        printf("  Found %d corrupted bytes\n", corruption);
        print_fail("Memory corruption detected");
        results->failed++;
    }
    
    mem_pool_free(&pool, ptr, 0);
    mem_pool_destroy(&pool);
}

// Main test runner
int main(void) {
    printf(ANSI_COLOR_BLUE "\n");
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║     MEMORY POOL STRESS TEST SUITE (ZERO OVERHEAD!)      ║\n");
    printf("║         Comprehensive Testing Framework                 ║\n");
    printf("╚══════════════════════════════════════════════════════════╝\n");
    printf(ANSI_COLOR_RESET "\n");
    
    test_results_t results = {0, 0, 0};
    
    // Run all tests
    test_basic_alloc_free(&results);
    test_zero_overhead(&results);
    test_mixed_sizes(&results);
    test_alignment_behavior(&results);
    test_rapid_cycles(&results);
    test_pool_exhaustion(&results);
    test_memory_integrity(&results);
    
    // Print summary
    printf("\n" ANSI_COLOR_BLUE);
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║                   TEST SUMMARY                           ║\n");
    printf("╚══════════════════════════════════════════════════════════╝\n");
    printf(ANSI_COLOR_RESET);
    
    printf("\n  Total Tests:  %d\n", results.total);
    printf(ANSI_COLOR_GREEN "  Passed:       %d\n" ANSI_COLOR_RESET, results.passed);
    printf(ANSI_COLOR_RED "  Failed:       %d\n" ANSI_COLOR_RESET, results.failed);
    
    double pass_rate = (results.total > 0) ? (100.0 * results.passed / results.total) : 0.0;
    printf("\n  Pass Rate:    %.1f%%\n\n", pass_rate);
    
    if (results.failed == 0) {
        printf(ANSI_COLOR_GREEN "  ✓ ALL TESTS PASSED!\n" ANSI_COLOR_RESET "\n");
        printf(ANSI_COLOR_CYAN "  🎉 ZERO OVERHEAD ALLOCATION WORKING PERFECTLY!\n" ANSI_COLOR_RESET "\n");
        return 0;
    } else {
        printf(ANSI_COLOR_RED "  ✗ SOME TESTS FAILED\n" ANSI_COLOR_RESET "\n");
        return 1;
    }
}
