#include <stdio.h>
#include <stdlib.h>

#define M        7
#define EMPTY    (-1)
#define DELETED  (-2)

typedef enum { LINEAR, DOUBLE } Mode;

/* Ho ham bam cho vi du nho: h1 = k mod M ; h2 = 1 + (k mod (M-1)) thuoc 1..6.
 * M = 7 nguyen to nen moi h2 trong 1..6 deu nguyen to cung nhau voi M
 * => day probe cua double hashing di qua du M o khac nhau. */
static int h1(int k) { return k % M; }
static int h2(int k) { return 1 + (k % (M - 1)); }

static int slot_of(int k, int i, Mode mode)
{
    return (mode == LINEAR) ? (h1(k) + i) % M
                            : (h1(k) + i * h2(k)) % M;
}

/* ---------------------------- separate chaining ---------------------------- */
typedef struct Node { int key; struct Node *next; } Node;

static void ch_insert(Node *t[], int k)          /* chen vao DAU chuoi */
{
    Node *n = malloc(sizeof *n);
    if (!n) { perror("malloc"); exit(1); }
    n->key  = k;
    n->next = t[h1(k)];
    t[h1(k)] = n;
}

/* tra ve so so sanh khoa; *found = 1 neu tim thay */
static int ch_search(Node *t[], int k, int *found)
{
    int cmp = 0;
    *found = 0;
    for (Node *p = t[h1(k)]; p; p = p->next) {
        cmp++;
        if (p->key == k) { *found = 1; break; }
    }
    return cmp;
}

static void ch_print(Node *t[])
{
    for (int b = 0; b < M; b++) {
        printf("  bucket %d: ", b);
        if (!t[b]) printf("(rong)");
        for (Node *p = t[b]; p; p = p->next)
            printf("%d%s", p->key, p->next ? " -> " : "");
        printf("\n");
    }
}

static void ch_free(Node *t[])
{
    for (int b = 0; b < M; b++) {
        Node *p = t[b];
        while (p) { Node *nx = p->next; free(p); p = nx; }
        t[b] = NULL;
    }
}

/* ------------------------------ open addressing ----------------------------- */
/* tra ve so o da kiem tra; -1 neu bang day */
static int oa_insert(int t[], int k, Mode mode)
{
    for (int i = 0; i < M; i++) {
        int s = slot_of(k, i, mode);
        if (t[s] == EMPTY || t[s] == DELETED) { t[s] = k; return i + 1; }
    }
    return -1;
}

/* tra ve so o da kiem tra. DELETED thi bo qua, chi dung o EMPTY. */
static int oa_search(const int t[], int k, Mode mode, int *found)
{
    int probes = 0;
    *found = 0;
    for (int i = 0; i < M; i++) {
        int s = slot_of(k, i, mode);
        probes++;
        if (t[s] == EMPTY) break;
        if (t[s] == k) { *found = 1; break; }
    }
    return probes;
}

/* xoa dung cach: danh dau tombstone */
static int oa_delete(int t[], int k, Mode mode)
{
    for (int i = 0; i < M; i++) {
        int s = slot_of(k, i, mode);
        if (t[s] == EMPTY) return 0;
        if (t[s] == k) { t[s] = DELETED; return 1; }
    }
    return 0;
}

/* xoa SAI (de minh hoa): tra o ve EMPTY */
static int oa_delete_naive(int t[], int k, Mode mode)
{
    for (int i = 0; i < M; i++) {
        int s = slot_of(k, i, mode);
        if (t[s] == EMPTY) return 0;
        if (t[s] == k) { t[s] = EMPTY; return 1; }
    }
    return 0;
}

static void oa_print(const int t[])
{
    for (int s = 0; s < M; s++) {
        printf("  slot %d: ", s);
        if (t[s] == EMPTY)        printf("EMPTY\n");
        else if (t[s] == DELETED) printf("DELETED\n");
        else                      printf("%d\n", t[s]);
    }
}

static void oa_fill_empty(int t[]) { for (int s = 0; s < M; s++) t[s] = EMPTY; }

