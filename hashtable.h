/* hashtable.h - Hash Table Collision Strategy Shootout (tuan 2: loi cai dat)
 *
 * Ba chien luoc xu ly va cham dung CHUNG mot giao dien va CHUNG mot ho ham bam:
 *   HT_CHAINING : separate chaining (danh sach lien ket don, chen vao DAU chuoi)
 *   HT_LINEAR   : open addressing, linear probing   s_i = (h1 + i)      mod m
 *   HT_DOUBLE   : open addressing, double hashing   s_i = (h1 + i * h2) mod m
 *
 * Quy uoc dem (co dinh tu tuan 1, de so voi cong thuc Knuth nhat quan):
 *   - Open addressing : cost = SO O DUOC KIEM TRA (ke ca o DELETED).
 *   - Chaining        : cost = SO LAN SO SANH KHOA (chuoi rong -> 0).
 * Tham so `cost` cua cac ham duoi day co the la NULL neu khong can dem.
 */
#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef uint32_t ht_key;

typedef enum { HT_CHAINING, HT_LINEAR, HT_DOUBLE } ht_strategy;

/* 3 trang thai cua mot o (open addressing), dung dung thiet ke tuan 1 */
typedef enum {
    HT_SLOT_EMPTY    = 0,
    HT_SLOT_OCCUPIED = 1,
    HT_SLOT_DELETED  = 2    /* tombstone */
} ht_slot_state;

typedef enum {
    HT_INSERTED  = 0,
    HT_DUPLICATE = 1,       /* khoa da co, khong chen lai */
    HT_FULL      = 2,       /* open addressing: khong con o trong/tombstone */
    HT_NOMEM     = 3
} ht_insert_result;

/* ---------------------------- ho ham bam ---------------------------- */

/* Mot ham bam: tra ve gia tri trong [0, m-1] (h1) hoac [1, m-1] (h2). */
typedef size_t (*ht_hash_fn)(const void *ctx, ht_key k, size_t m);

typedef struct {
    ht_hash_fn  h1;         /* bat buoc */
    ht_hash_fn  h2;         /* chi can cho HT_DOUBLE; ket qua trong [1, m-1] */
    const void *ctx;        /* tham so rieng cua ho ham (vd. ht_universal*) */
} ht_hashes;

/* Ho universal: g(k) = (a*k + b) mod p, p nguyen to > max(khoa lon nhat, m).
 *   h1(k) = g1(k) mod m
 *   h2(k) = 1 + (g2(k) mod (m-1))          -> khong bao gio bang 0
 * g1, g2 lay DOC LAP (a1,b1) va (a2,b2) tu cung mot ho. */
typedef struct {
    uint64_t p;
    uint64_t a1, b1;        /* a in [1,p-1], b in [0,p-1] */
    uint64_t a2, b2;
} ht_universal;

/* seed -> tham so ngau nhien tai lap duoc. Tra ve 0 neu OK, -1 neu tham so sai.
 * Gioi han: max_key, m <= 2^31 - 2 de a*k + b khong tran uint64. */
int    ht_universal_init(ht_universal *u, uint64_t seed, uint32_t max_key, size_t m);
size_t ht_universal_h1(const void *ctx, ht_key k, size_t m);
size_t ht_universal_h2(const void *ctx, ht_key k, size_t m);
ht_hashes ht_universal_hashes(const ht_universal *u);

/* ---------------------------- bang bam ------------------------------ */

typedef struct ht_node { ht_key key; struct ht_node *next; } ht_node;

typedef struct {
    ht_strategy    strategy;
    size_t         m;           /* so o / so bucket */
    size_t         n;           /* so khoa dang co (OCCUPIED hoac trong chuoi) */
    size_t         n_deleted;   /* so tombstone (open addressing) */
    ht_hashes      hf;
    ht_node      **bucket;      /* chaining: m con tro dau chuoi */
    ht_key        *key;         /* open addressing: m khoa */
    unsigned char *state;       /* open addressing: m trang thai (ht_slot_state) */
} ht_table;

/* 0 = OK ; -1 = tham so sai (m = 0, thieu h1/h2, double hashing ma m khong nguyen to)
 * -2 = het bo nho */
int  ht_init(ht_table *t, ht_strategy s, size_t m, ht_hashes hf);
void ht_destroy(ht_table *t);

ht_insert_result ht_insert(ht_table *t, ht_key k, size_t *cost);
int  ht_search(const ht_table *t, ht_key k, size_t *cost);   /* 1 = thay, 0 = khong */
int  ht_delete(ht_table *t, ht_key k, size_t *cost);         /* 1 = da xoa, 0 = khong co */

double ht_load(const ht_table *t);                           /* alpha = n / m */

/* [TUAN 3] Dung lai bang open addressing de LOAI HET tombstone (giu nguyen m, ham bam,
 * tap khoa): cap phat mang moi, chen lai moi khoa dang OCCUPIED theo thu tu o cu.
 * *cost (neu khac NULL) = tong so o da kiem tra khi chen lai, de tinh chi phi bao tri.
 * Chaining: khong lam gi (khong co tombstone), tra ve 0.
 * Tra ve 0 = OK ; -2 = het bo nho (bang cu van nguyen ven). */
int    ht_rebuild(ht_table *t, size_t *cost);

/* ----------------------- ho tro kiem thu / debug -------------------- */

/* Chaining: chep toi da `cap` khoa cua bucket b (tu dau chuoi) vao out,
 * tra ve DO DAI THAT cua chuoi. */
size_t ht_bucket_keys(const ht_table *t, size_t b, ht_key *out, size_t cap);

/* Open addressing: trang thai o s; neu OCCUPIED thi ghi khoa vao *key_out. */
ht_slot_state ht_slot_get(const ht_table *t, size_t s, ht_key *key_out);

/* Kiem tra bat bien. 0 = tot. Khac 0:
 *   1 dem n sai | 2 co khoa trung | 3 day probe cua mot khoa bi dut boi o EMPTY
 *   4 dem n_deleted sai | 5 (chaining) khoa nam sai bucket */
int  ht_check_invariants(const ht_table *t);

/* CHI DUNG TRONG TEST: gia lap kieu xoa SAI (tra o ve EMPTY thay vi tombstone). */
void ht_test_force_empty(ht_table *t, size_t slot);

void ht_print(const ht_table *t, FILE *out);

#endif /* HASHTABLE_H */
