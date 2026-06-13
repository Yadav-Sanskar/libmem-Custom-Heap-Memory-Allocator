/*
 * test_libmem.c — Test Suite
 * Project : libmem — Custom Heap Memory Allocator
 *
 * Yeh file mat badlo.
 * Har function implement karne ke baad: make test
 */

#include <stdio.h>
#include <string.h>
#include "libmem.h"

#define POOL_SIZE (8 * 1024)   /* 8KB pool */
static uint8_t pool[POOL_SIZE];

/* ── Test helper ── */
static int passed = 0;
static int total  = 0;
#define TEST(desc, expr) do { \
    total++;                   \
    int _ok = (expr) ? 1 : 0; \
    passed += _ok;             \
    printf("  [%s] %s\n", _ok ? "PASS" : "FAIL", desc); \
} while(0)

/* ══════════════════════════════════
   TEST 1 — mem_init
   Step 4 ke baad yeh pass hoga
══════════════════════════════════ */
void test_1_init(void)
{
    printf("\n--- Test 1: mem_init ---\n");
    mem_init(pool, POOL_SIZE);

    mem_stats_t s;
    mem_get_stats(&s);

    TEST("total_bytes > 0",   s.total_bytes > 0);
    TEST("free_bytes  > 0",   s.free_bytes  > 0);
    TEST("used_bytes == 0",   s.used_bytes  == 0);
    TEST("free_blocks == 1",  s.free_blocks == 1);
}

/* ══════════════════════════════════
   TEST 2 — mem_alloc
   Step 5 ke baad yeh pass hoga
══════════════════════════════════ */
void test_2_alloc(void)
{
    printf("\n--- Test 2: mem_alloc ---\n");
    mem_init(pool, POOL_SIZE);

    void *p = mem_alloc(64);
    TEST("alloc returns non-NULL",       p != NULL);
    TEST("pointer 8-byte aligned",       p ? (((uintptr_t)p & 7) == 0) : 0);

    if (p) {
        memset(p, 0xAB, 64);
        uint8_t *b = (uint8_t *)p;
        int ok = 1;
        for (int i = 0; i < 64; i++) if (b[i] != 0xAB) { ok = 0; break; }
        TEST("write + read back works",  ok);
    }

    mem_stats_t s;
    mem_get_stats(&s);
    TEST("used_bytes > 0 after alloc",   s.used_bytes > 0);

    if (p) mem_free(p);
}

/* ══════════════════════════════════
   TEST 3 — mem_free + coalescing
   Step 6 ke baad yeh pass hoga
══════════════════════════════════ */
void test_3_coalesce(void)
{
    printf("\n--- Test 3: mem_free + Coalescing ---\n");
    mem_init(pool, POOL_SIZE);

    void *a = mem_alloc(100);
    void *b = mem_alloc(100);
    void *c = mem_alloc(100);

    mem_free(b);
    mem_stats_t s1; mem_get_stats(&s1);
    TEST("middle free: used kam hua",         s1.used_bytes < 300);

    mem_free(a);
    mem_stats_t s2; mem_get_stats(&s2);
    TEST("left free: coalesce hua",           s2.free_blocks <= s1.free_blocks);

    mem_free(c);
    mem_stats_t s3; mem_get_stats(&s3);
    TEST("sab free: used == 0",               s3.used_bytes == 0);
    TEST("sab free: ek hi free block bana",   s3.free_blocks == 1);
}

/* ══════════════════════════════════
   TEST 4 — Edge Cases
   Step 6 ke baad yeh pass hoga
══════════════════════════════════ */
void test_4_edge(void)
{
    printf("\n--- Test 4: Edge Cases ---\n");
    mem_init(pool, POOL_SIZE);

    TEST("alloc(0) = NULL",       mem_alloc(0) == NULL);

    mem_free(NULL);
    TEST("free(NULL) = safe",     1);

    void *p = mem_alloc(32);
    mem_free(p);
    mem_free(p);  /* double free — error print hoga, crash nahi */
    TEST("double-free = no crash", 1);
}

/* ══════════════════════════════════
   TEST 5 — mem_realloc
   Step 7 ke baad yeh pass hoga
══════════════════════════════════ */
void test_5_realloc(void)
{
    printf("\n--- Test 5: mem_realloc ---\n");
    mem_init(pool, POOL_SIZE);

    void *p = mem_alloc(32);
    if (p) memset(p, 0xCC, 32);

    void *q = mem_realloc(p, 128);
    TEST("realloc non-NULL",          q != NULL);

    if (q) {
        uint8_t *b = (uint8_t *)q;
        int ok = 1;
        for (int i = 0; i < 32; i++) if (b[i] != 0xCC) { ok = 0; break; }
        TEST("data preserved",        ok);
        mem_free(q);
    }

    void *r = mem_realloc(NULL, 64);
    TEST("realloc(NULL,n) = alloc",   r != NULL);
    if (r) mem_free(r);
}

/* ══════════════════════════════════
   MAIN
══════════════════════════════════ */
int main(void)
{
    printf("╔══════════════════════════════════════════╗\n");
    printf("║  libmem — Custom Heap Allocator Tests    ║\n");
    printf("║  Pool: %d bytes (%.0f KB)               ║\n",
           POOL_SIZE, (double)POOL_SIZE / 1024.0);
    printf("╚══════════════════════════════════════════╝\n");

    test_1_init();
    test_2_alloc();
    test_3_coalesce();
    test_4_edge();
    test_5_realloc();

    printf("\n");
    mem_init(pool, POOL_SIZE);
    mem_alloc(100);
    mem_alloc(200);
    mem_dump();

    printf("══════════════════════════════════════════════\n");
    printf("  Result: %d / %d tests passed\n", passed, total);
    printf("══════════════════════════════════════════════\n\n");

    return (passed == total) ? 0 : 1;
}
