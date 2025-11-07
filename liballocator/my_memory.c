#include "my_memory.h"

void* get_header_start(void *user_ptr) {            //To find the start of pointer header
    return (char*)user_ptr - header_size;
}

void* get_user_ptr(void *header_start) {            //To find the start of user data from header ptr
    return (char*)header_start + header_size;
}

int get_block_size(void *user_ptr) {               //block size stored in header of usr ptr
    int *size_ptr = (int*)get_header_start(user_ptr);
    return *size_ptr;
}

void set_block_size(void *header_start, int size_val) {     // setting block size in header
    int *size_ptr = (int*)header_start;
    *size_ptr = size_val;
}

void set_bitmap_bit(unsigned char *bitmap, int bit_index) {
    int byte_index = bit_index / 8;
    int bit_in_byte = bit_index % 8;
    bitmap[byte_index] |= (1 << bit_in_byte);
}

void clear_bitmap_bit(unsigned char *bitmap, int bit_index) {
    int byte_index = bit_index / 8;
    int bit_in_byte = bit_index % 8;
    bitmap[byte_index] &= ~(1 << bit_in_byte);
}

int get_bitmap_bit(unsigned char *bitmap, int bit_index) {
    int byte_index = bit_index / 8;
    int bit_in_byte = bit_index % 8;
    return (bitmap[byte_index] >> bit_in_byte) & 1;
}

int ceil_log2(int n) {              // To compute ceil(log2(n))
    if (n <= 1) return 0;
    double log_val = log2(n);
    if (log_val == (int)log_val) {
        return (int)log_val;
    }
    return (int)log_val + 1;
}

int round_up_power_of_two(int n) {            // Rounds n up to the next power of two
    if (n <= 0) return 0;
    if (n > (1 << 30)) return 0; // to avoid overflow
    if ((n & (n - 1)) == 0) return n;
    int power = 1;
    while (power < n) {
        power <<= 1;
    }
    return power;
}

int get_buddy_level(int sz) {         // Get log2 level 
    return ceil_log2(sz);
}

int get_buddy_level_index(int level) {
    return level - min_buddy_lvl;
}

// To find buddy address of current block
void* get_buddy_address(void *block, int level) {
    uintptr_t base = (uintptr_t)buddy_base;
    uintptr_t block_offset = (uintptr_t)block - base;
    uintptr_t block_size = ((uintptr_t)1) << level;
    
    uintptr_t buddy_offset = block_offset ^ block_size; // differed by xor
    
    return (void*)(base + buddy_offset);
}

void add_to_free_list(void *block, int level) {
    int index = get_buddy_level_index(level);
    if (index < 0 || index > get_buddy_level_index(max_buddy_lvl)) return;

    struct free_block *new_block = (struct free_block*)block;
    struct free_block *current = buddy_free_list[index];
    struct free_block *prev = NULL;

    while (current != NULL && current < new_block) {
        prev = current;
        current = current->next;
    }

    if (prev == NULL) { 
        new_block->next = buddy_free_list[index];
        buddy_free_list[index] = new_block;
    } else {
        prev->next = new_block;
        new_block->next = current;
    }
}

void remove_from_free_list(void *block_to_remove, int level) {
    int index = get_buddy_level_index(level);
    if (index < 0 || index > get_buddy_level_index(max_buddy_lvl)) return;

    struct free_block *current = buddy_free_list[index];
    struct free_block *prev = NULL;
    
    while (current != NULL && current != block_to_remove) {
        prev = current;
        current = current->next;
    }
    if (current == NULL) 
        return; 
    if (prev == NULL) { 
        buddy_free_list[index] = current->next;
    } else {
        prev->next = current->next;
    }
}

