/* test_week1_trace.c - unit test tuan 2
 *
 * Muc 1-5 : TAI HIEN dung ket qua trace tay tuan 1 (m = 7, khoa 10,22,31,4,15,28,
 *           h1 = k mod 7, h2 = 1 + (k mod 6)) tren thu vien that (hashtable.c).
 * Muc 6-7 : tombstone (xoa dung vs xoa sai).
 * Muc 8-11: edge case (rong, 1 phan tu, trung khoa, day bang) + adversarial.
 * Muc 12-13: ho universal + so sanh ngau nhien voi oracle doc lap.
 *
 * Build: make test        Chay: ./test_trace   (exit code 0 neu tat ca PASS)
 */
#include "hashtable.h"

#include <stdio.h>
#include <string.h>

/* ------------------------------ mini framework ------------------------------ */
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
    printf("[%s] %-46s (%d kiem tra)\n", g_fail == before ? "PASS" : "FAIL", name, g_checks - checks0);
}

/* ------------------------- ham bam cua vi du trace tay ----------------------- */
static size_t tr_h1(const void *ctx, ht_key k, size_t m) { (void)ctx; return k % m; }
static size_t tr_h2(const void *ctx, ht_key k, size_t m) { (void)ctx; return 1 + (k % (m - 1)); }
static const ht_hashes TRACE = { tr_h1, tr_h2, NULL };

#define M 7
static const ht_key KEYS[6] = { 10, 22, 31, 4, 15, 28 };

static void make(ht_table *t, ht_strategy s, size_t m)
{
    int rc = ht_init(t, s, m, TRACE);
    CHECK_EQ(rc, 0);
}

static size_t insert_trace(ht_table *t, size_t costs[6])
{
    size_t tot = 0;
    for (int i = 0; i < 6; i++) {
        CHECK_EQ(ht_insert(t, KEYS[i], &costs[i]), HT_INSERTED);
        tot += costs[i];
    }
    return tot;
}

/* exp[s] = khoa, hoac -1 = EMPTY, -2 = DELETED */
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

static void expect_bucket(const ht_table *t, size_t b, const ht_key *exp, size_t len)
{
    ht_key got[16];
    CHECK_EQ(ht_bucket_keys(t, b, got, 16), len);
    for (size_t i = 0; i < len; i++) CHECK_EQ(got[i], exp[i]);
}

/* tong cost cua unsuccessful search tren 7 khoa 700+r (home = r, khong co trong bang) */
static size_t unsuccessful_total(const ht_table *t, size_t per[M])
{
    size_t tot = 0;
    for (size_t r = 0; r < M; r++) {
        size_t c = 0;
        CHECK_EQ(ht_search(t, (ht_key)(700 + r), &c), 0);
        if (per) per[r] = c;
        tot += c;
    }
    return tot;
}

