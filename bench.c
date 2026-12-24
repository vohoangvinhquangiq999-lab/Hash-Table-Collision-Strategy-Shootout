/* bench.c - benchmark tuan 3: do thuc nghiem so probe/so sanh va doi chieu cong thuc Knuth
 *
 * Cach dung (xem them trong Makefile):
 *   ./bench selftest                      khop voi trace tay tuan 1 (m = 7)
 *   ./bench main   [--m 100003] [--seeds 20] [--out file.csv]
 *   ./bench robust [--m 1009]   [--seeds 20] [--out file.csv]
 *   ./bench churn  [--m 10007]  [--seeds 10] [--out file.csv]
 *   ./bench env                           in thong tin moi truong chay
 *
 * Quy uoc dem: giong tuan 1/2 (open addressing = so o kiem tra; chaining = so lan so sanh khoa).
 * Moi dong CSV = MOT lan chay (mot seed). Gom trung binh / do lech chuan: analyze.py.
 */
#include "hashtable.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------ tien ich chung ------------------------------ */

static const char *STRAT_NAME[3] = { "chaining", "linear", "double" };
static const double ALPHAS[5]    = { 0.25, 0.50, 0.75, 0.90, 0.99 };

#define KMAX_LIMIT 0x7FFFFFFEu          /* gioi han cua ht_universal_init */

