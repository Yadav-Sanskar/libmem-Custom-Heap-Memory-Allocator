/*
 * libmem.c — Custom Heap Memory Allocator (Implementation)
 * Project  : libmem — Custom Heap Memory Allocator
 *
 * SIRF YAHI FILE MEIN KAAM KARO
 *
 * Is order mein implement karo:
 *   1. block_set()
 *   2. freelist_push()
 *   3. freelist_remove()
 *   4. mem_init()        → make test → Test 1 pass hona chahiye
 *   5. mem_alloc()       → make test → Test 2 pass hona chahiye
 *   6. mem_free()        → make test → Test 3 pass hona chahiye
 *   7. mem_realloc()     → make test → Test 4+5 pass hone chahiye
 *   8. mem_check()
 *   9. mem_dump()
 */

#include "libmem.h"
#include <stdio.h>    /* printf  */
#include <string.h>   /* memcpy, memset */

/* ═══════════════════════════════════════════════════════
   PART 1 — MACROS
   Yeh pointer arithmetic shortcuts hain — mat badlo

   Example:
     ALIGN_UP(13) = 16   (8 ka agla multiple)
     ALIGN_UP(8)  = 8    (already aligned)
     ALIGN_UP(1)  = 8
═══════════════════════════════════════════════════════ */

#define ALIGN_UP(x) \
    (((uintptr_t)(x) + (MEM_ALIGN - 1u)) & ~(uintptr_t)(MEM_ALIGN - 1u))

#define HDR_SZ      ((size_t)16)          /* header size — fixed      */
#define FTR_SZ      ((size_t)16)          /* footer size — fixed      */
#define OVHD        (HDR_SZ + FTR_SZ)    /* ek block ka overhead     */
#define MIN_PAYLOAD  ALIGN_UP(sizeof(free_node_t))

/* Header → Payload */
#define HDR_TO_PAY(h)   ((void *)((uint8_t *)(h) + HDR_SZ))

/* Payload → Header */
#define PAY_TO_HDR(p)   ((block_hdr_t *)((uint8_t *)(p) - HDR_SZ))

/* Header → Footer */
#define HDR_TO_FTR(h)   ((block_ftr_t *)((uint8_t *)(h) + HDR_SZ + (h)->size))

/* Footer → Header */
#define FTR_TO_HDR(f)   ((block_hdr_t *)((uint8_t *)(f) - (f)->size - HDR_SZ))

/* Agle block ka header */
#define NEXT_HDR(h)     ((block_hdr_t *)((uint8_t *)(h) + HDR_SZ + (h)->size + FTR_SZ))

/* Pichle block ka footer */
#define PREV_FTR(h)     ((block_ftr_t *)((uint8_t *)(h) - FTR_SZ))

/* ═══════════════════════════════════════════════════════
   PART 2 — GLOBAL STATE
   Poore program mein sirf ek baar exist karte hain
═══════════════════════════════════════════════════════ */

static uint8_t     *s_start    = NULL;  /* pool ka pehla byte  */
static uint8_t     *s_end      = NULL;  /* pool ka aakhri byte */
static free_node_t *s_freelist = NULL;  /* free blocks ki list */
static mem_stats_t  s_stats;           /* live statistics      */

/* ═══════════════════════════════════════════════════════
   PART 3 — HELPER FUNCTIONS (private — sirf is file mein)
═══════════════════════════════════════════════════════ */

/*
 * block_set()
 * ───────────
 * Kisi bhi block ka HEADER aur FOOTER set karo.
 *
 * Karna kya hai:
 *   hdr->size    = size;
 *   hdr->is_free = is_free;
 *   hdr->magic   = is_free ? MAGIC_FREE : MAGIC_USED;
 *   hdr->_pad    = 0;
 *
 *   phir HDR_TO_FTR(hdr) se footer nikalo
 *   aur footer mein bhi same values bharo
 */
