/* Tai hien loi trong trace_demo.c (tuan 1): oa_insert KHONG kiem tra trung khoa.
 * Build: cc -std=c11 -o repro evidence/repro_week1_dup_bug.c   (chay tu thu muc goc repo) */
#define main trace_demo_main
#include "../trace_demo.c"
#undef main

int main(void)
{
    int t[M], found;
    oa_fill_empty(t);
    oa_insert(t, 10, LINEAR);
    int p = oa_insert(t, 10, LINEAR);          /* chen LAI khoa 10 */
    printf("chen 10 lan 2 -> %d probe (lan 1 chi 1 probe). Bang:\n", p);
    oa_print(t);
    oa_delete(t, 10, LINEAR);                  /* xoa 1 lan */
    oa_search(t, 10, LINEAR, &found);
    printf("sau khi xoa 10 mot lan, search 10 -> %s\n",
           found ? "VAN TIM THAY (ban sao 'ma')" : "khong thay");
    return 0;
}