/* ================================ 1. chaining ================================ */
static void t_chaining_trace(void)
{
    ht_table t; make(&t, HT_CHAINING, M);
    size_t ins[6]; insert_trace(&t, ins);

    /* b0:[28] b1:[15->22] b2:[] b3:[31->10] b4:[4] b5:[] b6:[] */
    expect_bucket(&t, 0, (ht_key[]){28}, 1);
    expect_bucket(&t, 1, (ht_key[]){15, 22}, 2);
    expect_bucket(&t, 2, NULL, 0);
    expect_bucket(&t, 3, (ht_key[]){31, 10}, 2);
    expect_bucket(&t, 4, (ht_key[]){4}, 1);
    expect_bucket(&t, 5, NULL, 0);
    expect_bucket(&t, 6, NULL, 0);

    /* chi phi chen = so so sanh khi kiem tra trung (chuoi rong -> 0) */
    const size_t ins_exp[6] = { 0, 0, 1, 0, 1, 0 };
    for (int i = 0; i < 6; i++) CHECK_EQ(ins[i], ins_exp[i]);

    /* tim thay: 10->2, 22->2, 31->1, 4->1, 15->1, 28->1 => tong 8, TB 1.333 */
    const size_t s_exp[6] = { 2, 2, 1, 1, 1, 1 };
    size_t tot = 0;
    for (int i = 0; i < 6; i++) {
        size_t c = 0;
        CHECK_EQ(ht_search(&t, KEYS[i], &c), 1);
        CHECK_EQ(c, s_exp[i]);
        tot += c;
    }
    CHECK_EQ(tot, 8);

    /* khong thay: do dai chuoi tung bucket 1,2,0,2,1,0,0 => tong 6 => TB 6/7 = alpha */
    size_t per[M];
    CHECK_EQ(unsuccessful_total(&t, per), 6);
    const size_t u_exp[M] = { 1, 2, 0, 2, 1, 0, 0 };
    for (size_t r = 0; r < M; r++) CHECK_EQ(per[r], u_exp[r]);

    size_t c = 0;
    CHECK_EQ(ht_search(&t, 17, &c), 0); CHECK_EQ(c, 2);
    CHECK_EQ(ht_search(&t, 24, &c), 0); CHECK_EQ(c, 2);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* ============================== 2. linear probing ============================ */
static void t_linear_trace(void)
{
    ht_table t; make(&t, HT_LINEAR, M);
    size_t ins[6]; insert_trace(&t, ins);

    /* 0:28 | 1:22 | 2:15 | 3:10 | 4:31 | 5:4 | 6:rong   (cum lien tiep 0-5: primary clustering) */
    const int slots[M] = { 28, 22, 15, 10, 31, 4, -1 };
    expect_slots(&t, slots);

    const size_t p_exp[6] = { 1, 1, 2, 2, 2, 1 };
    size_t tot = 0;
    for (int i = 0; i < 6; i++) {
        CHECK_EQ(ins[i], p_exp[i]);
        size_t c = 0;
        CHECK_EQ(ht_search(&t, KEYS[i], &c), 1);
        CHECK_EQ(c, p_exp[i]);
        tot += c;
    }
    CHECK_EQ(tot, 9);                                   /* TB 1.5 */

    size_t per[M];
    CHECK_EQ(unsuccessful_total(&t, per), 28);          /* 7+6+5+4+3+2+1 => TB 4.0 */
    for (size_t r = 0; r < M; r++) CHECK_EQ(per[r], M - r);

    size_t c = 0;
    CHECK_EQ(ht_search(&t, 17, &c), 0); CHECK_EQ(c, 4);
    CHECK_EQ(ht_search(&t, 24, &c), 0); CHECK_EQ(c, 4);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* ============================== 3. double hashing ============================ */
static void t_double_trace(void)
{
    ht_table t; make(&t, HT_DOUBLE, M);
    size_t ins[6]; insert_trace(&t, ins);

    /* 0:28 | 1:22 | 2:15 | 3:10 | 4:4 | 5:31 | 6:rong */
    const int slots[M] = { 28, 22, 15, 10, 4, 31, -1 };
    expect_slots(&t, slots);

    const size_t p_exp[6] = { 1, 1, 2, 1, 3, 1 };       /* khoa 15: 1 -> 5 -> 2 (3 probe) */
    size_t tot = 0;
    for (int i = 0; i < 6; i++) {
        CHECK_EQ(ins[i], p_exp[i]);
        size_t c = 0;
        CHECK_EQ(ht_search(&t, KEYS[i], &c), 1);
        CHECK_EQ(c, p_exp[i]);
        tot += c;
    }
    CHECK_EQ(tot, 9);                                   /* TB 1.5 */

    /* khoa 17: h1=3, h2=6 -> o 3,2,1,0 (deu co khoa) roi o 6 (rong) => 5 probe
     * khoa 24: h1=3, h2=1 -> o 3,4,5 (co khoa) roi o 6 (rong)       => 4 probe */
    size_t c = 0;
    CHECK_EQ(ht_search(&t, 17, &c), 0); CHECK_EQ(c, 5);
    CHECK_EQ(ht_search(&t, 24, &c), 0); CHECK_EQ(c, 4);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);
}

/* ================================ 4. tombstone =============================== */
static void t_tombstone_linear(void)
{
    ht_table t; make(&t, HT_LINEAR, M);
    size_t ins[6]; insert_trace(&t, ins);

    size_t c = 0;
    CHECK_EQ(ht_delete(&t, 31, &c), 1); CHECK_EQ(c, 2);        /* 31 o o 4 (home 3) */
    CHECK_EQ(t.n, 5); CHECK_EQ(t.n_deleted, 1);
    const int slots[M] = { 28, 22, 15, 10, -2, 4, -1 };
    expect_slots(&t, slots);

    /* khoa 4 (home 4, nam o o 5) van tim thay vi probe di xuyen qua tombstone */
    CHECK_EQ(ht_search(&t, 4, &c), 1);  CHECK_EQ(c, 2);
    CHECK_EQ(ht_search(&t, 31, &c), 0); CHECK_EQ(c, 4);        /* 3,4(DEL),5,6(EMPTY) */
    CHECK_EQ(ht_check_invariants(&t), 0);

    /* chen lai 31: dung lai o tombstone (o 4), n_deleted ve 0 */
    CHECK_EQ(ht_insert(&t, 31, &c), HT_INSERTED);
    CHECK_EQ(t.n_deleted, 0); CHECK_EQ(t.n, 6);
    const int back[M] = { 28, 22, 15, 10, 31, 4, -1 };
    expect_slots(&t, back);
    ht_destroy(&t);
}

static void t_tombstone_double(void)
{
    ht_table t; make(&t, HT_DOUBLE, M);
    size_t ins[6]; insert_trace(&t, ins);

    size_t c = 0;
    CHECK_EQ(ht_delete(&t, 31, &c), 1); CHECK_EQ(c, 2);        /* 31: o 3 roi o 5 */
    const int slots[M] = { 28, 22, 15, 10, 4, -2, -1 };
    expect_slots(&t, slots);

    /* khoa 15 co day probe 1 -> 5 -> 2 di qua o 5 vua bi xoa: van phai thay (3 probe) */
    CHECK_EQ(ht_search(&t, 15, &c), 1); CHECK_EQ(c, 3);
    CHECK_EQ(ht_check_invariants(&t), 0);

    /* chen lai 31: phai quet den EMPTY (o 6) de chac chan khong trung => 6 probe,
     * nhung van dat vao o tombstone dau tien (o 5). Day la cai gia cua tombstone. */
    CHECK_EQ(ht_insert(&t, 31, &c), HT_INSERTED); CHECK_EQ(c, 6);
    CHECK_EQ(t.n_deleted, 0);
    const int back[M] = { 28, 22, 15, 10, 4, 31, -1 };
    expect_slots(&t, back);
    ht_destroy(&t);
}

/* ============== 5. xoa SAI (tra o ve EMPTY) lam hong tim kiem ================ */
static void t_naive_delete_breaks_search(void)
{
    ht_strategy ss[2] = { HT_LINEAR, HT_DOUBLE };
    ht_key probe_key[2] = { 4, 15 };                 /* khoa co day probe di qua o cua 31 */
    size_t victim_slot[2] = { 4, 5 };
    for (int i = 0; i < 2; i++) {
        ht_table t; make(&t, ss[i], M);
        size_t ins[6]; insert_trace(&t, ins);
        CHECK_EQ(ht_check_invariants(&t), 0);

        ht_test_force_empty(&t, victim_slot[i]);     /* gia lap "xoa 31 roi de EMPTY" */
        size_t c = 0;
        CHECK_EQ(ht_search(&t, probe_key[i], &c), 0);        /* SAI: khoa van nam trong bang */
        CHECK_EQ(ht_check_invariants(&t), 3);                /* bo kiem tra bat bien phat hien */
        ht_destroy(&t);
    }
}

/* ================================ 6. edge: rong ============================== */
static void t_edge_empty(void)
{
    ht_strategy ss[3] = { HT_CHAINING, HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 3; i++) {
        ht_table t; make(&t, ss[i], M);
        size_t c = 99;
        CHECK_EQ(ht_search(&t, 5, &c), 0);
        CHECK_EQ(c, ss[i] == HT_CHAINING ? 0 : 1);   /* chuoi rong: 0 so sanh; o EMPTY: 1 probe */
        CHECK_EQ(ht_delete(&t, 5, &c), 0);
        CHECK_EQ(t.n, 0);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
}

/* ============================ 7. edge: 1 phan tu ============================= */
static void t_edge_single(void)
{
    ht_strategy ss[3] = { HT_CHAINING, HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 3; i++) {
        ht_table t; make(&t, ss[i], M);
        size_t c = 0;
        CHECK_EQ(ht_insert(&t, 0, &c), HT_INSERTED);         /* khoa 0 hop le (khong dung sentinel) */
        CHECK_EQ(ht_search(&t, 0, &c), 1); CHECK_EQ(c, 1);
        CHECK_EQ(t.n, 1);
        CHECK_EQ(ht_delete(&t, 0, &c), 1);
        CHECK_EQ(ht_search(&t, 0, &c), 0);
        CHECK_EQ(t.n, 0);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
    /* bang kich thuoc 1 */
    ht_table t1; CHECK_EQ(ht_init(&t1, HT_LINEAR, 1, TRACE), 0);
    CHECK_EQ(ht_insert(&t1, 9, NULL), HT_INSERTED);
    CHECK_EQ(ht_insert(&t1, 8, NULL), HT_FULL);
    CHECK_EQ(ht_search(&t1, 9, NULL), 1);
    ht_destroy(&t1);
}

/* ========================= 8. edge: toan khoa trung ========================== */
static void t_edge_all_duplicates(void)
{
    ht_strategy ss[3] = { HT_CHAINING, HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 3; i++) {
        ht_table t; make(&t, ss[i], M);
        CHECK_EQ(ht_insert(&t, 123, NULL), HT_INSERTED);
        for (int r = 0; r < 99; r++) CHECK_EQ(ht_insert(&t, 123, NULL), HT_DUPLICATE);
        CHECK_EQ(t.n, 1);
        CHECK_EQ(ht_check_invariants(&t), 0);

        CHECK_EQ(ht_delete(&t, 123, NULL), 1);               /* xoa 1 lan la het (khong co ban sao "ma") */
        CHECK_EQ(ht_search(&t, 123, NULL), 0);
        CHECK_EQ(t.n, 0);

        /* trung khoa sau khi da co tombstone tren day probe */
        CHECK_EQ(ht_insert(&t, 123, NULL), HT_INSERTED);
        CHECK_EQ(ht_insert(&t, 130, NULL), HT_INSERTED);     /* 130 = 123 + 7 -> cung home voi 123 */
        CHECK_EQ(ht_delete(&t, 123, NULL), 1);
        CHECK_EQ(ht_insert(&t, 130, NULL), HT_DUPLICATE);    /* phai thay 130 sau tombstone */
        CHECK_EQ(t.n, 1);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
}

/* ===================== 9. edge: day bang (alpha = 1) / alpha > 1 ============= */
static void t_edge_full_table(void)
{
    ht_strategy ss[2] = { HT_LINEAR, HT_DOUBLE };
    for (int i = 0; i < 2; i++) {
        ht_table t; make(&t, ss[i], M);
        for (ht_key k = 1; k <= M; k++) CHECK_EQ(ht_insert(&t, k * 7, NULL), HT_INSERTED);
        CHECK_EQ(t.n, M);
        size_t c = 0;
        CHECK_EQ(ht_insert(&t, 56, &c), HT_FULL); CHECK_EQ(c, M);   /* duyet het m o */
        CHECK_EQ(ht_search(&t, 63, &c), 0);       CHECK_EQ(c, M);   /* khong co EMPTY: phai het m o */
        for (ht_key k = 1; k <= M; k++) CHECK_EQ(ht_search(&t, k * 7, NULL), 1);
        CHECK_EQ(ht_check_invariants(&t), 0);

        /* xoa 1 khoa roi chen khoa khac: phai dung duoc tombstone du khong co EMPTY */
        CHECK_EQ(ht_delete(&t, 21, NULL), 1);
        CHECK_EQ(ht_insert(&t, 56, NULL), HT_INSERTED);
        CHECK_EQ(t.n, M); CHECK_EQ(t.n_deleted, 0);
        CHECK_EQ(ht_check_invariants(&t), 0);
        ht_destroy(&t);
    }
    /* chaining chiu duoc alpha > 1 */
    ht_table t; make(&t, HT_CHAINING, M);
    for (ht_key k = 0; k < 20; k++) CHECK_EQ(ht_insert(&t, k, NULL), HT_INSERTED);
    CHECK_EQ(t.n, 20);
    for (ht_key k = 0; k < 20; k++) CHECK_EQ(ht_search(&t, k, NULL), 1);
    CHECK_EQ(ht_check_invariants(&t), 0);
    ht_destroy(&t);

    /* double hashing tu choi m khong nguyen to */
    ht_table bad;
    CHECK_EQ(ht_init(&bad, HT_DOUBLE, 8, TRACE), -1);
    CHECK_EQ(ht_init(&bad, HT_DOUBLE, 1, TRACE), -1);
}

/* ======= 10. adversarial: moi khoa cung home slot (primary/secondary clustering) */
static size_t insert_cost_total(ht_table *t, const ht_key *ks, size_t n)
{
    size_t tot = 0;
    for (size_t i = 0; i < n; i++) {
        size_t c = 0;
        CHECK_EQ(ht_insert(t, ks[i], &c), HT_INSERTED);
        tot += c;
    }
    return tot;
}

static void t_adversarial_same_home(void)
{
    /* 7,14,...,49 deu co h1 = 0 nhung h2 khac nhau (2,3,4,5,6,1,2) */
    const ht_key same_h1[7] = { 7, 14, 21, 28, 35, 42, 49 };
    ht_table t;

    make(&t, HT_LINEAR, M);
    CHECK_EQ(insert_cost_total(&t, same_h1, 7), 28);          /* 1+2+...+7 : mot cum dai */
    ht_destroy(&t);

    make(&t, HT_DOUBLE, M);
    CHECK_EQ(insert_cost_total(&t, same_h1, 7), 13);          /* 1 + 6*2 : buoc nhay khac nhau tach cum */
    ht_destroy(&t);

    make(&t, HT_CHAINING, M);
    CHECK_EQ(insert_cost_total(&t, same_h1, 7), 21);          /* 0+1+...+6 so sanh: 1 chuoi dai 7 */
    size_t c = 0;
    CHECK_EQ(ht_search(&t, 7, &c), 1);  CHECK_EQ(c, 7);       /* khoa chen dau tien nam cuoi chuoi */
    CHECK_EQ(ht_search(&t, 49, &c), 1); CHECK_EQ(c, 1);       /* khoa chen cuoi nam dau chuoi */
    ht_destroy(&t);

    /* cung ca h1 lan h2 (k = 0 mod 42): double hashing suy bien thanh linear -> secondary clustering */
    const ht_key same_both[7] = { 0, 42, 84, 126, 168, 210, 252 };
    make(&t, HT_DOUBLE, M);
    CHECK_EQ(insert_cost_total(&t, same_both, 7), 28);
    ht_destroy(&t);
}

/* ============================ 11. ho universal ============================== */
static int is_prime_test(uint64_t x)
{
    if (x < 2) return 0;
    for (uint64_t d = 2; d * d <= x; d++) if (x % d == 0) return 0;
    return 1;
}

static void t_universal_hash(void)
{
    const size_t m = 101;
    ht_universal u1, u2, u3;
    CHECK_EQ(ht_universal_init(&u1, 42, 1000, m), 0);
    CHECK_EQ(ht_universal_init(&u2, 42, 1000, m), 0);
    CHECK_EQ(ht_universal_init(&u3, 43, 1000, m), 0);

    CHECK_EQ(is_prime_test(u1.p), 1);
    CHECK_EQ(u1.p > 1000 && u1.p > m, 1);
    CHECK_EQ(u1.a1 >= 1 && u1.a1 < u1.p, 1);
    CHECK_EQ(u1.a2 >= 1 && u1.a2 < u1.p, 1);
    CHECK_EQ(u1.b1 < u1.p && u1.b2 < u1.p, 1);

    CHECK_EQ(memcmp(&u1, &u2, sizeof u1), 0);                 /* cung seed -> cung tham so */
    CHECK_EQ(memcmp(&u1, &u3, sizeof u1) != 0, 1);            /* khac seed -> khac tham so */

    int range_ok = 1;
    for (ht_key k = 0; k <= 1000; k++) {
        size_t a = ht_universal_h1(&u1, k, m), b = ht_universal_h2(&u1, k, m);
        if (a >= m || b < 1 || b > m - 1) range_ok = 0;
    }
    CHECK_EQ(range_ok, 1);

    CHECK_EQ(ht_universal_init(&u1, 1, 0xFFFFFFFFu, m), -1);  /* khoa qua lon -> tu choi */
}

/* ================ 12. so sanh ngau nhien voi oracle doc lap ================== */
static uint64_t rng;
static uint64_t rnd(void)
{
    rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
    return rng * 2685821657736338717ULL;
}

static void diff_run(ht_strategy s, uint32_t keyspace, uint64_t seed, int p_ins, int p_del)
{
    const size_t m = 101;
    ht_universal u;
    ht_table t;
    CHECK_EQ(ht_universal_init(&u, seed, keyspace - 1, m), 0);
    CHECK_EQ(ht_init(&t, s, m, ht_universal_hashes(&u)), 0);

    unsigned char present[256] = { 0 };          /* oracle: mang bool don gian */
    size_t cnt = 0;
    rng = (seed + 1) * 0x9E3779B97F4A7C15ULL | 1;

    for (int op = 0; op < 30000; op++) {
        ht_key k = (ht_key)(rnd() % keyspace);
        int r = (int)(rnd() % 100);
        if (r < p_ins) {
            ht_insert_result got = ht_insert(&t, k, NULL), want;
            if (present[k])                         want = HT_DUPLICATE;
            else if (s != HT_CHAINING && cnt == m)  want = HT_FULL;
            else                                    want = HT_INSERTED;
            CHECK_EQ(got, want);
            if (got == HT_INSERTED) { present[k] = 1; cnt++; }
        } else if (r < p_ins + p_del) {
            int got = ht_delete(&t, k, NULL);
            CHECK_EQ(got, present[k]);
            if (got) { present[k] = 0; cnt--; }
        } else {
            CHECK_EQ(ht_search(&t, k, NULL), present[k]);
        }
        CHECK_EQ(t.n, cnt);
        if (op % 500 == 0) CHECK_EQ(ht_check_invariants(&t), 0);
    }
    CHECK_EQ(ht_check_invariants(&t), 0);
    for (uint32_t k = 0; k < keyspace; k++) CHECK_EQ(ht_search(&t, k, NULL), present[k]);
    ht_destroy(&t);
}

static void t_differential_random(void)
{
    const ht_strategy ss[3] = { HT_CHAINING, HT_LINEAR, HT_DOUBLE };
    const uint32_t spaces[3] = { 80, 120, 200 };          /* 200 > m: cham muc day bang */
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            for (uint64_t seed = 1; seed <= 3; seed++)
                diff_run(ss[i], spaces[j], seed, 42, 38);
}

/* ================================== main ===================================== */
int main(void)
{
    printf("== test_week1_trace: m = %d, khoa 10,22,31,4,15,28 ==\n", M);
    run("1. chaining: tai hien trace tuan 1",              t_chaining_trace);
    run("2. linear probing: tai hien trace tuan 1",        t_linear_trace);
    run("3. double hashing: tai hien trace tuan 1",        t_double_trace);
    run("4a. tombstone (linear): xoa 31, tim 4",           t_tombstone_linear);
    run("4b. tombstone (double): xoa 31, tim 15",          t_tombstone_double);
    run("5. xoa SAI (EMPTY) lam hong tim kiem",            t_naive_delete_breaks_search);
    run("6. edge: bang rong",                              t_edge_empty);
    run("7. edge: 1 phan tu (khoa 0, m = 1)",              t_edge_single);
    run("8. edge: toan khoa trung",                        t_edge_all_duplicates);
    run("9. edge: day bang / alpha > 1 / m khong nguyen to", t_edge_full_table);
    run("10. adversarial: cung home slot",                 t_adversarial_same_home);
    run("11. ho universal: pham vi, tai lap, tu choi",     t_universal_hash);
    run("12. so voi oracle (27 lan chay ngau nhien)",      t_differential_random);

    printf("\nTong: %d kiem tra, %d loi -> %s\n", g_checks, g_fail, g_fail ? "THAT BAI" : "TAT CA PASS");
    return g_fail ? 1 : 0;
}