typedef struct { uint64_t s; } rng_t;   /* splitmix64: nhanh, tai lap duoc theo seed */
static uint64_t rng_next(rng_t *r)
{
    uint64_t z = (r->s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void die(const char *msg) { fprintf(stderr, "bench: %s\n", msg); exit(2); }

static size_t n_for_alpha(double alpha, size_t m) { return (size_t)(alpha * (double)m + 0.5); }

/* ----------------------- cong thuc ly thuyet (Knuth, TAOCP 3, 6.4) ----------------------- */
static double th_succ(ht_strategy s, double a)
{
    switch (s) {
    case HT_CHAINING: return 1.0 + a / 2.0;
    case HT_LINEAR:   return 0.5 * (1.0 + 1.0 / (1.0 - a));
    default:          return (1.0 / a) * log(1.0 / (1.0 - a));
    }
}
static double th_unsucc(ht_strategy s, double a)
{
    switch (s) {
    case HT_CHAINING: return a;
    case HT_LINEAR:   return 0.5 * (1.0 + 1.0 / ((1.0 - a) * (1.0 - a)));
    default:          return 1.0 / (1.0 - a);
    }
}

/* ------------------------------ ham bam "ngay tho" ------------------------------ */
/* Dung de cho thay ho universal quan trong the nao khi dau vao bat loi. */
static size_t naive_h1(const void *ctx, ht_key k, size_t m) { (void)ctx; return k % m; }
static size_t naive_h2(const void *ctx, ht_key k, size_t m) { (void)ctx; return 1 + (k % (m - 1)); }

/* -------------------------------- khoi tao bang -------------------------------- */
typedef enum { HASH_UNIVERSAL, HASH_NAIVE } hash_kind;

typedef struct {
    ht_universal u;
    ht_hashes    hf;
} hashcfg;

static void hashcfg_init(hashcfg *h, hash_kind kind, uint64_t seed, uint32_t max_key, size_t m)
{
    if (kind == HASH_NAIVE) {
        h->hf.h1 = naive_h1; h->hf.h2 = naive_h2; h->hf.ctx = NULL;
    } else {
        if (ht_universal_init(&h->u, seed, max_key, m) != 0) die("ht_universal_init that bai (khoa/m qua lon)");
        h->hf = ht_universal_hashes(&h->u);
    }
}

/* ------------------------------ cac loai dau vao ------------------------------ */
typedef enum { W_RANDOM, W_SEQUENTIAL, W_STRIDE_M, W_STRIDE_MM1 } workload;
static const char *WL_NAME[4] = { "random", "sequential", "stride_m", "stride_m_m1" };

/* Khoa thu i (i = 0,1,2,...) cua dau vao co dinh (khong ngau nhien). Voi W_RANDOM tra ve false. */
static int det_key(workload w, size_t m, size_t i, uint64_t *out)
{
    switch (w) {
    case W_SEQUENTIAL: *out = 1 + i;                                   return 1;
    case W_STRIDE_M:   *out = (uint64_t)(i + 1) * m;                   return 1;  /* boi cua m  */
    case W_STRIDE_MM1: *out = (uint64_t)(i + 1) * m * (m - 1);         return 1;  /* boi cua m(m-1) */
    default:           return 0;
    }
}

/* ------------------------------ 1 lan do (main/robust) ------------------------------ */
typedef struct {
    double succ_avg, unsucc_avg, insert_avg;
    size_t succ_max, unsucc_max;
    size_t n, unsucc_samples;
} measure_t;

/* Dien bang den n khoa theo dau vao `w`, do chi phi chen/tim thay, roi lay mau tim khong thay.
 * Kiem tra tu nhat quan: voi open addressing (khong xoa), tong chi phi chen == tong chi phi tim thay. */
static void measure_one(ht_strategy s, workload w, hash_kind hk, size_t m, double alpha,
                        uint64_t seed, size_t unsucc_samples, measure_t *out)
{
    size_t n = n_for_alpha(alpha, m);
    if (n > m) n = m;

    /* khoa lon nhat se dung (ke ca khoa "khong co" lay mau sau) -> chon p cua ho universal */
    uint64_t kmax_used;
    if (w == W_RANDOM)       kmax_used = KMAX_LIMIT;
    else { uint64_t t; det_key(w, m, n + unsucc_samples + 1, &t); kmax_used = t; }
    if (kmax_used > KMAX_LIMIT) die("dau vao vuot gioi han khoa: giam m hoac so mau");

    hashcfg hc;
    hashcfg_init(&hc, hk, seed * 2654435761ULL + 12345, (uint32_t)kmax_used, m);

    ht_table t;
    if (ht_init(&t, s, m, hc.hf) != 0) die("ht_init that bai (double hashing can m nguyen to)");

    rng_t rk = { seed * 0xD1B54A32D192ED03ULL + 777 };         /* luong khoa, tach khoi tham so ham bam */
    uint64_t *keys = malloc(n * sizeof *keys);
    if (!keys) die("het bo nho");

    double ins_total = 0;
    for (size_t i = 0; i < n; i++) {
        uint64_t k;
        size_t c = 0;
        if (!det_key(w, m, i, &k)) {
            for (;;) {                                           /* khoa ngau nhien PHAN BIET */
                k = rng_next(&rk) % ((uint64_t)KMAX_LIMIT + 1);
                if (ht_insert(&t, (ht_key)k, &c) == HT_INSERTED) break;
            }
        } else {
            if (ht_insert(&t, (ht_key)k, &c) != HT_INSERTED) die("khoa co dinh bi trung?!");
        }
        keys[i] = k;
        ins_total += (double)c;
    }

    /* tim thay: do TOAN BO n khoa (trung binh chinh xac, khong lay mau) */
    double succ_total = 0; size_t succ_max = 0;
    for (size_t i = 0; i < n; i++) {
        size_t c = 0;
        if (!ht_search(&t, (ht_key)keys[i], &c)) die("khoa vua chen ma khong tim thay!");
        succ_total += (double)c;
        if (c > succ_max) succ_max = c;
    }
    if (s != HT_CHAINING && fabs(succ_total - ins_total) > 0.5)
        die("tu nhat quan sai: tong chi phi chen != tong chi phi tim thay (open addressing)");

    /* khong thay: lay mau `unsucc_samples` khoa chac chan khong co trong bang */
    double un_total = 0; size_t un_max = 0, got = 0;
    rng_t ra = { seed * 0xA24BAED4963EE407ULL + 99 };
    while (got < unsucc_samples) {
        uint64_t k;
        size_t c = 0;
        int is_det = det_key(w, m, n + got, &k);
        if (!is_det) k = rng_next(&ra) % ((uint64_t)KMAX_LIMIT + 1);
        if (ht_search(&t, (ht_key)k, &c)) {
            if (is_det) die("khoa 'khong co' co dinh lai dang co trong bang?!");
            continue;                                            /* khoa ngau nhien trung khoa dang co: bo qua */
        }
        un_total += (double)c;
        if (c > un_max) un_max = c;
        got++;
    }

    out->n = n;
    out->succ_avg   = succ_total / (double)n;
    out->unsucc_avg = un_total / (double)unsucc_samples;
    out->insert_avg = ins_total / (double)n;
    out->succ_max = succ_max; out->unsucc_max = un_max;
    out->unsucc_samples = unsucc_samples;

    free(keys);
    ht_destroy(&t);
}

static FILE *open_out(const char *path)
{
    if (!path) return stdout;
    FILE *f = fopen(path, "w");
    if (!f) die("khong mo duoc file ket qua");
    return f;
}

static void csv_header_main(FILE *f)
{
    fprintf(f, "exp,strategy,workload,hash,m,alpha_target,n,alpha_actual,seed,succ_avg,unsucc_avg,insert_avg,succ_max,unsucc_max,unsucc_samples,th_succ,th_unsucc\n");
}

static void csv_row_main(FILE *f, const char *exp, ht_strategy s, workload w, hash_kind hk,
                         size_t m, double alpha, uint64_t seed, const measure_t *r)
{
    double a_act = (double)r->n / (double)m;
    fprintf(f, "%s,%s,%s,%s,%zu,%.2f,%zu,%.6f,%llu,%.6f,%.6f,%.6f,%zu,%zu,%zu,%.6f,%.6f\n",
            exp, STRAT_NAME[s], WL_NAME[w], hk == HASH_NAIVE ? "naive" : "universal",
            m, alpha, r->n, (double)r->n / (double)m, (unsigned long long)seed,
            r->succ_avg, r->unsucc_avg, r->insert_avg, r->succ_max, r->unsucc_max, r->unsucc_samples,
            th_succ(s, a_act), th_unsucc(s, a_act));
}

static int run_main(size_t m, int seeds, const char *out_path)
{
    FILE *f = open_out(out_path);
    csv_header_main(f);
    for (int si = 0; si < 3; si++) {
        for (int ai = 0; ai < 5; ai++) {
            for (int seed = 1; seed <= seeds; seed++) {
                measure_t r;
                measure_one((ht_strategy)si, W_RANDOM, HASH_UNIVERSAL, m, ALPHAS[ai], (uint64_t)seed, 10000, &r);
                csv_row_main(f, "main", (ht_strategy)si, W_RANDOM, HASH_UNIVERSAL, m, ALPHAS[ai], (uint64_t)seed, &r);
            }
            fprintf(stderr, "main: %-8s alpha=%.2f xong\n", STRAT_NAME[si], ALPHAS[ai]);
        }
    }
    if (f != stdout) fclose(f);
    return 0;
}

static int run_robust(size_t m, int seeds, const char *out_path)
{
    FILE *f = open_out(out_path);
    csv_header_main(f);
    for (int wi = 0; wi < 4; wi++)
        for (int hi = 0; hi < 2; hi++)
            for (int si = 0; si < 3; si++)
                for (int ai = 0; ai < 5; ai++)
                    for (int seed = 1; seed <= seeds; seed++) {
                        measure_t r;
                        measure_one((ht_strategy)si, (workload)wi, (hash_kind)hi, m, ALPHAS[ai],
                                    (uint64_t)seed, 1000, &r);
                        csv_row_main(f, "robust", (ht_strategy)si, (workload)wi, (hash_kind)hi, m,
                                     ALPHAS[ai], (uint64_t)seed, &r);
                    }
    if (f != stdout) fclose(f);
    return 0;
}

/* ------------------------------- thi nghiem churn ------------------------------- */
/* Giu n co dinh, lap: xoa 1 khoa ngau nhien dang co + chen 1 khoa moi ngau nhien.
 * Chinh sach dung lai (ht_rebuild):
 *   P_NONE : khong bao gio
 *   P_ABS  : khi n_deleted >= tau * m              (nguong tuyet doi theo m)      <- lan chay 1
 *   P_REL  : khi n_deleted >= tau * (m - n)        (nguong theo SO O TRONG con lai) <- them sau lan chay 1
 * Do tai cac moc so vong; "chi phi cap nhat" = (chen + xoa + dung lai) / (so thao tac cap nhat). */
typedef enum { P_NONE, P_ABS, P_REL } policy_kind;
static const char *POL_NAME[3] = { "none", "abs", "rel" };
static const double CHURN_ALPHAS[3] = { 0.50, 0.75, 0.90 };
static const policy_kind CHURN_POL[6] = { P_NONE, P_ABS, P_ABS, P_ABS, P_REL, P_REL };
static const double      CHURN_TAU[6] = { 0.0,    0.05,  0.10,  0.25,  0.25,  0.50  };
static const int    CHURN_CKPT[5]   = { 0, 1, 2, 5, 10 };                /* moc: boi cua m vong */

static void run_churn_one(FILE *f, ht_strategy s, double alpha, policy_kind pk, double tau, size_t m, uint64_t seed)
{
    size_t n = n_for_alpha(alpha, m);
    hashcfg hc;
    hashcfg_init(&hc, HASH_UNIVERSAL, seed * 7919 + 5, KMAX_LIMIT, m);
    ht_table t;
    if (ht_init(&t, s, m, hc.hf) != 0) die("ht_init (churn)");

    rng_t rk = { seed * 0xC2B2AE3D27D4EB4FULL + 31 };
    uint64_t *present = malloc(n * sizeof *present);
    if (!present) die("het bo nho");
    for (size_t i = 0; i < n; i++) {
        for (;;) {
            uint64_t k = rng_next(&rk) % ((uint64_t)KMAX_LIMIT + 1);
            if (ht_insert(&t, (ht_key)k, NULL) == HT_INSERTED) { present[i] = k; break; }
        }
    }

    double upd_cost = 0;                 /* tong chi phi cap nhat (chen + xoa + dung lai) */
    size_t upd_ops = 0, rebuilds = 0;
    size_t round = 0;
    for (int ci = 0; ci < 5; ci++) {
        size_t target = (size_t)CHURN_CKPT[ci] * m;
        while (round < target) {
            size_t j = (size_t)(rng_next(&rk) % n);
            size_t c = 0;
            if (!ht_delete(&t, (ht_key)present[j], &c)) die("churn: khoa dang co ma xoa khong duoc");
            upd_cost += (double)c; upd_ops++;
            for (;;) {
                uint64_t k = rng_next(&rk) % ((uint64_t)KMAX_LIMIT + 1);
                if (ht_insert(&t, (ht_key)k, &c) == HT_INSERTED) { present[j] = k; break; }
            }
            upd_cost += (double)c; upd_ops++;
            double limit = (pk == P_ABS) ? tau * (double)m : (pk == P_REL) ? tau * (double)(m - t.n) : 0.0;
            if (pk != P_NONE && (double)t.n_deleted >= limit) {
                size_t rc = 0;
                if (ht_rebuild(&t, &rc) != 0) die("ht_rebuild that bai");
                upd_cost += (double)rc; rebuilds++;
            }
            round++;
        }
        /* do tai moc nay */
        double succ_total = 0;
        for (size_t i = 0; i < n; i++) {
            size_t c = 0;
            if (!ht_search(&t, (ht_key)present[i], &c)) die("churn: mat khoa!");
            succ_total += (double)c;
        }
        double un_total = 0; size_t got = 0, un_max = 0;
        rng_t ra = { seed * 31337 + (uint64_t)ci * 101 + 1 };
        while (got < 5000) {
            size_t c = 0;
            uint64_t k = rng_next(&ra) % ((uint64_t)KMAX_LIMIT + 1);
            if (ht_search(&t, (ht_key)k, &c)) continue;
            un_total += (double)c; if (c > un_max) un_max = c;
            got++;
        }
        fprintf(f, "churn,%s,%.2f,%s,%.2f,%zu,%llu,%d,%zu,%.6f,%.6f,%zu,%.6f,%.6f,%zu\n",
                STRAT_NAME[s], alpha, POL_NAME[pk], tau, m, (unsigned long long)seed, CHURN_CKPT[ci], round,
                succ_total / (double)n, un_total / 5000.0, un_max,
                (double)t.n_deleted / (double)m,
                upd_ops ? upd_cost / (double)upd_ops : 0.0, rebuilds);
    }
    if (ht_check_invariants(&t) != 0) die("churn: bat bien bi pha");
    free(present);
    ht_destroy(&t);
}

static int run_churn(size_t m, int seeds, const char *out_path)
{
    FILE *f = open_out(out_path);
    fprintf(f, "exp,strategy,alpha,policy,tau,m,seed,ckpt_m,rounds,succ_avg,unsucc_avg,unsucc_max,tomb_frac,update_cost_avg,rebuilds\n");
    for (int si = 1; si <= 2; si++)                          /* chi open addressing co tombstone */
        for (int ai = 0; ai < 3; ai++)
            for (int pi = 0; pi < 6; pi++) {
                for (int seed = 1; seed <= seeds; seed++)
                    run_churn_one(f, (ht_strategy)si, CHURN_ALPHAS[ai], CHURN_POL[pi], CHURN_TAU[pi], m, (uint64_t)seed);
                fprintf(stderr, "churn: %-7s alpha=%.2f %s tau=%.2f xong\n", STRAT_NAME[si], CHURN_ALPHAS[ai], POL_NAME[CHURN_POL[pi]], CHURN_TAU[pi]);
            }
    if (f != stdout) fclose(f);
    return 0;
}

/* --------------------------------- selftest --------------------------------- */
/* Tai hien so trace tay tuan 1 (m = 7, khoa 10,22,31,4,15,28, h1 = k mod 7, h2 = 1 + k mod 6)
 * bang CHINH ham do cua benchmark (cung cach tinh trung binh) de chung minh harness dung. */
static const ht_key TRACE_KEYS[6] = { 10, 22, 31, 4, 15, 28 };

static int selftest(void)
{
    const size_t M7 = 7;
    const ht_hashes hf = { naive_h1, naive_h2, NULL };
    const double exp_succ[3]   = { 8.0 / 6.0, 9.0 / 6.0, 9.0 / 6.0 };   /* 1.333, 1.5, 1.5 */
    const double exp_unsucc[2] = { 6.0 / 7.0, 28.0 / 7.0 };            /* chaining 0.857, linear 4.0 */
    int fails = 0;

    for (int si = 0; si < 3; si++) {
        ht_table t;
        if (ht_init(&t, (ht_strategy)si, M7, hf) != 0) die("selftest: ht_init");
        for (int i = 0; i < 6; i++) ht_insert(&t, TRACE_KEYS[i], NULL);

        double st = 0;
        for (int i = 0; i < 6; i++) { size_t c = 0; ht_search(&t, TRACE_KEYS[i], &c); st += (double)c; }
        st /= 6.0;
        printf("%-8s tim thay  : do = %.4f  | trace tay = %.4f  %s\n", STRAT_NAME[si], st, exp_succ[si],
               fabs(st - exp_succ[si]) < 1e-9 ? "KHOP" : "LECH");
        if (fabs(st - exp_succ[si]) > 1e-9) fails++;

        if (si <= 1) {                                       /* khoa 700 + r co home slot = r */
            double un = 0;
            for (size_t r = 0; r < M7; r++) { size_t c = 0; ht_search(&t, (ht_key)(700 + r), &c); un += (double)c; }
            un /= (double)M7;
            printf("%-8s khong thay: do = %.4f  | trace tay = %.4f  %s\n", STRAT_NAME[si], un, exp_unsucc[si],
                   fabs(un - exp_unsucc[si]) < 1e-9 ? "KHOP" : "LECH");
            if (fabs(un - exp_unsucc[si]) > 1e-9) fails++;
        }
        ht_destroy(&t);
    }
    /* cong thuc chinh xac cho n nho (m = 7, n = 6): 1 + (n-1)/(2m) = 1.3571 */
    printf("chaining tim thay, cong thuc chinh xac 1+(n-1)/(2m) = %.4f ; xap xi 1+alpha/2 = %.4f\n",
           1.0 + 5.0 / 14.0, 1.0 + (6.0 / 7.0) / 2.0);
    printf("%s\n", fails ? "SELFTEST THAT BAI" : "SELFTEST OK: harness do dung so voi trace tay tuan 1");
    return fails ? 1 : 0;
}

/* ------------------------------------ main ------------------------------------ */
static const char *arg_str(int argc, char **argv, const char *flag, const char *def)
{
    for (int i = 2; i + 1 < argc; i++) if (!strcmp(argv[i], flag)) return argv[i + 1];
    return def;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "dung: %s selftest | main | robust | churn | env  [--m M] [--seeds S] [--out file]\n", argv[0]);
        return 2;
    }
    const char *cmd = argv[1];
    const char *out = arg_str(argc, argv, "--out", NULL);

    if (!strcmp(cmd, "selftest")) return selftest();
    if (!strcmp(cmd, "env")) {
        printf("# bench: moi truong bien dich\n");
#ifdef __VERSION__
        printf("compiler_version=%s\n", __VERSION__);
#endif
        printf("sizeof(size_t)=%zu\n", sizeof(size_t));
        return 0;
    }
    size_t m  = (size_t)strtoull(arg_str(argc, argv, "--m", !strcmp(cmd, "main") ? "100003" : !strcmp(cmd, "robust") ? "1009" : "10007"), NULL, 10);
    int seeds = atoi(arg_str(argc, argv, "--seeds", !strcmp(cmd, "churn") ? "10" : "20"));
    if (m < 3 || seeds < 1) die("tham so khong hop le");

    if (!strcmp(cmd, "main"))   return run_main(m, seeds, out);
    if (!strcmp(cmd, "robust")) return run_robust(m, seeds, out);
    if (!strcmp(cmd, "churn"))  return run_churn(m, seeds, out);
    die("lenh khong biet");
    return 2;
}
