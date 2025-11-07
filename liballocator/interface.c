#include "api.h"
#include "my_memory.h"

void *my_malloc(int size) {
    if (size <= 0) {
        return NULL;
    }
    if (alloc_type == MALLOC_BUDDY) {
        return buddy_malloc(size);
    } else if (alloc_type == MALLOC_SLAB) {
        return slab_malloc(size);
    }
    return NULL;
}

void my_free(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    if (alloc_type == MALLOC_BUDDY) {
        buddy_free(ptr);
    } else if (alloc_type == MALLOC_SLAB) {
        slab_free(ptr);
    }
    return;
}