/* --------------------------------- main ------------------------------------ */
int main(void)
{
    const int keys[] = {10, 22, 31, 4, 15, 28};
    const int n = (int)(sizeof keys / sizeof keys[0]);
    int found;

    printf("m = %d, n = %d, alpha = %.4f\n", M, n, (double)n / M);
    printf("h1(k) = k mod 7 ; h2(k) = 1 + (k mod 6)\n\n");
    printf("%-4s %-4s %-4s\n", "k", "h1", "h2");
    for (int i = 0; i < n; i++)
        printf("%-4d %-4d %-4d\n", keys[i], h1(keys[i]), h2(keys[i]));

    /* ===== 1. Separate chaining ===== */
    printf("\n===== SEPARATE CHAINING (chen dau chuoi) =====\n");
    Node *ct[M] = {0};
    for (int i = 0; i < n; i++) ch_insert(ct, keys[i]);
    ch_print(ct);

    int tot = 0;
    for (int i = 0; i < n; i++) {
        int c = ch_search(ct, keys[i], &found);
        printf("  search %2d -> %d so sanh\n", keys[i], c);
        tot += c;
    }
    printf("  successful : tong = %d, TB = %.4f\n", tot, (double)tot / n);

    tot = 0;
    for (int r = 0; r < M; r++) tot += ch_search(ct, 700 + r, &found); /* 700+r co home = r, khong co trong bang */
    printf("  unsuccessful (trung binh qua 7 bucket) : tong = %d, TB = %.4f\n", tot, (double)tot / M);
    printf("  search 17 (khong co) -> %d so sanh ; search 24 (khong co) -> %d so sanh\n",
           ch_search(ct, 17, &found), ch_search(ct, 24, &found));
    ch_free(ct);

    /* ===== 2 & 3. Linear probing / double hashing ===== */
    const char *names[2] = {"LINEAR PROBING", "DOUBLE HASHING"};
    for (int m = 0; m < 2; m++) {
        Mode mode = (m == 0) ? LINEAR : DOUBLE;
        int t[M];
        oa_fill_empty(t);

        printf("\n===== %s =====\n", names[m]);
        for (int i = 0; i < n; i++) {
            int p = oa_insert(t, keys[i], mode);
            printf("  insert %2d : %d probe\n", keys[i], p);
        }
        oa_print(t);

        tot = 0;
        for (int i = 0; i < n; i++) {
            int p = oa_search(t, keys[i], mode, &found);
            printf("  search %2d -> %d probe\n", keys[i], p);
            tot += p;
        }
        printf("  successful : tong = %d, TB = %.4f\n", tot, (double)tot / n);

        if (mode == LINEAR) {
            tot = 0;
            for (int r = 0; r < M; r++) tot += oa_search(t, 700 + r, mode, &found);
            printf("  unsuccessful (trung binh qua 7 home slot) : tong = %d, TB = %.4f\n",
                   tot, (double)tot / M);
        }
        printf("  search 17 (khong co) -> %d probe ; search 24 (khong co) -> %d probe\n",
               oa_search(t, 17, mode, &found), oa_search(t, 24, mode, &found));

        /* Demo tombstone */
        int victim = 31;
        int probe_key = (mode == LINEAR) ? 4 : 15;   /* khoa co duong probe di qua o cua 31 */

        int t_good[M], t_bad[M];
        for (int s = 0; s < M; s++) { t_good[s] = t[s]; t_bad[s] = t[s]; }

        oa_delete(t_good, victim, mode);
        oa_delete_naive(t_bad, victim, mode);

        int pg = oa_search(t_good, probe_key, mode, &found);
        printf("  [tombstone ] xoa %d roi search %d -> %s (%d probe)\n",
               victim, probe_key, found ? "TIM THAY (dung)" : "KHONG THAY (sai)", pg);
        int pb = oa_search(t_bad, probe_key, mode, &found);
        printf("  [xoa -> EMPTY] xoa %d roi search %d -> %s (%d probe)\n",
               victim, probe_key, found ? "tim thay" : "KHONG THAY (SAI: khoa van nam trong bang)", pb);
    }
    return 0;
}
