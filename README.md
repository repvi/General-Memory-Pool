# Memory Pool Allocator

A lightweight, fixed-size block memory pool allocator for embedded systems, inspired by Linux's `kmalloc` and similar kernel memory allocation functions.

## Purpose

This memory pool allocator provides fast, deterministic O(1) memory allocation and deallocation for resource-constrained environments like microcontrollers (ESP32, STM32, etc.). Unlike standard `malloc`, it eliminates heap fragmentation and provides predictable performance characteristics critical for real-time systems.

## Inspiration

The design is inspired by Linux kernel memory allocation functions such as:
- **`kmalloc`** - General purpose kernel memory allocator with size-based allocation
- **`kfree`** - Kernel memory deallocation
- **Slab allocator** - Fixed-size object caching for efficient allocation

Like these kernel allocators, this implementation focuses on:
- Zero-overhead metadata storage (reuses block space)
- Alignment guarantees for hardware requirements
- Fast allocation/deallocation without system calls
- Fragmentation-free memory management

## Features

- **O(1) Allocation & Deallocation** - Constant-time operations using free list
- **Zero Overhead** - No additional memory used for metadata; reuses union space
- **Configurable Alignment** - Support for 8, 16, 32, 64, and 128-byte alignment via enum
- **Automatic Block Tracking** - Allocations remember their size; can free with `count=0`
- **Memory Statistics** - Track available, used, and total bytes in real-time
- **Fragmentation-Free** - Fixed-size blocks prevent memory fragmentation
- **Type-Safe API** - Enum-based alignment prevents invalid values at compile-time

## Building

### Using PowerShell Script (Windows)
```powershell
# Build all executables
.\build.ps1

# Build and run tests
.\build.ps1 -Target test

# Build and run alignment demo
.\build.ps1 -Target demo

# Clean build artifacts
.\build.ps1 -Target clean
```

### Using CMake
```bash
mkdir build && cd build
cmake .. -G "MinGW Makefiles"  # Windows with MinGW
cmake ..                        # Linux/macOS
cmake --build .
```

### Using Make
```bash
make all      # Build everything
make test     # Build and run tests
make demo     # Build and run demo
make clean    # Clean artifacts
```

### Manual Compilation
```bash
gcc -Wall -Wextra -std=c11 -o mempool_test main.c mem_pool.c genlist.c -I.
```

## Usage

### Basic Example

```c
#include "mem_pool.h"

// Create a 1KB pool with 16-byte alignment
char buffer[1024];
mem_pool_t pool;
mem_pool_init(&pool, buffer, sizeof(buffer), MEM_POOL_ALIGN_16);

// Allocate memory (automatically rounds up to alignment)
void *ptr1 = mem_pool_alloc(&pool, 30);  // Allocates 32 bytes (2 blocks)
void *ptr2 = mem_pool_alloc(&pool, 64);  // Allocates 64 bytes (4 blocks)

// Free memory (can specify block count or use 0 for automatic)
mem_pool_free(&pool, ptr1, 0);  // Automatically knows it's 2 blocks
mem_pool_free(&pool, ptr2, 4);  // Explicitly specify 4 blocks

// Check memory status
size_t available = mem_pool_get_available_bytes(&pool);
size_t used = mem_pool_get_used_bytes(&pool);
```

### Alignment Options

```c
// Choose alignment based on your hardware requirements
mem_pool_init(&pool, buffer, size, MEM_POOL_ALIGN_8);    // 8-byte (default)
mem_pool_init(&pool, buffer, size, MEM_POOL_ALIGN_16);   // 16-byte (SIMD)
mem_pool_init(&pool, buffer, size, MEM_POOL_ALIGN_32);   // 32-byte (cache line)
mem_pool_init(&pool, buffer, size, MEM_POOL_ALIGN_64);   // 64-byte (cache line)
mem_pool_init(&pool, buffer, size, MEM_POOL_ALIGN_128);  // 128-byte (page)
```

## API Reference

### Initialization

```c
void mem_pool_init(mem_pool_t *pool, void *buffer, size_t size, mem_pool_alignment_t alignment);
```
Initialize a memory pool with the specified alignment (8, 16, 32, 64, or 128 bytes).

### Allocation

```c
void *mem_pool_alloc(mem_pool_t *pool, size_t size);
```
Allocate memory from the pool. Automatically rounds up to the nearest block boundary and stores the block count for later automatic freeing.

**Returns:** Pointer to allocated memory, or `NULL` if insufficient space.

### Deallocation

```c
void mem_pool_free(mem_pool_t *pool, void *ptr, size_t count);
```
Free previously allocated memory back to the pool.

- **`count > 0`**: Explicitly specify number of blocks to free
- **`count = 0`**: Automatically retrieve block count from allocation metadata

### Memory Tracking

```c
size_t mem_pool_get_available_bytes(const mem_pool_t *pool);
size_t mem_pool_get_used_bytes(const mem_pool_t *pool);
size_t mem_pool_get_total_bytes(const mem_pool_t *pool);
```
Query current memory pool statistics.

### Reset

```c
void mem_pool_reset(mem_pool_t *pool);
```
Reset the pool to its initial state, marking all memory as available.

## Testing

The project includes a comprehensive test suite with 22 assertions covering:

- ✅ Basic allocation and deallocation
- ✅ Zero-overhead metadata verification
- ✅ Mixed size allocations
- ✅ Alignment behavior (8, 16, 32, 64, 128 byte)
- ✅ Rapid allocation cycles (10,000+ operations)
- ✅ Pool exhaustion handling
- ✅ Memory integrity and leak detection

Run tests with:
```bash
.\mempool_test.exe           # Windows
./mempool_test               # Linux/macOS
```

## Implementation Details

### Zero-Overhead Design

The allocator uses a clever union-based approach to store metadata without additional memory:

```c
typedef union memory_block {
    union memory_block *next;  // When free: points to next free block
    size_t block_count;         // When allocated: stores number of blocks
} memory_block_t;
```

When a block is free, it stores a pointer to the next free block. When allocated, the same space stores the allocation size, enabling automatic deallocation with `mem_pool_free(pool, ptr, 0)`.

### Minimum Alignment

The allocator enforces a minimum alignment of 8 bytes to ensure the union fits within each block. This guarantees proper storage of both the `next` pointer and `block_count` on both 32-bit and 64-bit systems.

## Use Cases

- **Embedded Systems** - Microcontrollers with limited RAM (ESP32, STM32, ARM Cortex-M)
- **Real-Time Systems** - Applications requiring deterministic memory allocation times
- **Game Engines** - Frame-based allocators with predictable performance
- **Network Protocols** - Packet buffer management
- **Audio/Video Processing** - Fixed-size buffer pools for streaming

## License

This project is open source and available for use in embedded systems and other applications.

## Author

Created for embedded systems development with inspiration from Linux kernel memory management.
