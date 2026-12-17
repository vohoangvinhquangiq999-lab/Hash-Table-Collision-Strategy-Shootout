# Báo cáo tuần 2 – Hash Table Collision Strategy Shootout

Github: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

add week2 report: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/blob/main/week2_report.md

add hashtable.h: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/717e41809cf1ac77a17a81039a681c61229f6dff

add hashtable.c: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/717e41809cf1ac77a17a81039a681c61229f6dff

add testweek1: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/ffa32efcb3528fbdac5bd836d01499deca1b7385

add kết quả test: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/7f5dc021e29a0519dd5aa2d406bfcf63c80e048c

---


## 1. Công việc đã làm

### 1.1 Tóm tắt

- Cài đặt **lõi thư viện** `hashtable.h` / `hashtable.c` cho cả 3 chiến lược (separate chaining, linear probing, double hashing) sau **một giao diện chung** `ht_init / ht_insert / ht_search / ht_delete`, dùng **chung họ hàm băm universal** như đã chốt ở tuần 1.
- Viết `test_week1_trace.c`: **unit test tái hiện đúng trace tay tuần 1** (m = 7, khóa 10, 22, 31, 4, 15, 28), thêm test tombstone, edge case, adversarial và so sánh ngẫu nhiên với oracle độc lập.
- Kết quả: **13 nhóm test, 1 626 101 kiểm tra, 0 lỗi**; chạy lại với AddressSanitizer + UBSanitizer.
- Nháp phân tích độ phức tạp và hai chỗ sai/thiếu sót phát hiện được trong bản nháp tuần 1.

### 1.2 Thiết kế lõi (những gì thêm/đổi so với tuần 1)

| Hạng mục | Cài đặt tuần 2 | Ghi chú |
|---|---|---|
| Trạng thái ô | Mảng `state[]` 3 giá trị `EMPTY / OCCUPIED / DELETED` riêng với mảng `key[]` | Đúng thiết kế tuần 1. `trace_demo.c` dùng giá trị canh −1/−2 trong mảng `int` nên không có `OCCUPIED` và không lưu được khóa âm; bản mới lưu được mọi khóa `uint32_t` (kể cả 0) |
| Họ băm | `g(k) = (a·k + b) mod p`, `h1 = g1 mod m`, `h2 = 1 + (g2 mod (m−1))`; `p` = số nguyên tố nhỏ nhất > max(khóa lớn nhất, m); `a1,a2 ∈ [1,p−1]`, `b1,b2 ∈ [0,p−1]` sinh từ seed (splitmix64) | Cùng seed ⇒ cùng tham số (tái lập được). Giới hạn khóa, m ≤ 2³¹−2 để `a·k + b` < 2⁶³, không tràn `uint64_t` |
| Hàm băm thay được | `ht_hashes {h1, h2, ctx}` là con trỏ hàm | Cho phép dùng `h1 = k mod 7`, `h2 = 1 + k mod 6` của ví dụ tay để test, và dùng họ universal cho benchmark tuần 3 |
| Chaining | Mảng m con trỏ; **chèn đầu chuỗi**; xóa bằng con trỏ-tới-con-trỏ | Chèn có quét chuỗi để chặn khóa trùng |
| Day probe | Linear: bước 1; Double: bước `h2(k)`; cập nhật `s ← s + step (− m nếu ≥ m)` | Tính `h1`, `h2` **một lần** mỗi thao tác (bản demo tuần 1 gọi lại mỗi lần probe) |
| Insert (OA) | Quét đến khi gặp `EMPTY` hoặc hết m ô; nhớ **tombstone đầu tiên**; gặp khóa trùng thì `HT_DUPLICATE`; chèn vào tombstone đầu tiên nếu có | Xem 1.5 – lỗi của bản nháp tuần 1 |
| Delete (OA) | Đánh dấu `DELETED` (không trả về `EMPTY`) | Có `n` và `n_deleted` để theo dõi |
| Double hashing | `ht_init` từ chối m không nguyên tố | Điều kiện để dãy probe duyệt đủ m ô |
| Quy ước đếm | OA: số ô kiểm tra (kể cả `DELETED`); chaining: số lần so sánh khóa (chuỗi rỗng → 0) | Giữ nguyên tuần 1; trả qua tham số `size_t *cost` |
| Kiểm tra bất biến | `ht_check_invariants()`: đếm n, không trùng khóa, mỗi khóa tới được từ `h1` mà không qua ô `EMPTY`, đúng bucket, đúng `n_deleted` | Dùng trong test để bắt lỗi thiết kế |

**Build & chạy:**

```
make test        # biên dịch + chạy toàn bộ test (exit code 0 nếu PASS)
make asan        # chạy lại với -fsanitize=address,undefined
make evidence    # lưu kết quả + môi trường vào evidence/week2_test_output.txt
# không có make:  gcc -std=c11 -O2 -Wall -Wextra -o test_trace test_week1_trace.c hashtable.c && ./test_trace
```