// Malloc for buddy allocator
void* buddy_malloc(int req_size) {
    pthread_mutex_lock(&buddy_lock);
    
    int required_size = req_size + header_size; // size+header
    int alloc_size = round_up_power_of_two(required_size);
    if (alloc_size < min_chunk_size) {
        alloc_size = min_chunk_size;
    }
    int alloc_level = get_buddy_level(alloc_size);
    if (alloc_level > max_buddy_lvl) {
        pthread_mutex_unlock(&buddy_lock);
        return NULL;
    }
    int current_level = alloc_level;
    int current_index = get_buddy_level_index(current_level);
    
    while (current_index <= get_buddy_level_index(max_buddy_lvl)) {
        if (buddy_free_list[current_index] != NULL) {
            break;
        }
        current_index++;
        current_level++;
    }
    if (current_level > max_buddy_lvl) {
        pthread_mutex_unlock(&buddy_lock);
        return NULL;
    }
    void *found_block = buddy_free_list[current_index];
    remove_from_free_list(found_block, current_level);
    while (current_level > alloc_level) {
        int lower_level = current_level - 1;
        int lower_size = 1 << lower_level;
        
        void *buddy2 = (char*)found_block + lower_size;
        add_to_free_list(buddy2, lower_level);
        current_level = lower_level;
    }
    set_block_size(found_block, alloc_size);

    void *user_ptr = get_user_ptr(found_block); // will return user ptr
    
    pthread_mutex_unlock(&buddy_lock);
    return user_ptr;
}

// Free for buddy allocator
void buddy_free(void *ptr) {
    if (ptr == NULL) return;
    
    pthread_mutex_lock(&buddy_lock);
    void *header_start = get_header_start(ptr);
    int alloc_size = get_block_size(ptr);
    int current_level = get_buddy_level(alloc_size);
    while (current_level < max_buddy_lvl) {
        void *buddy = get_buddy_address(header_start, current_level);
        bool buddy_is_free = false;
        int current_index = get_buddy_level_index(current_level);
        struct free_block *current = buddy_free_list[current_index];
        while (current != NULL) {
            if (current == buddy) {
                buddy_is_free = true;
                break;
            }
            current = current->next;
        }
        //If buddy is not free
        if (!buddy_is_free) {
            break; 
        }
        remove_from_free_list(buddy, current_level);
        if (buddy < header_start) {
            header_start = buddy;
        }
        current_level++;
    }
    add_to_free_list(header_start, current_level);
    
    pthread_mutex_unlock(&buddy_lock);
}

//Malloc for slab allocator
void* slab_malloc(int req_size) {
    pthread_mutex_lock(&slab_lock);
    int object_size = req_size + header_size;
    struct slab_descriptor *desc = find_or_create_descriptor(object_size);
    if (desc == NULL) {
        pthread_mutex_unlock(&slab_lock);
        return NULL;
    }
    void *user_ptr = find_free_object(desc);
    if (user_ptr) {
        set_block_size(get_header_start(user_ptr), object_size);
    }
    pthread_mutex_unlock(&slab_lock);
    return user_ptr;
}

//Free for slab allocator
void slab_free(void *ptr) {
    if (ptr == NULL) return;
        
    pthread_mutex_lock(&slab_lock);
    void *obj_header = get_header_start(ptr);
    int object_size = get_block_size(ptr);
    struct slab_descriptor *desc = sdt;
    while(desc && desc->object_size != object_size) {
        desc = desc->next_descriptor;
    }
    if (desc == NULL) {
        pthread_mutex_unlock(&slab_lock); 
        return; 
    }
    struct slab *slab_meta = desc->slab_list;
    struct slab *prev_slab = NULL;
    int slab_index = 0;
    int bit_index = -1;
    
    while (slab_meta) {
        void *slab_block_start = slab_meta->slab_begin;
        void *slab_data_start = slab_block_start;
        void *slab_data_end = (char*)slab_data_start + (no_of_objs_per_slab * object_size);

        if (ptr >= (void*)((char*)slab_data_start + header_size) && ptr < slab_data_end) {
            ptrdiff_t offset = (char*)obj_header - (char*)slab_data_start;
            int obj_index = (int)(offset / object_size);

            bit_index = (slab_index * no_of_objs_per_slab) + obj_index;
            clear_bitmap_bit(desc->bitmap, bit_index);
            slab_meta->objects_in_use--;
            if (slab_meta->objects_in_use == 0) {
                if (slab_meta->next_slab == NULL) {
                    if (prev_slab) prev_slab->next_slab = NULL; else desc->slab_list = NULL;
                    // Freeing the slab memory back to buddy
                    buddy_free(slab_meta->slab_begin);
                    free(slab_meta);
                    // Dropping last slab bits
                    int old_total = desc->totalObjs;
                    if (old_total >= no_of_objs_per_slab) {
                        desc->totalObjs = old_total - no_of_objs_per_slab;
                        int new_bitmap_size = (int)ceil((double)desc->totalObjs / 8.0);
                        desc->bitmap = (unsigned char*)realloc(desc->bitmap, new_bitmap_size);
                        desc->size_of_bitmap = new_bitmap_size;
                    } else {
                        free(desc->bitmap);
                        desc->bitmap = NULL;
                        desc->size_of_bitmap = 0;
                        desc->totalObjs = 0;
                    }
                }
            }
            
            break; 
        }
        prev_slab = slab_meta;
        slab_meta = slab_meta->next_slab;
        slab_index++;
    }
    
    pthread_mutex_unlock(&slab_lock);
}

