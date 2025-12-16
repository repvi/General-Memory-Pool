/**
 * @file mem_pool.h
 * @brief Fixed-size memory pool allocator optimized for ESP32 family
 *
 * This header exposes a simple, deterministic fixed-block memory pool API
 * intended for use in constrained embedded contexts (FreeRTOS tasks and
 * optionally ISRs when the pool is allocated in IRAM). The pool provides
 * O(1) alloc/free semantics using a single-linked free list stored inside
 * each block.
 *
 * Key characteristics:
 * - Preallocated contiguous memory region to avoid heap fragmentation
 * - Optional alignment and heap-capability selection via `heap_caps` APIs
 * - Small deterministic runtime overhead suitable for real-time code
 *
 * Usage example:
 * @code
 * mem_pool_t pool;
 * mem_pool_init(&pool, MEM_POOL_NO_ALIGNMENT, 128, 32, MALLOC_CAP_8BIT);
 * void *p = mem_pool_alloc(&pool);
 * mem_pool_free(&pool, p);
 * mem_pool_destroy(&pool);
 * @endcode
 *
 * @note The implementation stores a small header in each block (a `next`
 * pointer). The usable payload begins at the block start — callers should
 * account for header size if necessary or use the block size exactly as
 * provided to the pool initializer.
 *
 * @warning The API performs basic validation but does not provide built-in
 * double-free detection unless enabled in debug builds. Add external
 * synchronization (mutex/portMUX) if multiple tasks will concurrently
 * call `mem_pool_alloc`/`mem_pool_free` on the same pool.
 *
 * @since 2025-05-26
 */

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "genlist.h"

#define MEM_POOL_NO_ALIGNMENT (size_t)(-1)

#ifdef __cplusplus
extern "C" {
#endif

typedef enum mem_pool_alignment {
    MEM_POOL_ALIGN_8   = 8,
    MEM_POOL_ALIGN_16  = 16,
    MEM_POOL_ALIGN_32  = 32,
    MEM_POOL_ALIGN_64  = 64,
    MEM_POOL_ALIGN_128 = 128
} mem_pool_alignment_t;

typedef union memory_block {
    union memory_block *next;   // When FREE: points to next free block
    size_t block_count;         // When ALLOCATED: stores number of blocks (if block_size >= sizeof(size_t))
    uint16_t block_count_small; // When ALLOCATED: stores number of blocks (if block_size < sizeof(size_t))
} memory_block_t;

// Note: When block_size < sizeof(size_t), we use block_count_small (uint16_t, max 65535 blocks)
// When block_size >= sizeof(size_t), we use block_count (size_t, unlimited)

enum mem_pool_errors_t {
    MEM_POOL_ERROR_NOT_INITIALIZED = 0,
    MEM_POOL_SUCCESS,
    MEM_POOL_ERROR_INVALID_PARAMS,
    MEM_POOL_ERROR_INVALID_BLOCK,
};

typedef struct {
    void *memory; // remove in the future if updated to not need it
    memory_block_t *memory_free;
    size_t block_size;
    size_t num_blocks;
    size_t free_blocks;
    size_t total_allocated; // for statistics
    size_t alignment;
    struct {
        uintptr_t start;
        uintptr_t end;
    } memory_address;
    struct {
        enum mem_pool_errors_t last_error : 4;
        int initialized : 1; // not used currently for anything
        int exhausted : 1;
        int reserved : 26;
    } flags;
} mem_pool_t;

/**
 * @brief Initialize a memory pool with specified alignment.
 *
 * @param[in,out] pool Pointer to the memory pool structure to initialize.
 * @param[in] buffer Raw buffer to use for the pool.
 * @param[in] buffer_size Total size of the buffer in bytes.
 * @param[in] base_alignment Base alignment for the pool. Use mem_pool_alignment_t enum values:
 *                           MEM_POOL_ALIGN_8, MEM_POOL_ALIGN_16, MEM_POOL_ALIGN_32,
 *                           MEM_POOL_ALIGN_64, or MEM_POOL_ALIGN_128.
 *
 * @note The buffer start address will be aligned to base_alignment automatically.
 *       Block size is set equal to base_alignment.
 *       All future allocations from this pool will maintain this alignment.
 */
void mem_pool_init(mem_pool_t *const pool, void* buffer, size_t buffer_size, mem_pool_alignment_t base_alignment);

/**
 * @brief Allocate block(s) from the memory pool.
 *
 * @param[in,out] pool Pointer to an initialized memory pool.
 * @param[in] size Requested size in bytes.
 * @param[in] count Number of contiguous blocks to allocate.
 * @return void* Pointer to allocated memory or NULL if pool is exhausted.
 *
 * @note The allocation is rounded up to block_size boundaries. For example, requesting 6 bytes
 *       with 4-byte block_size allocates 8 bytes (2 blocks). The block count is stored in the
 *       first block's union (reusing the space), so there's ZERO additional overhead.
 *       Use mem_pool_free() with count=0 to automatically retrieve the stored block count.
 */
void *mem_pool_alloc(mem_pool_t *const pool, size_t size, size_t count);

/**
 * @brief Get number of free blocks in the pool.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Number of free blocks (0 if pool is NULL or exhausted).
 */
size_t mem_pool_get_free_blocks(const mem_pool_t *const pool);

/**
 * @brief Get total blocks managed by the pool.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Total number of blocks (0 if pool is NULL).
 */
size_t mem_pool_get_total_blocks(const mem_pool_t *const pool);

/**
 * @brief Get number of used blocks in the pool.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Number of blocks currently allocated/used.
 */
size_t mem_pool_get_used_blocks(const mem_pool_t *const pool);

/**
 * @brief Get block size for this pool.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Size of a single block in bytes (0 if pool is NULL).
 */
size_t mem_pool_get_block_size(const mem_pool_t *const pool);

/**
 * @brief Return a previously allocated block(s) to the pool.
 *
 * @param[in,out] pool Pointer to the memory pool.
 * @param[in] block Pointer to memory previously returned by `mem_pool_alloc`.
 * @param[in] count Number of contiguous blocks to free. If 0, automatically retrieves
 *                  count from the block's stored value. If non-zero, uses provided count
 *                  (for backwards compatibility or manual override).
 *
 * @note The block count is stored in the first block using the union's block_count field.
 */
void mem_pool_free(mem_pool_t *const pool, void *block, int count);

/**
 * @brief Destroy the memory pool and free underlying memory.
 *
 * @param[in,out] pool Pointer to the memory pool. After call, the pool is no longer usable.
 */
void mem_pool_destroy(mem_pool_t *const pool);

/**
 * @brief Calculate the actual allocation size based on pool's alignment.
 *
 * @param[in] mem_pool Pointer to the memory pool.
 * @param[in] count Requested number of bytes.
 * @return size_t Actual number of bytes that will be allocated (aligned to block size).
 */
size_t mem_pool_get_aligned_count(mem_pool_t *mem_pool, size_t count);

/**
 * @brief Get available memory in bytes.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Number of free bytes available.
 */
size_t mem_pool_get_available_bytes(const mem_pool_t *const pool);

/**
 * @brief Get used memory in bytes.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Number of bytes currently in use.
 */
size_t mem_pool_get_used_bytes(const mem_pool_t *const pool);

/**
 * @brief Get total memory in bytes.
 *
 * @param[in] pool Pointer to the memory pool.
 * @return size_t Total size of the memory pool in bytes.
 */
size_t mem_pool_get_total_bytes(const mem_pool_t *const pool);

#ifdef __cplusplus
}
#endif
