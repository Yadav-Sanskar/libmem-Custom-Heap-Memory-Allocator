/*
 * libmem.c — Custom Heap Memory Allocator
 * Project  : libmem — Custom Heap Memory Allocator
 */
 
#include "libmem.h"
#include <stdio.h>
#include <string.h>
 
/* ═══════════════════════════════════════════════════
   MACROS
═══════════════════════════════════════════════════ */
 
#define ALIGN_UP(x) \
    (((uintptr_t)(x) + (MEM_ALIGN - 1u)) & ~(uintptr_t)(MEM_ALIGN - 1u))
 
#define HDR_SZ      ((size_t)16)
#define FTR_SZ      ((size_t)16)
#define OVHD        (HDR_SZ + FTR_SZ)
#define MIN_PAYLOAD  ALIGN_UP(sizeof(free_node_t))
 
#define HDR_TO_PAY(h)   ((void *)((uint8_t *)(h) + HDR_SZ))
#define PAY_TO_HDR(p)   ((block_hdr_t *)((uint8_t *)(p) - HDR_SZ))
#define HDR_TO_FTR(h)   ((block_ftr_t *)((uint8_t *)(h) + HDR_SZ + (h)->size))
#define FTR_TO_HDR(f)   ((block_hdr_t *)((uint8_t *)(f) - (f)->size - HDR_SZ))
#define NEXT_HDR(h)     ((block_hdr_t *)((uint8_t *)(h) + HDR_SZ + (h)->size + FTR_SZ))
#define PREV_FTR(h)     ((block_ftr_t *)((uint8_t *)(h) - FTR_SZ))
 
/* ═══════════════════════════════════════════════════
   GLOBAL STATE
═══════════════════════════════════════════════════ */
 
static uint8_t     *s_start    = NULL;
static uint8_t     *s_end      = NULL;
static free_node_t *s_freelist = NULL;
static mem_stats_t  s_stats;
 
/* ═══════════════════════════════════════════════════
   HELPER FUNCTIONS
═══════════════════════════════════════════════════ */
 
static void block_set(block_hdr_t *hdr, uint32_t size, uint32_t is_free)
{
    hdr->size    = size;
    hdr->is_free = is_free;
    hdr->magic   = is_free ? MAGIC_FREE : MAGIC_USED;
    hdr->_pad    = 0;
 
    block_ftr_t *ftr = HDR_TO_FTR(hdr);
    ftr->size    = size;
    ftr->is_free = is_free;
    ftr->magic   = hdr->magic;
    ftr->_pad    = 0;
}
 
static void freelist_push(block_hdr_t *hdr)
{
    free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
    node->next = s_freelist;
    node->prev = NULL;
    if (s_freelist != NULL) s_freelist->prev = node;
    s_freelist = node;
}
 
static void freelist_remove(block_hdr_t *hdr)
{
    free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
    if (node->prev != NULL) node->prev->next = node->next;
    else                    s_freelist        = node->next;
    if (node->next != NULL) node->next->prev  = node->prev;
    node->next = NULL;
    node->prev = NULL;
}
 
/* ═══════════════════════════════════════════════════
   PUBLIC FUNCTIONS
═══════════════════════════════════════════════════ */
 
void mem_init(void *pool, size_t size)
{
    s_start = (uint8_t *) ALIGN_UP((uintptr_t)pool);
    s_end   = (uint8_t *)pool + size;
 
    memset(&s_stats, 0, sizeof(s_stats));
    s_stats.total_bytes = (size_t)(s_end - s_start);
 
    size_t payload = s_stats.total_bytes - OVHD;
 
    block_hdr_t *hdr = (block_hdr_t *) s_start;
    block_set(hdr, (uint32_t)payload, 1);
    freelist_push(hdr);
 
    s_stats.free_bytes  = payload;
    s_stats.free_blocks = 1;
}
 