static void block_set(block_hdr_t *hdr, uint32_t size, uint32_t is_free)
{
    /* Header set karo */
    hdr->size    = size;
    hdr->is_free = is_free;
    hdr->magic   = is_free ? MAGIC_FREE : MAGIC_USED;
    hdr->_pad    = 0;

    /* Footer nikalo aur same set karo */
    block_ftr_t *ftr = HDR_TO_FTR(hdr);
    ftr->size    = size;
    ftr->is_free = is_free;
    ftr->magic   = hdr->magic;
    ftr->_pad    = 0;
}

/* ─────────────────────────────────────────────────── */

/*
 * freelist_push()
 * ───────────────
 * Free block ko list ke AAGE daalo.
 *
 * Karna kya hai:
 *   free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
 *   node->next = s_freelist;
 *   node->prev = NULL;
 *   agar s_freelist != NULL: s_freelist->prev = node;
 *   s_freelist = node;
 */
static void freelist_push(block_hdr_t *hdr)
{
    free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
    node->next = s_freelist;
    node->prev = NULL;
    if (s_freelist != NULL) s_freelist->prev = node;
    s_freelist = node;
}

/* ─────────────────────────────────────────────────── */

/*
 * freelist_remove()
 * ─────────────────
 * Kisi bhi position se block ko list se nikalo.
 *
 * Karna kya hai:
 *   free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
 *   agar node->prev != NULL: node->prev->next = node->next;
 *   warna (head tha): s_freelist = node->next;
 *   agar node->next != NULL: node->next->prev = node->prev;
 *   node->next = NULL;
 *   node->prev = NULL;
 */
static void freelist_remove(block_hdr_t *hdr)
{
    free_node_t *node = (free_node_t *) HDR_TO_PAY(hdr);
    if (node->prev != NULL) node->prev->next = node->next;
    else                    s_freelist        = node->next;
    if (node->next != NULL) node->next->prev  = node->prev;
    node->next = NULL;
    node->prev = NULL;
}

/* ═══════════════════════════════════════════════════════
   PART 4 — PUBLIC FUNCTIONS
   Ek ek karke implement karo
═══════════════════════════════════════════════════════ */

/*
 * mem_init()
 * ──────────
 * Pool setup karo — ek baar call hoti hai.
 *
 * Karna kya hai:
 *   s_start = (uint8_t *) ALIGN_UP(pool);
 *   s_end   = (uint8_t *)pool + size;
 *   memset(&s_stats, 0, sizeof(s_stats));
 *   s_stats.total_bytes = s_end - s_start;
 *
 *   size_t payload = s_stats.total_bytes - OVHD;
 *   block_hdr_t *hdr = (block_hdr_t *) s_start;
 *   block_set(hdr, (uint32_t)payload, 1);
 *   freelist_push(hdr);
 *
 *   s_stats.free_bytes  = payload;
 *   s_stats.free_blocks = 1;
 */
