#ifndef LIBMEM_H
#define LIBMEM_H

/*
 * libmem.h — Custom Heap Memory Allocator
 * Project : libmem — Custom Heap Memory Allocator
 *
 * Yeh file mat badlo — sirf libmem.c mein kaam karo
 */

#include <stddef.h>   /* size_t  */
#include <stdint.h>   /* uint8_t, uint32_t */

/* ─────────────────────────────────────────────
   CONSTANTS
───────────────────────────────────────────── */

#define MEM_ALIGN   8u             /* har pointer 8-byte aligned hoga */
#define MAGIC_FREE  0xDEADBEEFu   /* free block ki pehchaan           */
#define MAGIC_USED  0xCAFEBABEu   /* used block ki pehchaan           */

/* ─────────────────────────────────────────────
   BLOCK STRUCTURE

   Memory mein har block aisa dikhta hai:

   +──────────────+ ← header (16 bytes)
   |   HEADER     |   size | is_free | magic | _pad
   +──────────────+
   |   PAYLOAD    | ← yeh user ko milta hai (mem_alloc ka result)
   |              |   agar free hai: free_node next/prev yahan hote hain
   +──────────────+
   |   FOOTER     | ← footer (16 bytes) — header ki copy
   +──────────────+

───────────────────────────────────────────── */

typedef struct {
    uint32_t size;      /* payload ka size (bytes mein)  */
    uint32_t is_free;   /* 1 = free hai, 0 = use mein   */
    uint32_t magic;     /* MAGIC_FREE ya MAGIC_USED      */
    uint32_t _pad;      /* 16 bytes total ke liye        */
} block_hdr_t;

typedef block_hdr_t block_ftr_t;   /* footer = header jaisa hi */

/* Free block ke payload area mein yeh store hoti hai */
typedef struct free_node {
    struct free_node *next;   /* agli free block  */
    struct free_node *prev;   /* pichli free block */
} free_node_t;

/* ─────────────────────────────────────────────
   STATS
───────────────────────────────────────────── */

typedef struct {
    size_t total_bytes;   /* pool ka total size      */
    size_t used_bytes;    /* abhi kitna allocate hai */
    size_t free_bytes;    /* abhi kitna free hai     */
    size_t free_blocks;   /* free blocks ki count    */
    size_t used_blocks;   /* used blocks ki count    */
    size_t peak_used;     /* max used kabhi bhi      */
} mem_stats_t;

/* ─────────────────────────────────────────────
   PUBLIC API — libmem.c mein implement karo
───────────────────────────────────────────── */

void  mem_init    (void *pool, size_t size);  /* pool setup karo      */
void *mem_alloc   (size_t size);              /* memory lo            */
void  mem_free    (void *ptr);                /* memory wapas do      */
void *mem_realloc (void *ptr, size_t size);   /* resize karo          */
void  mem_dump    (void);                     /* heap print karo      */
void  mem_get_stats(mem_stats_t *out);        /* stats nikalo         */
int   mem_check   (void);                     /* 1=healthy, 0=corrupt */

#endif /* LIBMEM_H */