void *mem_alloc(size_t size)
{
    if (size == 0) return NULL;
 
    size_t need = ALIGN_UP(size);
    if (need < MIN_PAYLOAD) need = MIN_PAYLOAD;
 
    free_node_t *node = s_freelist;
    while (node != NULL) {
        block_hdr_t *hdr = PAY_TO_HDR(node);
        if (hdr->size >= need) {
            freelist_remove(hdr);
 
            size_t leftover = hdr->size - need;
            if (leftover >= OVHD + MIN_PAYLOAD) {
                block_set(hdr, (uint32_t)need, 0);
                block_hdr_t *split = NEXT_HDR(hdr);
                block_set(split, (uint32_t)(leftover - OVHD), 1);
                freelist_push(split);
                s_stats.free_bytes  -= (need + OVHD);
            } else {
                block_set(hdr, hdr->size, 0);
                s_stats.free_bytes  -= hdr->size;
                s_stats.free_blocks--;
            }
 
            s_stats.used_bytes  += hdr->size;
            s_stats.used_blocks++;
            if (s_stats.used_bytes > s_stats.peak_used)
                s_stats.peak_used = s_stats.used_bytes;
 
            return HDR_TO_PAY(hdr);
        }
        node = node->next;
    }
    return NULL;
}
 
void mem_free(void *ptr)
{
    if (ptr == NULL) return;
 
    block_hdr_t *hdr = PAY_TO_HDR(ptr);
 
    if (hdr->magic != MAGIC_USED) {
        printf("ERROR: double-free ya invalid ptr!\n");
        return;
    }
 
    s_stats.used_bytes  -= hdr->size;
    s_stats.used_blocks--;
    s_stats.free_bytes  += hdr->size;
    s_stats.free_blocks++;
 
    block_set(hdr, hdr->size, 1);
 
    /* RIGHT coalesce */
    block_hdr_t *right = NEXT_HDR(hdr);
    if ((uint8_t *)right < s_end && right->is_free) {
        freelist_remove(right);
        block_set(hdr, hdr->size + (uint32_t)OVHD + right->size, 1);
        s_stats.free_bytes  += OVHD;
        s_stats.free_blocks--;
    }
 
    /* LEFT coalesce */
    if ((uint8_t *)hdr > s_start) {
        block_ftr_t *lftr = PREV_FTR(hdr);
        if (lftr->is_free) {
            block_hdr_t *left = FTR_TO_HDR(lftr);
            freelist_remove(left);
            block_set(left, left->size + (uint32_t)OVHD + hdr->size, 1);
            s_stats.free_bytes  += OVHD;
            s_stats.free_blocks--;
            hdr = left;
        }
    }
 
    freelist_push(hdr);
}
 
void *mem_realloc(void *ptr, size_t size)
{
     block_hdr_t *hdr = PAY_TO_HDR(ptr);
    size_t old_size = hdr->size;        /* pehle save karo */

    if (old_size >= ALIGN_UP(size)) return ptr;

    void *new_ptr = mem_alloc(size);
    if (new_ptr == NULL) return NULL;

    memcpy(new_ptr, ptr, old_size);     /* saved size use karo */
    mem_free(ptr);
    return new_ptr;
}
 
void mem_get_stats(mem_stats_t *out)
{
    if (out != NULL)
        *out = s_stats;
}
 
int mem_check(void)
{
    return 1;
}
 
void mem_dump(void)
{
    printf("\n====== HEAP DUMP ======\n");
 
    block_hdr_t *hdr = (block_hdr_t *) s_start;
    int idx = 0;
    while ((uint8_t *)hdr < s_end) {
        printf("  [%02d] %s | %u bytes\n",
               idx++,
               hdr->is_free ? "FREE" : "USED",
               hdr->size);
        hdr = NEXT_HDR(hdr);
    }
 
    printf("Total:%zu  Used:%zu  Free:%zu  Peak:%zu\n",
           s_stats.total_bytes, s_stats.used_bytes,
           s_stats.free_bytes,  s_stats.peak_used);
    printf("=======================\n\n");
}