void mem_init(void *pool, size_t size)
{
    /* TODO — Step 4 */

    (void)pool;
    (void)size;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_alloc()
 * ───────────
 * Pool se memory do — malloc ki tarah.
 *
 * Karna kya hai:
 *   1. size == 0 → return NULL
 *   2. need = ALIGN_UP(size); agar need < MIN_PAYLOAD: need = MIN_PAYLOAD
 *   3. free list walk karo:
 *      free_node_t *node = s_freelist;
 *      while(node != NULL) {
 *          block_hdr_t *hdr = PAY_TO_HDR(node);
 *          agar hdr->size >= need:
 *            freelist_remove(hdr);
 *            SPLIT check: agar (hdr->size - need) >= (OVHD + MIN_PAYLOAD):
 *              block_hdr_t *split = NEXT_HDR(hdr) — baad wala block
 *                                   lekin pehle block_set(hdr, need, 0)
 *              block_set(split, leftover - OVHD, 1);
 *              freelist_push(split);
 *              stats update karo
 *            warna:
 *              block_set(hdr, hdr->size, 0);
 *              stats update karo
 *            return HDR_TO_PAY(hdr);
 *          node = node->next;
 *      }
 *   4. return NULL (pool full)
 */
void *mem_alloc(size_t size)
{
    /* TODO — Step 5 */

    (void)size;
    return NULL;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_free()
 * ──────────
 * Memory wapas do + coalescing karo.
 *
 * Karna kya hai:
 *   1. ptr == NULL → return
 *   2. hdr = PAY_TO_HDR(ptr)
 *   3. agar hdr->magic != MAGIC_USED:
 *        printf("ERROR: double-free ya invalid ptr!\n"); return;
 *   4. stats update karo
 *   5. block_set(hdr, hdr->size, 1);
 *
 *   — COALESCING —
 *   6. RIGHT check:
 *      block_hdr_t *right = NEXT_HDR(hdr);
 *      agar (uint8_t*)right < s_end && right->is_free:
 *        freelist_remove(right);
 *        block_set(hdr, hdr->size + OVHD + right->size, 1);
 *        stats: free_bytes += OVHD; free_blocks--;
 *
 *   7. LEFT check:
 *      agar (uint8_t*)hdr > s_start:
 *        block_ftr_t *lftr = PREV_FTR(hdr);
 *        agar lftr->is_free:
 *          block_hdr_t *left = FTR_TO_HDR(lftr);
 *          freelist_remove(left);
 *          block_set(left, left->size + OVHD + hdr->size, 1);
 *          stats: free_bytes += OVHD; free_blocks--;
 *          hdr = left;
 *
 *   8. freelist_push(hdr);
 */
void mem_free(void *ptr)
{
    /* TODO — Step 6 */

    (void)ptr;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_realloc()
 * ─────────────
 * Block resize karo.
 *
 * Karna kya hai:
 *   1. ptr == NULL  → return mem_alloc(size)
 *   2. size == 0    → mem_free(ptr); return NULL
 *   3. hdr = PAY_TO_HDR(ptr)
 *   4. agar hdr->size >= ALIGN_UP(size) → return ptr (already fits)
 *   5. void *new_ptr = mem_alloc(size);
 *   6. agar new_ptr == NULL → return NULL
 *   7. memcpy(new_ptr, ptr, hdr->size);
 *   8. mem_free(ptr);
 *   9. return new_ptr;
 */
void *mem_realloc(void *ptr, size_t size)
{
    /* TODO — Step 7 */

    (void)ptr;
    (void)size;
    return NULL;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_get_stats()
 * ───────────────
 * Karna kya hai:
 *   agar out != NULL: *out = s_stats;
 */
void mem_get_stats(mem_stats_t *out)
{
    /* TODO — Step 8 */

    (void)out;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_check()
 * ───────────
 * Heap corrupt hai? 1=theek, 0=kharab
 *
 * Karna kya hai:
 *   block_hdr_t *hdr = (block_hdr_t *) s_start;
 *   while((uint8_t*)hdr < s_end) {
 *       agar magic galat hai → printf error → return 0
 *       agar footer->size != hdr->size → printf error → return 0
 *       hdr = NEXT_HDR(hdr);
 *   }
 *   return 1;
 */
int mem_check(void)
{
    /* TODO — Step 9 */

    return 1;
}

/* ─────────────────────────────────────────────────── */

/*
 * mem_dump()
 * ──────────
 * Poora heap print karo — debugging ke liye.
 *
 * Karna kya hai:
 *   har block ke liye print karo:
 *     [index] address | size bytes | FREE/USED
 *   end mein stats print karo
 */
void mem_dump(void)
{
    printf("\n====== HEAP DUMP ======\n");

    /* TODO — Step 10 */

    printf("Total:%zu  Used:%zu  Free:%zu  Peak:%zu\n",
           s_stats.total_bytes, s_stats.used_bytes,
           s_stats.free_bytes,  s_stats.peak_used);
    printf("=======================\n\n");
}