### 1.3 Test evidence

Môi trường: gcc 13.3.0, Linux, `-std=c11 -O2 -Wall -Wextra -Wpedantic` (0 cảnh báo). Chi tiết: `evidence/week2_test_output.txt`.

| # | Test | Nội dung kiểm tra (kỳ vọng lấy từ trace tay tuần 1) | Kết quả |
|---|---|---|---|
| 1 | Chaining – trace | b0:[28], b1:[15→22], b3:[31→10], b4:[4]; so sánh khi tìm thấy 2,2,1,1,1,1 (tổng 8, TB 1.333); không thấy: tổng 6 (= α·m) | PASS |
| 2 | Linear – trace | `0:28 \| 1:22 \| 2:15 \| 3:10 \| 4:31 \| 5:4 \| 6:rỗng`; probe 1,1,2,2,2,1 (tổng 9, TB 1.5); không thấy 7+6+5+4+3+2+1 = 28 (TB 4.0) | PASS |
| 3 | Double – trace | `0:28 \| 1:22 \| 2:15 \| 3:10 \| 4:4 \| 5:31 \| 6:rỗng`; probe 1,1,2,1,3,1 (tổng 9, TB 1.5) | PASS |
| 4a/4b | Tombstone (linear/double) | Xóa 31 rồi tìm 4 (linear) / 15 (double): **vẫn thấy** (2 / 3 probe); chèn lại 31 dùng lại ô tombstone, `n_deleted` về 0 | PASS |
| 5 | Xóa sai (trả ô về `EMPTY`) | Tìm 4 / 15 **không thấy** dù khóa còn trong bảng; `ht_check_invariants` báo mã 3 | PASS |
| 6–9 | Edge case | Bảng rỗng; 1 phần tử (khóa 0, m = 1); **100 lần chèn cùng một khóa** → n = 1, xóa 1 lần là hết; bảng đầy (α = 1) → `HT_FULL`, tìm khóa vắng tốn đúng m probe; chaining với α > 1; double hashing từ chối m = 8 | PASS |
| 10 | Adversarial (cùng home slot) | 7 khóa cùng `h1`: linear tốn 28 probe, double tốn 13, chaining 21 so sánh (chuỗi dài 7); khóa cùng cả `h1`,`h2` làm double hashing suy biến thành linear (28) | PASS |
| 11 | Họ universal | p nguyên tố > max(khóa, m); a, b đúng miền; `h1 ∈ [0,m−1]`, `h2 ∈ [1,m−1]` với mọi khóa 0..1000; cùng seed → cùng tham số | PASS |
| 12 | So với oracle | 3 chiến lược × 3 không gian khóa × 3 seed × 30 000 thao tác ngẫu nhiên (chèn/xóa/tìm) so với mảng bool; kiểm tra bất biến mỗi 500 thao tác | PASS (1 625 301 kiểm tra) |

Đối chiếu chéo: output của `trace_demo.c` (tuần 1) cho đúng các số trên (8 / 9 / 9; 28; `search 17` → 2 / 4 / 5 và `search 24` → 2 / 4 / 4).

**Bất biến cần nhớ.**

- Bất biến dãy probe: nếu khóa k đang `OCCUPIED` ở vị trí probe thứ i*, thì mọi ô probe thứ 0..i*−1 của k đều khác `EMPTY`. Xóa bằng tombstone giữ bất biến này; xóa bằng `EMPTY` phá nó (test 5).
- Bất biến vòng lặp của `oa_find` / `oa_insert`: trước lần lặp i, các ô s₀..s_{i−1} đều khác `EMPTY` và không chứa k; 0 ≤ s < m.
- Không trùng khóa: mỗi khóa xuất hiện tối đa một lần trong các ô `OCCUPIED` (do insert quét đến `EMPTY` trước khi chèn).

### 1.4 Chỗ AI sai / thiếu sót đã phát hiện, và cách phát hiện

