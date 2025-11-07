#include "api.h"
#include "my_memory.h"

enum malloc_type alloc_type;
void *mem_begin;
int size;
int header_size;
int min_chunk_size;
int no_of_objs_per_slab;
pthread_mutex_t buddy_lock;
int min_buddy_lvl;
int max_buddy_lvl;
void **buddy_free_list;
void *buddy_base; // base of buddy-managed region
pthread_mutex_t slab_lock;
struct slab_descriptor *sdt;

void my_setup(enum malloc_type type, int memory_size, void *start_of_memory,
              int hdr_size, int min_mem_chunk_size, int n_objs_per_slab) {

    // Persist configuration
    alloc_type = type;
    mem_begin = start_of_memory;
    size = memory_size;
    header_size = hdr_size;
    min_chunk_size = min_mem_chunk_size;
    no_of_objs_per_slab = n_objs_per_slab;

    // Sanity checks
    if ((min_chunk_size & (min_chunk_size - 1)) != 0) {
        fprintf(stderr, "Fatal: min_chunk_size must be a power of two.\n");
        exit(1);
    }
    if (min_chunk_size < (int)sizeof(struct free_block)) {
        fprintf(stderr, "Fatal: min_chunk_size must be >= sizeof(free_block).\n");
        exit(1);
    }
    if (header_size < 0 || header_size > size) {
        fprintf(stderr, "Fatal: invalid header_size.\n");
        exit(1);
    }

    // Compute top-level buddy block
    uintptr_t base = (uintptr_t)mem_begin;
    size_t usable_size = (size_t)size;
    size_t top_pow2 = 1ull << (63 - __builtin_clzll(usable_size));
    if (top_pow2 == 0 || top_pow2 > usable_size) {
        fprintf(stderr, "Fatal: failed to compute top_pow2.\n");
        exit(1);
    }

    pthread_mutex_init(&buddy_lock, NULL);

    // Levels and free-lists
    min_buddy_lvl = ceil_log2(min_chunk_size);
    max_buddy_lvl = ceil_log2((int)top_pow2);
    int num_levels = max_buddy_lvl - min_buddy_lvl + 1;

    buddy_free_list = (void**)malloc((size_t)num_levels * sizeof(void*));
    if (!buddy_free_list) {
        fprintf(stderr, "Fatal: Failed to allocate buddy_free_list.\n");
        exit(1);
    }
    for (int i = 0; i < num_levels; i++) buddy_free_list[i] = NULL;

    // Seed the top block
    struct free_block* initial_block = (struct free_block*)base;
    initial_block->next = NULL;
    buddy_free_list[num_levels - 1] = initial_block;

    buddy_base = (void*)base;

    if (alloc_type == MALLOC_SLAB) {
        pthread_mutex_init(&slab_lock, NULL);
        sdt = NULL;
    }
}

void my_cleanup() {
    if (buddy_free_list) {
        free(buddy_free_list);
        buddy_free_list = NULL;
    }
    pthread_mutex_destroy(&buddy_lock);

    if (alloc_type == MALLOC_SLAB) {
        struct slab_descriptor *curr_desc = sdt;
        while (curr_desc) {
            struct slab_descriptor *next_desc = curr_desc->next_descriptor;
            struct slab *curr_slab = curr_desc->slab_list;
            while (curr_slab) {
                struct slab *next_slab = curr_slab->next_slab;
                free(curr_slab);
                curr_slab = next_slab;
            }
            free(curr_desc->bitmap);
            free(curr_desc);
            curr_desc = next_desc;
        }
        sdt = NULL;
        pthread_mutex_destroy(&slab_lock);
    }
}