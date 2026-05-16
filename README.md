# CMPSC 473 — Buddy Memory Allocator

A **buddy system dynamic memory allocator** implemented in C for **PSU CMPSC 473 (Operating Systems) — Fall 2025, Project 2**.

The allocator manages a fixed heap using power-of-two block splitting and coalescing, with a bitmap to track allocated blocks and explicit free lists per size level.

## How the Buddy System Works

1. **Allocation:** Round the requested size up to the nearest power of two. Find a free block at that level; if none, split a larger block recursively.
2. **Deallocation:** Free the block, then check if its **buddy** (the mirror block at the same level) is also free. If so, coalesce them into a larger block and repeat up the levels.
3. **Buddy Address:** `buddy = block_address XOR block_size` — enables O(1) buddy lookup.

## Key Data Structures

| Structure | Purpose |
|-----------|---------|
| Free lists (per level) | Singly linked list of free blocks at each power-of-two size |
| Bitmap | Tracks which blocks are currently allocated |
| Block header | Stores block size before the user-accessible region |

## Repository Structure

```
.
├── main.c                        # Entry point — drives alloc/free from input file
├── Makefile
├── Report.pdf                    # Project write-up
├── liballocator/
│   ├── my_memory.c / .h          # Core buddy allocator implementation
│   ├── interface.c               # Public malloc/free API bridge
│   ├── init.c                    # Heap initialization and configuration
│   └── api.h                     # Allocator API definition
├── sample_input/                 # 12 test input files
└── sample_output/                # Expected outputs per allocation strategy
```

## Build & Run

```bash
make

# Usage: ./main <strategy> <input_file>
#   Strategy 0 = first-fit buddy
#   Strategy 1 = best-fit buddy

./main 0 sample_input/input_1
./main 1 sample_input/input_5
```

## Input Format

```
ALLOC <size>
FREE <ptr_index>
```

## Implementation Highlights

- `get_buddy_address()` — XOR-based O(1) buddy calculation
- `ceil_log2()` / `round_up_power_of_two()` — efficient size normalization
- `set_bitmap_bit()` / `clear_bitmap_bit()` — byte-level bitmap manipulation
- Coalescing loop merges free buddies up through all levels

## Report

Full design document and performance analysis: [`Report.pdf`](Report.pdf)
