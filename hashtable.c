/* hashtable.c - cai dat loi cho 3 chien luoc (xem hashtable.h) */
#include "hashtable.h"

#include <stdlib.h>
#include <string.h>

#define NO_SLOT ((size_t)-1)

/* ===================== so nguyen to + sinh so ngau nhien ===================== */

static uint64_t splitmix64(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static int is_prime_u64(uint64_t x)
{
    if (x < 2) return 0;
    for (uint64_t d = 2; d * d <= x; d++)
        if (x % d == 0) return 0;
    return 1;
}

static uint64_t next_prime_above(uint64_t x)
{
    uint64_t c = x + 1;
    while (!is_prime_u64(c)) c++;
    return c;
}

/* ============================ ho universal =================================== */

int ht_universal_init(ht_universal *u, uint64_t seed, uint32_t max_key, size_t m)
{
    if (max_key > 0x7FFFFFFEu || m == 0 || m > 0x7FFFFFFEu) return -1;
    uint64_t lo = (max_key > m) ? (uint64_t)max_key : (uint64_t)m;
    u->p = next_prime_above(lo);                 /* p > max(max_key, m), p <= 2^31 - 1 */

    uint64_t st = seed;
    u->a1 = 1 + splitmix64(&st) % (u->p - 1);    /* [1, p-1] */
    u->b1 =     splitmix64(&st) %  u->p;         /* [0, p-1] */
    u->a2 = 1 + splitmix64(&st) % (u->p - 1);
    u->b2 =     splitmix64(&st) %  u->p;
    return 0;
}

size_t ht_universal_h1(const void *ctx, ht_key k, size_t m)
{
    const ht_universal *u = ctx;
    return (size_t)(((u->a1 * (uint64_t)k + u->b1) % u->p) % m);
}

size_t ht_universal_h2(const void *ctx, ht_key k, size_t m)
{
    const ht_universal *u = ctx;
    return 1 + (size_t)(((u->a2 * (uint64_t)k + u->b2) % u->p) % (m - 1));
}

ht_hashes ht_universal_hashes(const ht_universal *u)
{
    ht_hashes h = { ht_universal_h1, ht_universal_h2, u };
    return h;
}

/* ============================ khoi tao / huy ================================= */

int ht_init(ht_table *t, ht_strategy s, size_t m, ht_hashes hf)
{
    memset(t, 0, sizeof *t);
    if (m == 0 || !hf.h1) return -1;
    if (s == HT_DOUBLE && (!hf.h2 || !is_prime_u64((uint64_t)m))) return -1;

    t->strategy = s;
    t->m  = m;
    t->hf = hf;

    if (s == HT_CHAINING) {
        t->bucket = calloc(m, sizeof *t->bucket);        /* tat ca NULL = chuoi rong */
        if (!t->bucket) { ht_destroy(t); return -2; }
    } else {
        t->key   = calloc(m, sizeof *t->key);
        t->state = calloc(m, 1);                         /* 0 = HT_SLOT_EMPTY */
        if (!t->key || !t->state) { ht_destroy(t); return -2; }
    }
    return 0;
}

void ht_destroy(ht_table *t)
{
    if (t->bucket) {
        for (size_t b = 0; b < t->m; b++) {
            ht_node *p = t->bucket[b];
            while (p) { ht_node *nx = p->next; free(p); p = nx; }
        }
    }
    free(t->bucket);
    free(t->key);
    free(t->state);
    memset(t, 0, sizeof *t);
}

double ht_load(const ht_table *t) { return (double)t->n / (double)t->m; }

/* ============================ separate chaining ============================== */

static ht_insert_result chain_insert(ht_table *t, ht_key k, size_t *cost)
{
    size_t b = t->hf.h1(t->hf.ctx, k, t->m);
    size_t cmp = 0;

    for (const ht_node *p = t->bucket[b]; p; p = p->next) {   /* kiem tra trung */
        cmp++;
        if (p->key == k) { if (cost) *cost = cmp; return HT_DUPLICATE; }
    }
    ht_node *nd = malloc(sizeof *nd);
    if (cost) *cost = cmp;
    if (!nd) return HT_NOMEM;
    nd->key  = k;
    nd->next = t->bucket[b];                                  /* chen vao DAU chuoi */
    t->bucket[b] = nd;
    t->n++;
    return HT_INSERTED;
}

static int chain_search(const ht_table *t, ht_key k, size_t *cost)
{
    size_t cmp = 0;
    for (const ht_node *p = t->bucket[t->hf.h1(t->hf.ctx, k, t->m)]; p; p = p->next) {
        cmp++;
        if (p->key == k) { if (cost) *cost = cmp; return 1; }
    }
    if (cost) *cost = cmp;
    return 0;
}

static int chain_delete(ht_table *t, ht_key k, size_t *cost)
{
    size_t cmp = 0;
    ht_node **pp = &t->bucket[t->hf.h1(t->hf.ctx, k, t->m)];  /* con tro toi con tro */
    while (*pp) {
        cmp++;
        if ((*pp)->key == k) {
            ht_node *dead = *pp;
            *pp = dead->next;                                  /* noi lien ket vong qua nut chet */
            free(dead);
            t->n--;
            if (cost) *cost = cmp;
            return 1;
        }
        pp = &(*pp)->next;
    }
    if (cost) *cost = cmp;
    return 0;
}

/* ============================== open addressing ============================== */

/* Day probe: s_0 = h1(k), s_{i+1} = (s_i + step) mod m, voi
 *   linear : step = 1
 *   double : step = h2(k) in [1, m-1]
 * Vi m nguyen to (double) hoac step = 1 (linear), day s_0..s_{m-1} di qua DU m o khac nhau. */
static size_t step_of(const ht_table *t, ht_key k)
{
    return (t->strategy == HT_DOUBLE) ? t->hf.h2(t->hf.ctx, k, t->m) : 1;
}

static size_t next_slot(size_t s, size_t step, size_t m)
{
    s += step;                       /* s < m, step <= m  =>  s + step < 2m */
    return (s >= m) ? s - m : s;
}

/* Tim k. Tra ve 1 + *slot neu thay; 0 neu khong. *probes = so o da kiem tra.
 *
 * BAT BIEN (day probe khong bi dut): moi khoa k dang OCCUPIED o vi tri probe thu i*
 * thi cac o probe thu 0..i*-1 deu khac EMPTY (OCCUPIED hoac DELETED).
 * Vong lap: truoc lan lap i, cac o s_0..s_{i-1} deu khac EMPTY va khong chua k. */
static int oa_find(const ht_table *t, ht_key k, size_t *slot, size_t *probes)
{
    size_t s = t->hf.h1(t->hf.ctx, k, t->m);
    size_t step = step_of(t, k);
    size_t cnt = 0;

    for (size_t i = 0; i < t->m; i++) {
        cnt++;
        if (t->state[s] == HT_SLOT_EMPTY) break;          /* day probe ket thuc: khong co */
        if (t->state[s] == HT_SLOT_OCCUPIED && t->key[s] == k) {
            if (slot) *slot = s;
            *probes = cnt;
            return 1;
        }
        s = next_slot(s, step, t->m);                      /* DELETED: di tiep, KHONG dung */
    }
    *probes = cnt;
    return 0;
}

static void oa_place(ht_table *t, size_t s, ht_key k)
{
    if (t->state[s] == HT_SLOT_DELETED) t->n_deleted--;
    t->state[s] = HT_SLOT_OCCUPIED;
    t->key[s]   = k;
    t->n++;
}

static ht_insert_result oa_insert(ht_table *t, ht_key k, size_t *cost)
{
    size_t s = t->hf.h1(t->hf.ctx, k, t->m);
    size_t step = step_of(t, k);
    size_t cnt = 0;
    size_t first_del = NO_SLOT;                            /* tombstone dau tien gap tren day probe */

    for (size_t i = 0; i < t->m; i++) {
        cnt++;
        if (t->state[s] == HT_SLOT_EMPTY) {                /* het day probe: k chua co */
            oa_place(t, (first_del != NO_SLOT) ? first_del : s, k);
            if (cost) *cost = cnt;
            return HT_INSERTED;
        }
        if (t->state[s] == HT_SLOT_OCCUPIED && t->key[s] == k) {
            if (cost) *cost = cnt;
            return HT_DUPLICATE;                           /* phai quet DEN EMPTY roi moi chen */
        }
        if (t->state[s] == HT_SLOT_DELETED && first_del == NO_SLOT)
            first_del = s;
        s = next_slot(s, step, t->m);
    }
    if (cost) *cost = cnt;                                 /* da duyet het m o, khong gap EMPTY */
    if (first_del != NO_SLOT) { oa_place(t, first_del, k); return HT_INSERTED; }
    return HT_FULL;
}

static int oa_search(const ht_table *t, ht_key k, size_t *cost)
{
    size_t probes;
    int found = oa_find(t, k, NULL, &probes);
    if (cost) *cost = probes;
    return found;
}

static int oa_delete(ht_table *t, ht_key k, size_t *cost)
{
    size_t s, probes;
    int found = oa_find(t, k, &s, &probes);
    if (cost) *cost = probes;
    if (!found) return 0;
    t->state[s] = HT_SLOT_DELETED;                         /* tombstone, KHONG phai EMPTY */
    t->n--;
    t->n_deleted++;
    return 1;
}

/* ============================== giao dien chung ============================== */

ht_insert_result ht_insert(ht_table *t, ht_key k, size_t *cost)
{
    return (t->strategy == HT_CHAINING) ? chain_insert(t, k, cost) : oa_insert(t, k, cost);
}

int ht_search(const ht_table *t, ht_key k, size_t *cost)
{
    return (t->strategy == HT_CHAINING) ? chain_search(t, k, cost) : oa_search(t, k, cost);
}

int ht_delete(ht_table *t, ht_key k, size_t *cost)
{
    return (t->strategy == HT_CHAINING) ? chain_delete(t, k, cost) : oa_delete(t, k, cost);
}

/* ============================ ho tro kiem thu ================================ */

size_t ht_bucket_keys(const ht_table *t, size_t b, ht_key *out, size_t cap)
{
    size_t len = 0;
    for (const ht_node *p = t->bucket[b]; p; p = p->next, len++)
        if (len < cap) out[len] = p->key;
    return len;
}

ht_slot_state ht_slot_get(const ht_table *t, size_t s, ht_key *key_out)
{
    if (t->state[s] == HT_SLOT_OCCUPIED && key_out) *key_out = t->key[s];
    return (ht_slot_state)t->state[s];
}

int ht_check_invariants(const ht_table *t)
{
    size_t count = 0, tomb = 0;

    if (t->strategy == HT_CHAINING) {
        for (size_t b = 0; b < t->m; b++)
            for (const ht_node *p = t->bucket[b]; p; p = p->next) {
                count++;
                if (t->hf.h1(t->hf.ctx, p->key, t->m) != b) return 5;
                for (const ht_node *q = p->next; q; q = q->next)
                    if (q->key == p->key) return 2;
            }
        return (count == t->n) ? 0 : 1;
    }

    for (size_t s = 0; s < t->m; s++) {
        if (t->state[s] == HT_SLOT_DELETED) tomb++;
        if (t->state[s] != HT_SLOT_OCCUPIED) continue;
        count++;

        ht_key k = t->key[s];
        size_t cur = t->hf.h1(t->hf.ctx, k, t->m);
        size_t step = step_of(t, k);
        for (size_t i = 0; i < t->m && cur != s; i++) {
            if (t->state[cur] == HT_SLOT_EMPTY) return 3;                   /* day probe bi dut */
            if (t->state[cur] == HT_SLOT_OCCUPIED && t->key[cur] == k) return 2; /* trung khoa */
            cur = next_slot(cur, step, t->m);
        }
        if (cur != s) return 3;                                             /* khong toi duoc o s */
    }
    if (count != t->n) return 1;
    if (tomb != t->n_deleted) return 4;
    return 0;
}

void ht_test_force_empty(ht_table *t, size_t slot)
{
    if (t->strategy == HT_CHAINING) return;
    if (t->state[slot] == HT_SLOT_OCCUPIED) t->n--;
    if (t->state[slot] == HT_SLOT_DELETED)  t->n_deleted--;
    t->state[slot] = HT_SLOT_EMPTY;
}

void ht_print(const ht_table *t, FILE *out)
{
    if (t->strategy == HT_CHAINING) {
        for (size_t b = 0; b < t->m; b++) {
            fprintf(out, "  bucket %zu: ", b);
            if (!t->bucket[b]) fprintf(out, "(rong)");
            for (const ht_node *p = t->bucket[b]; p; p = p->next)
                fprintf(out, "%u%s", (unsigned)p->key, p->next ? " -> " : "");
            fprintf(out, "\n");
        }
        return;
    }
    for (size_t s = 0; s < t->m; s++) {
        fprintf(out, "  slot %zu: ", s);
        if (t->state[s] == HT_SLOT_EMPTY)        fprintf(out, "EMPTY\n");
        else if (t->state[s] == HT_SLOT_DELETED) fprintf(out, "DELETED\n");
        else                                     fprintf(out, "%u\n", (unsigned)t->key[s]);
    }
}