struct slab_descriptor* find_or_create_descriptor(int object_size) {
    struct slab_descriptor *current = sdt;
    while (current) {
        if (current->object_size == object_size) {
            return current;
        }
        current = current->next_descriptor;
    }
    struct slab_descriptor *new_desc;
    new_desc = (struct slab_descriptor*)malloc(sizeof(struct slab_descriptor));
    if (new_desc == NULL) {
        return NULL;
    }
    //Initializing new descriptor
    new_desc->object_size = object_size;
    new_desc->slab_list = NULL;
    new_desc->bitmap = NULL;      
    new_desc->size_of_bitmap = 0;
    new_desc->totalObjs = 0;
    new_desc->next_descriptor = sdt;
    sdt = new_desc;
    return new_desc;
}

void* find_free_object(struct slab_descriptor *desc) {
    for (int i = 0; i < desc->totalObjs; i++) {
        if (get_bitmap_bit(desc->bitmap, i) == 0) {
            set_bitmap_bit(desc->bitmap, i);
            int slab_index = i / no_of_objs_per_slab;
            int obj_index_in_slab = i % no_of_objs_per_slab;
            
            struct slab *target_slab = desc->slab_list;
            for (int s = 0; s < slab_index; s++) {
                target_slab = target_slab->next_slab;
            }
            target_slab->objects_in_use++;
            void *slab_data_start = target_slab->slab_begin;
            void *obj_header_start = (char*)slab_data_start + (obj_index_in_slab * desc->object_size);
            
            return get_user_ptr(obj_header_start);
        }
    }
    int slab_data_size = desc->object_size * no_of_objs_per_slab;
    int buddy_req_size = slab_data_size;
    void *new_slab_block = buddy_malloc(buddy_req_size);
    if (new_slab_block == NULL) {
        return NULL; 
    }
    
    struct slab *new_slab_meta = (struct slab*)malloc(sizeof(struct slab));
    if (new_slab_meta == NULL) {
        buddy_free(new_slab_block);
        return NULL;
    }
    new_slab_meta->slab_begin = new_slab_block;
    new_slab_meta->objects_in_use = 0;
    new_slab_meta->next_slab = NULL;

    if (desc->slab_list == NULL) {
        desc->slab_list = new_slab_meta;
    } else {
        struct slab *tail = desc->slab_list;
        while (tail->next_slab) {
            tail = tail->next_slab;
        }
        tail->next_slab = new_slab_meta;
    }

    int old_total_objects = desc->totalObjs;
    int old_bitmap_size = desc->size_of_bitmap;
    
    desc->totalObjs += no_of_objs_per_slab;
    desc->size_of_bitmap = (int)ceil((double)desc->totalObjs / 8.0);
    
    desc->bitmap = (unsigned char*)realloc(desc->bitmap, desc->size_of_bitmap);
    if (desc->bitmap == NULL) {
        fprintf(stderr, "Fatal: realloc failed for bitmap.\n");
        exit(1);
    }
    memset(desc->bitmap + old_bitmap_size, 0, desc->size_of_bitmap - old_bitmap_size);

    int bit_index = old_total_objects;
    set_bitmap_bit(desc->bitmap, bit_index);
    new_slab_meta->objects_in_use = 1;

    void *slab_data_start = new_slab_block;
    void *obj_header_start = slab_data_start; 
    return get_user_ptr(obj_header_start);
}

int myfunc() {
    return 0;
}

int myfunc2() {
    return 0;
}
