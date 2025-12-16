#include "mem_pool.h"

static inline bool is_power_of_2(size_t n)
{
    return n > 0 && ((n & (n - 1)) == 0);
}

static inline size_t align_up(uintptr_t ptr, size_t alignment)
{
    if (alignment <= 1) return ptr;
    return (ptr + alignment - 1) & ~(alignment - 1);
}

static inline size_t round_up_to_power_of_2(size_t n)
{
    if (n <= 1) return 1;
    
    // Check if already a power of 2
    if ((n & (n - 1)) == 0) return n;
    
    // Round up to next power of 2
    size_t power = 1;
    while (power < n) {
        power <<= 1;
    }
    return power;
}

static inline size_t round_up_to_multiple(size_t value, size_t multiple)
{
    if (multiple <= 1) return value;
    return ((value + multiple - 1) / multiple) * multiple;
}

static void set_mem_block_list(void *buffer, size_t num_blocks, size_t block_size)
{
    memory_block_t *blk = (memory_block_t *)buffer;
    for (size_t i = 0; i < num_blocks; ++i) {
        if (i + 1 < num_blocks) {
            blk->next = (memory_block_t *)((uint8_t *)blk + block_size);
            blk = blk->next;
        } else {
            blk->next = NULL;
        }
    }
}

void mem_pool_init(mem_pool_t *const pool, void* buffer, size_t buffer_size, mem_pool_alignment_t base_alignment)
{
    if (!pool) return;
    
    // Validate base alignment: must be one of the enum values
    // This ensures the union (size_t/pointer) fits within each block
    size_t alignment_value = (size_t)base_alignment;
    if (alignment_value < 8 || !is_power_of_2(alignment_value)) {
        pool->memory = NULL;
        pool->memory_free = NULL;
        pool->block_size = 0;
        pool->num_blocks = 0;
        pool->free_blocks = 0;
        pool->total_allocated = 0;
        pool->alignment = 0;
        pool->memory_address.start = 0;
        pool->memory_address.end = 0;
        pool->flags.initialized = 0;
        pool->flags.exhausted = 0;
        pool->flags.last_error = MEM_POOL_ERROR_INVALID_PARAMS;
        return;
    }
    
    // Block size equals alignment (minimum 8 bytes to fit the union)
    size_t block_size = alignment_value;
    
    if (buffer && buffer_size >= block_size) {
        // Align the buffer to the base alignment
        uintptr_t aligned_start = align_up((uintptr_t)buffer, alignment_value);
        size_t alignment_offset = aligned_start - (uintptr_t)buffer;
        
        // Check if we have enough space after alignment
        if (alignment_offset >= buffer_size) {
            pool->memory = NULL;
            pool->memory_free = NULL;
            pool->block_size = 0;
            pool->num_blocks = 0;
            pool->free_blocks = 0;
            pool->total_allocated = 0;
            pool->alignment = 0;
            pool->memory_address.start = 0;
            pool->memory_address.end = 0;
            pool->flags.initialized = 0;
            pool->flags.exhausted = 0;
            pool->flags.last_error = MEM_POOL_ERROR_INVALID_PARAMS;
            return;
        }
        
        size_t adjusted_size = buffer_size - alignment_offset;
        void *aligned_buffer = (void *)aligned_start;
        
        size_t num_blocks = adjusted_size / block_size;
        
        pool->alignment = alignment_value;
        pool->block_size = block_size;
        pool->free_blocks = num_blocks;
        pool->num_blocks = num_blocks;
        pool->total_allocated = 0;
        pool->memory = aligned_buffer;
        pool->memory_free = (memory_block_t *)aligned_buffer;
        pool->memory_address.start = aligned_start;
        pool->memory_address.end = aligned_start + (num_blocks * block_size);
        set_mem_block_list(pool->memory, num_blocks, block_size);
        pool->flags.initialized = 1;
        pool->flags.exhausted = 0;
        pool->flags.last_error = MEM_POOL_SUCCESS;
    }
    else {
        pool->memory = NULL;
        pool->memory_free = NULL;
        pool->block_size = 0;
        pool->num_blocks = 0;
        pool->free_blocks = 0;
        pool->total_allocated = 0;
        pool->alignment = 0;
        pool->memory_address.start = 0;
        pool->memory_address.end = 0;
        pool->flags.initialized = 0;
        pool->flags.exhausted = 0;
        pool->flags.last_error = MEM_POOL_ERROR_INVALID_PARAMS;
    }
}