| # | Vấn đề | Cách phát hiện | Xử lý |
|---|---|---|---|
| E1 | **`oa_insert` trong `trace_demo.c` (tuần 1) không kiểm tra trùng khóa**: gặp ô `EMPTY` hoặc `DELETED` đầu tiên là ghi luôn. Chèn lại khóa 10 → xuất hiện **2 bản sao** (ô 3 và ô 4); xóa 10 một lần mà `search 10` **vẫn thấy** (bản sao "ma"). Với đề bài có yêu cầu edge case "all-duplicate", đây là lỗi thật | Khi lên kế hoạch test "toàn khóa trùng" (đề bài) và đọc lại `oa_insert` từng dòng; sau đó viết `evidence/repro_week1_dup_bug.c` tái hiện (output: `evidence/week2_ai_error_repro.txt`) | `oa_insert` mới quét đến `EMPTY`/hết m ô để loại trùng, rồi mới chèn vào tombstone đầu tiên; test 8 và test so sánh với oracle bảo vệ |
| E2 | **Báo cáo tuần 1 mô tả khác code**: báo cáo nói mỗi ô có 3 trạng thái `EMPTY/OCCUPIED/DELETED` và dùng họ universal, nhưng `trace_demo.c` dùng giá trị canh −1/−2 trong mảng `int` và `h1 = k mod 7` | Đối chiếu từng dòng báo cáo với code (đúng dạng red flag R3 trong rubric: claim ≠ code) | Lõi tuần 2 cài đúng 3 trạng thái + họ universal; `trace_demo.c` giữ nguyên làm bản minh họa hand-trace, hàm băm của nó chỉ dùng cho ví dụ nhỏ |
| E3 | **Thiếu sót trong báo cáo tuần 1**: so trung bình đo 1.333 với `1 + α/2 = 1.429`, không nói rằng công thức này là xấp xỉ cho n lớn | Dẫn xuất lại: giá trị kỳ vọng đúng với n = 6, m = 7 là 1.357 | Báo cáo tuần 2 dùng `1 + (n−1)/(2m)` để so với ví dụ nhỏ; bảng lý thuyết cho α lớn vẫn dùng `1 + α/2` |

### 1.5 Liên kết với syllabus

| Chủ đề syllabus | Dùng ở đâu trong tuần 2 |
|---|---|
| Hash functions | Họ universal `((a·k+b) mod p) mod m`; `h2 ∈ [1, m−1]` |
| Chaining vs open addressing | Ba cài đặt chạy chung giao diện và chung bộ test |
| Load factor | `ht_load`, α = n/m, `HT_FULL` khi α = 1, chaining chịu α > 1 |
| Deletion / tombstones | Trạng thái `DELETED`, test 4a/4b/5, bất biến dãy probe |
| Linked lists (L6–L7) | Chaining: chèn đầu chuỗi, xóa bằng con trỏ-tới-con-trỏ |
| Complexity (L2) | Kỳ vọng vs xấu nhất, Θ(n) khi tất cả vào một bucket, dẫn xuất ở 1.4 |

### 1.6 Teach-back (phần cá nhân)

**Hàm lõi: `oa_insert` (`hashtable.c`).**

1. `s = h1(k)`, `step = (double ? h2(k) : 1)`: ô đầu tiên và bước nhảy, tính **một lần**. Linear probing chính là double hashing với bước cố định bằng 1.
2. `first_del = NO_SLOT`: nhớ tombstone đầu tiên gặp trên dãy probe, để chèn vào đó.
3. Vòng `for i < m`: tăng `cnt` (số ô kiểm tra). Có ba trường hợp:
   - ô `EMPTY` ⇒ dãy probe kết thúc nghĩa là k chắc chắn chưa có; đặt k vào `first_del` nếu có, không thì vào ô hiện tại;
   - ô `OCCUPIED` và `key == k` ⇒ trả `HT_DUPLICATE`;
   - ô `DELETED` ⇒ ghi nhớ nếu là tombstone đầu tiên, **không dừng**, đi tiếp.
4. `s = next_slot(s, step, m)`: `s += step; if (s >= m) s -= m`. Đúng vì s < m và step ≤ m nên s + step < 2m.
5. Thoát vòng mà chưa thấy `EMPTY` (đã duyệt hết m ô): có tombstone thì chèn vào đó; không có thì bảng đầy, `HT_FULL`.

## 2. Số giờ làm việc

| Công việc | Số giờ |
|---|---|
| Thiết kế giao diện, họ băm, quy ước đếm | **3** |
| Cài đặt chaining / open addressing | **3** |
| Viết test, tái hiện trace tay, chạy sanitizer | **2** |
| Phân tích độ phức tạp, viết báo cáo | **2** |
| **Tổng tuần 2** | **10** |

## 3. Kế hoạch tuần 3

1. **Benchmark harness** `bench.c`: chọn m nguyên tố lớn (ví dụ 100 003), điền ngẫu nhiên đến α ∈ {0.25, 0.5, 0.75, 0.9, 0.99}, đo trung bình số probe/so sánh khi *tìm thấy* và *không thấy*, nhiều seed (≥ 20) để có trung bình và độ lệch chuẩn; xuất CSV vào `evidence/`.
2. **Đầu vào đa dạng và bất lợi**: khóa ngẫu nhiên, tuần tự, bội của m, nhiều khóa cùng home slot; có xóa xen kẽ để đo ảnh hưởng của tombstone.
3. **Một tối ưu thử nghiệm** (giữ hoặc bỏ theo số liệu): dọn tombstone bằng rehash khi `n_deleted` vượt ngưỡng.
4. **Ghi môi trường chạy** (CPU, OS, compiler, cờ biên dịch) và kết quả trung bình theo từng α vào `evidence/`; bảng liệt kê edge case kèm kết quả.
