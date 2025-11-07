#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <pthread.h>
#include <unistd.h>

#include "api.h"

extern enum malloc_type alloc_type;
extern void *mem_begin;
extern int size;
extern int header_size;
extern int min_chunk_size;
extern int no_of_objs_per_slab;
extern pthread_mutex_t buddy_lock;
extern int min_buddy_lvl;
extern int max_buddy_lvl;
extern void **buddy_free_list;
extern void *buddy_base;           // base of buddy region 
extern pthread_mutex_t slab_lock;
extern struct slab_descriptor *sdt;

struct free_block {
    struct free_block *next;
};

struct slab {
    void *slab_begin;    
    int objects_in_use;   
    struct slab *next_slab; 
};

struct slab_descriptor {
    int object_size;          
    struct slab *slab_list;
    unsigned char *bitmap;
    int size_of_bitmap;
    int totalObjs;
    struct slab_descriptor *next_descriptor;
};

void* get_header_start(void *user_ptr);
void* get_user_ptr(void *header_start);
int get_block_size(void *user_ptr);
void set_block_size(void *header_start, int size);
void* buddy_malloc(int size);
void buddy_free(void *ptr);
int get_buddy_level(int size);
int get_buddy_level_index(int level);
void* get_buddy_address(void *block, int level);
void add_to_free_list(void *block, int level);
void remove_from_free_list(void *block_to_remove, int level);
int round_up_power_of_two(int n);
int ceil_log2(int n);
void* slab_malloc(int size);
void slab_free(void *ptr);
struct slab_descriptor* find_or_create_descriptor(int object_size);
void* find_free_object(struct slab_descriptor *desc);
void set_bitmap_bit(unsigned char *bitmap, int bit_index);
void clear_bitmap_bit(unsigned char *bitmap, int bit_index);
int get_bitmap_bit(unsigned char *bitmap, int bit_index);


int myfunc();
int myfunc2();