void *mem_pool_alloc(mem_pool_t *const pool, size_t size, size_t count)
{
    if (!pool || !pool->flags.initialized) return NULL;
    if (size == 0 || count == 0) return NULL;
    size_t total_size = size * count;
    
    // Round user request up to block size boundary (alignment requirement)
    size_t user_data_aligned = round_up_to_multiple(total_size, pool->block_size);
    
    // Calculate minimum blocks needed (no extra header - we reuse the union space!)
    size_t blocks_needed = (user_data_aligned + pool->block_size - 1) / pool->block_size;
    if (blocks_needed == 0) blocks_needed = 1;
    
    if (pool->free_blocks < blocks_needed) {
        pool->flags.exhausted = 1;
        return NULL;
    }

    // For single block allocation, use fast path
    if (blocks_needed == 1) {
        memory_block_t *chunk = pool->memory_free;
        if (chunk) {
            pool->memory_free = chunk->next;
            pool->free_blocks--;
            pool->total_allocated++;
            pool->flags.last_error = MEM_POOL_SUCCESS;
            
            // Store block count in union (block_size >= 8, so union always fits)
            chunk->block_count = 1;
            
            // Return pointer directly (no offset needed)
            return (void *)chunk;
        }
        else {
            pool->flags.exhausted = 1;
        }
        return NULL;
    }

    // For multi-block allocation, need to find contiguous blocks
    memory_block_t *prev = NULL;
    memory_block_t *current = pool->memory_free;
    
    while (current) {
        // Check if we have 'blocks_needed' contiguous blocks starting from current
        bool is_contiguous = true;
        memory_block_t *check = current;
        
        for (size_t i = 0; i < blocks_needed - 1; ++i) {
            if (!check->next) {
                is_contiguous = false;
                break;
            }
            // Check if next block is physically contiguous
            uintptr_t expected_next = (uintptr_t)check + pool->block_size;
            if ((uintptr_t)check->next != expected_next) {
                is_contiguous = false;
                break;
            }
            check = check->next;
        }
        
        if (is_contiguous) {
            // Found contiguous blocks, allocate them
            memory_block_t *last_allocated = check;
            
            // Unlink the allocated blocks from the free list
            if (prev) {
                prev->next = last_allocated->next;
            } else {
                pool->memory_free = last_allocated->next;
            }
            
            pool->free_blocks -= blocks_needed;
            pool->total_allocated += blocks_needed;
            pool->flags.last_error = MEM_POOL_SUCCESS;
            
            // Store block count in union (block_size >= 8, so union always fits)
            current->block_count = blocks_needed;
            
            // Return pointer directly
            return (void *)current;
        }
        
        // Move to next block in free list
        prev = current;
        current = current->next;
    }
    
    // No contiguous blocks found
    pool->flags.exhausted = 1;
    pool->flags.last_error = MEM_POOL_ERROR_INVALID_PARAMS;
    return NULL;
}

size_t mem_pool_get_free_blocks(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return pool->free_blocks;
}

size_t mem_pool_get_total_blocks(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return pool->num_blocks;
}

size_t mem_pool_get_used_blocks(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    size_t total_blocks = pool->num_blocks;
    size_t free_blocks = pool->free_blocks;
    return (total_blocks - free_blocks);
}

size_t mem_pool_get_block_size(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return pool->block_size;
}

static inline bool is_pointer_in_pool(const mem_pool_t *const pool, const void *const ptr)
{
    return (pool->memory_address.start <= (uintptr_t)ptr
            && (uintptr_t)ptr < pool->memory_address.end);
}

void mem_pool_free(mem_pool_t *const pool, void *block, int count)
{
    if (!pool || !block || !pool->flags.initialized) return;
    
    memory_block_t *mem_block = (memory_block_t *)block;
    
    // If count is 0, retrieve it from the stored block_count
    if (count == 0) {
        count = (int)mem_block->block_count;
    }
    
    if (count <= 0) return;
    
    // Validate the first block is in pool
    if (!is_pointer_in_pool(pool, block)) {
        pool->flags.last_error = MEM_POOL_ERROR_INVALID_BLOCK;
        return;
    }
    
    // Calculate and validate all block addresses before freeing any
    uintptr_t last_block_addr = (uintptr_t)block + (count - 1) * pool->block_size;
    if (!is_pointer_in_pool(pool, (void *)last_block_addr)) {
        pool->flags.last_error = MEM_POOL_ERROR_INVALID_BLOCK;
        return;
    }
    
    // Return all blocks to the free list - add them individually to maintain list integrity
    // We add them in reverse order so the first block ends up at the head
    for (int i = count - 1; i >= 0; --i) {
        memory_block_t *current = (memory_block_t *)((uint8_t *)block + i * pool->block_size);
        
        // Restore the next pointer and add to front of free list
        current->next = pool->memory_free;
        pool->memory_free = current;
    }
    
    pool->free_blocks += count;
    pool->flags.exhausted = 0;
    pool->flags.last_error = MEM_POOL_SUCCESS;
}

void mem_pool_destroy(mem_pool_t *const pool)
{
    if (!pool) return;
    
    pool->memory = NULL;
    pool->memory_free = NULL;
    pool->block_size = 0;
    pool->num_blocks = 0;
    pool->free_blocks = 0;
    pool->total_allocated = 0;
    pool->memory_address.start = 0;
    pool->memory_address.end = 0;
    pool->flags.initialized = 0;
    pool->flags.exhausted = 0;
    pool->flags.last_error = MEM_POOL_ERROR_NOT_INITIALIZED;
}

size_t mem_pool_get_aligned_count(mem_pool_t *mem_pool, size_t count)
{
    if (!mem_pool) return 0;
    return round_up_to_multiple(count, mem_pool->alignment);
}

size_t mem_pool_get_available_bytes(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return pool->free_blocks * pool->block_size;
}

size_t mem_pool_get_used_bytes(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return mem_pool_get_used_blocks(pool) * pool->block_size;
}

size_t mem_pool_get_total_bytes(const mem_pool_t *const pool)
{
    if (!pool) return 0;
    return pool->num_blocks * pool->block_size;
}
