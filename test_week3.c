/* test_week3.c - unit test tuan 3 cho ht_rebuild (toi uu: don tombstone)
 *
 * Giu RIENG voi test_week1_trace.c de bang chung tuan 2 (1 626 101 kiem tra) khong doi.
 * Build: make test3        Chay: ./test_week3   (exit code 0 neu tat ca PASS)
 */
#include "hashtable.h"

#include <stdio.h>
#include <string.h>

static int g_checks = 0, g_fail = 0, g_printed = 0;

#define CHECK_EQ(actual, expected)                                                     \
    do {                                                                               \
        long long _a = (long long)(actual), _e = (long long)(expected);                \
        g_checks++;                                                                    \
        if (_a != _e) {                                                                \
            g_fail++;                                                                  \
            if (g_printed++ < 25)                                                      \
                printf("    FAIL %s:%d: %s = %lld, ky vong %lld\n",                    \
                       __FILE__, __LINE__, #actual, _a, _e);                           \
        }                                                                              \
    } while (0)

static void run(const char *name, void (*fn)(void))
{
    int before = g_fail, checks0 = g_checks;
    fn();
    printf("[%s] %-52s (%d kiem tra)\n", g_fail == before ? "PASS" : "FAIL", name, g_checks - checks0);
}

/* ham bam cua vi du trace tay tuan 1 (m = 7) */
static size_t tr_h1(const void *ctx, ht_key k, size_t m) { (void)ctx; return k % m; }
static size_t tr_h2(const void *ctx, ht_key k, size_t m) { (void)ctx; return 1 + (k % (m - 1)); }
static const ht_hashes TRACE = { tr_h1, tr_h2, NULL };

#define M 7
static const ht_key KEYS[6] = { 10, 22, 31, 4, 15, 28 };

static void make_filled(ht_table *t, ht_strategy s)
{
    CHECK_EQ(ht_init(t, s, M, TRACE), 0);
    for (int i = 0; i < 6; i++) CHECK_EQ(ht_insert(t, KEYS[i], NULL), HT_INSERTED);
}

static void expect_slots(const ht_table *t, const int exp[M])
{
    for (size_t s = 0; s < M; s++) {
        ht_key k = 0;
        ht_slot_state st = ht_slot_get(t, s, &k);
        if (exp[s] == -1)      CHECK_EQ(st, HT_SLOT_EMPTY);
        else if (exp[s] == -2) CHECK_EQ(st, HT_SLOT_DELETED);
        else { CHECK_EQ(st, HT_SLOT_OCCUPIED); CHECK_EQ(k, exp[s]); }
    }
}

/* 1. linear: xoa 31 (tombstone o o 4), dung lai -> khoa 4 ve dung home slot 4 (1 probe) */
static void t_rebuild_linear_trace(void)
{
    ht_table t; make_filled(&t, HT_LINEAR);
    size_t c = 0;
    CHECK_EQ(ht_delete(&t, 31, NULL), 1);
    CHECK_EQ(ht_search(&t, 4, &c), 1); CHECK_EQ(c, 2);          /* truoc: 4 nam o o 5, qua tombstone o 4 */
    const int before[M] = { 28, 22, 15, 10, -2, 4, -1 };
    expect_slots(&t, before);

    size_t rc_cost = 0;
    CHECK_EQ(ht_rebuild(&t, &rc_cost), 0);
    /* chen lai theo thu tu o cu: 28->o0 (1 probe), 22->o1 (1), 15->o1 co 22 ->o2 (2),
     * 10->o3 (1), 4->o4 (1) : tong 6 probe */
    CHECK_EQ(rc_cost, 6);
    const int after[M] = { 28, 22, 15, 10, 4, -1, -1 };
    expect_slots(&t, after);
    CHECK_EQ(t.n, 5); CHECK_EQ(t.n_deleted, 0);
    CHECK_EQ(ht_search(&t, 4, &c), 1);  CHECK_EQ(c, 1);          /* sau: 1 probe (truoc: 2) */
    CHECK_EQ(ht_search(&t, 31, &c), 0); CHECK_EQ(c, 3);          /* khong thay: o3 (10), o4 (4), o5 (EMPTY) */
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* 2. double: xoa 31 roi dung lai; moi khoa con lai van tim thay, bat bien dung */
static void t_rebuild_double_trace(void)
{
    ht_table t; make_filled(&t, HT_DOUBLE);
    CHECK_EQ(ht_delete(&t, 31, NULL), 1);
    CHECK_EQ(t.n_deleted, 1);
    CHECK_EQ(ht_rebuild(&t, NULL), 0);
    CHECK_EQ(t.n, 5); CHECK_EQ(t.n_deleted, 0);
    for (int i = 0; i < 6; i++) CHECK_EQ(ht_search(&t, KEYS[i], NULL), KEYS[i] != 31);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* 3. chaining: khong co tombstone, khong lam gi */
static void t_rebuild_chaining_noop(void)
{
    ht_table t; make_filled(&t, HT_CHAINING);
    size_t cost = 99;
    CHECK_EQ(ht_rebuild(&t, &cost), 0);
    CHECK_EQ(cost, 0);
    CHECK_EQ(t.n, 6);
    for (int i = 0; i < 6; i++) CHECK_EQ(ht_search(&t, KEYS[i], NULL), 1);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* 4. xoa het roi dung lai: khong con khoa, khong con tombstone, moi o EMPTY, chi phi 0 */
static void t_rebuild_all_deleted(void)
{
    ht_strategy ss[2] = { HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 2; i++) {
        ht_table t; make_filled(&t, ss[i]);
        for (int j = 0; j < 6; j++) CHECK_EQ(ht_delete(&t, KEYS[j], NULL), 1);
        CHECK_EQ(t.n, 0); CHECK_EQ(t.n_deleted, 6);
        size_t cost = 99;
        CHECK_EQ(ht_rebuild(&t, &cost), 0);
        CHECK_EQ(cost, 0);
        CHECK_EQ(t.n, 0); CHECK_EQ(t.n_deleted, 0);
        for (size_t s = 0; s < M; s++) CHECK_EQ(ht_slot_get(&t, s, NULL), HT_SLOT_EMPTY);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
}

/* 5. bang day (alpha = 1) co 1 tombstone: dung lai -> con dung 1 o EMPTY, chen duoc 1 khoa moi */
static void t_rebuild_full_with_tombstone(void)
{
    ht_strategy ss[2] = { HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 2; i++) {
        ht_table t;
        CHECK_EQ(ht_init(&t, ss[i], M, TRACE), 0);
        for (ht_key k = 1; k <= M; k++) CHECK_EQ(ht_insert(&t, k * 7, NULL), HT_INSERTED);
        CHECK_EQ(ht_delete(&t, 21, NULL), 1);
        CHECK_EQ(ht_rebuild(&t, NULL), 0);
        CHECK_EQ(t.n, M - 1); CHECK_EQ(t.n_deleted, 0);
        size_t empties = 0;
        for (size_t s = 0; s < M; s++) if (ht_slot_get(&t, s, NULL) == HT_SLOT_EMPTY) empties++;
        CHECK_EQ(empties, 1);
        CHECK_EQ(ht_insert(&t, 21, NULL), HT_INSERTED);
        CHECK_EQ(ht_insert(&t, 77, NULL), HT_FULL);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
}

/* 6. dung lai hai lan lien tiep: cung bo khoa, tombstone van bang 0, bang khong doi cho */
static void t_rebuild_idempotent(void)
{
    ht_table t; make_filled(&t, HT_LINEAR);
    ht_delete(&t, 31, NULL);
    ht_rebuild(&t, NULL);
    int snap1[M], snap2[M];
    for (size_t s = 0; s < M; s++) {
        ht_key k = 0;
        ht_slot_state st = ht_slot_get(&t, s, &k);
        snap1[s] = (st == HT_SLOT_EMPTY) ? -1 : (int)k;
    }
    ht_rebuild(&t, NULL);
    for (size_t s = 0; s < M; s++) {
        ht_key k = 0;
        ht_slot_state st = ht_slot_get(&t, s, &k);
        snap2[s] = (st == HT_SLOT_EMPTY) ? -1 : (int)k;
        CHECK_EQ(snap2[s], snap1[s]);
    }
    CHECK_EQ(t.n_deleted, 0);
    ht_destroy(&t);
}

/* ---- 7. so voi oracle: chen/xoa/tim ngau nhien, xen ke ht_rebuild ---- */
static uint64_t rng;
static uint64_t rnd(void)
{
    rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
    return rng * 2685821657736338717ULL;
}

static void diff_run(ht_strategy s, uint32_t keyspace, uint64_t seed)
{
    const size_t m = 101;
    ht_universal u;
    ht_table t;
    CHECK_EQ(ht_universal_init(&u, seed, keyspace - 1, m), 0);
    CHECK_EQ(ht_init(&t, s, m, ht_universal_hashes(&u)), 0);

    unsigned char present[256] = { 0 };
    size_t cnt = 0;
    rng = (seed + 7) * 0x9E3779B97F4A7C15ULL | 1;

    for (int op = 0; op < 30000; op++) {
        ht_key k = (ht_key)(rnd() % keyspace);
        int r = (int)(rnd() % 100);
        if (r < 40) {
            ht_insert_result got = ht_insert(&t, k, NULL), want;
            if (present[k])                         want = HT_DUPLICATE;
            else if (s != HT_CHAINING && cnt == m)  want = HT_FULL;
            else                                    want = HT_INSERTED;
            CHECK_EQ(got, want);
            if (got == HT_INSERTED) { present[k] = 1; cnt++; }
        } else if (r < 75) {
            int got = ht_delete(&t, k, NULL);
            CHECK_EQ(got, present[k]);
            if (got) { present[k] = 0; cnt--; }
        } else if (r < 97) {
            CHECK_EQ(ht_search(&t, k, NULL), present[k]);
        } else {
            CHECK_EQ(ht_rebuild(&t, NULL), 0);                   /* dung lai ngau nhien */
            CHECK_EQ(t.n_deleted, 0);
            CHECK_EQ(ht_check_invariants(&t), 0);
        }
        CHECK_EQ(t.n, cnt);
        if (op % 500 == 0) CHECK_EQ(ht_check_invariants(&t), 0);
    }
    for (uint32_t k = 0; k < keyspace; k++) CHECK_EQ(ht_search(&t, k, NULL), present[k]);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

static void t_rebuild_differential(void)
{
    const ht_strategy ss[3] = { HT_CHAINING, HT_LINEAR, HT_DOUBLE };
    const uint32_t spaces[3] = { 80, 120, 200 };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            for (uint64_t seed = 1; seed <= 3; seed++)
                diff_run(ss[i], spaces[j], seed);
}

int main(void)
{
    printf("== test_week3: ht_rebuild (don tombstone) ==\n");
    run("1. rebuild linear: trace tuan 1, xoa 31",             t_rebuild_linear_trace);
    run("2. rebuild double: trace tuan 1, xoa 31",             t_rebuild_double_trace);
    run("3. rebuild chaining: khong lam gi",                   t_rebuild_chaining_noop);
    run("4. rebuild khi da xoa het (chi phi 0)",               t_rebuild_all_deleted);
    run("5. rebuild bang day co 1 tombstone",                  t_rebuild_full_with_tombstone);
    run("6. rebuild hai lan lien tiep: bang khong doi",        t_rebuild_idempotent);
    run("7. so voi oracle, xen ke rebuild (27 lan chay)",      t_rebuild_differential);

    printf("\nTong: %d kiem tra, %d loi -> %s\n", g_checks, g_fail, g_fail ? "THAT BAI" : "TAT CA PASS");
    return g_fail ? 1 : 0;
}
