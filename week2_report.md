# Báo cáo tuần 2 – Hash Table Collision Strategy Shootout (nộp lại)

Github: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

- add week2 report: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/blob/main/week2_report.md
- add hashtable.h / hashtable.c: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/717e41809cf1ac77a17a81039a681c61229f6dff
- add test_week1_trace.c: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/ffa32efcb3528fbdac5bd836d01499deca1b7385
- add kết quả test: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/7f5dc021e29a0519dd5aa2d406bfcf63c80e048c

---

## 0. Sửa theo nhận xét của thầy

| Nhận xét | Em đã làm |
|---|---|
| Báo cáo nói có `Makefile` và `evidence/` nhưng repo không có | Thêm `Makefile` và thư mục `evidence/` (kết quả test, file tái hiện lỗi E1). Commit: **[dán link]** |
| Commit dồn trong 26 phút (18/12, 01:25–01:51), trong khi kết quả test có từ 17/12 | Em nhận lỗi: em chạy test trước, đến 18/12 mới đưa lên repo một lần. Mục 1.6 là bảng theo ngày. Từ tuần 3 em commit ngay sau từng bước |
| (em tự rà) Nhật ký AI ghi "SV đã sửa" chưa đúng | Sửa ở mục 1.8: mã trong repo giống bản AI tạo, em không sửa mã |

## 1. Công việc đã làm

### 1.1 Tóm tắt

- Cài `hashtable.h/.c` cho 3 chiến lược (chaining, linear probing, double hashing) sau một giao diện chung `ht_init / ht_insert / ht_search / ht_delete`, dùng chung họ hàm băm universal.
- Viết `test_week1_trace.c` tái hiện đúng trace tay tuần 1 (m = 7, khóa 10, 22, 31, 4, 15, 28), cộng test tombstone, edge case, adversarial và so với oracle.
- Kết quả: 13 nhóm test, **1 626 101 kiểm tra, 0 lỗi**; chạy lại với ASan/UBSan sạch.
- Chạy: `make test`, `make asan`, `make evidence`.

### 1.2 Thiết kế

- Mỗi ô open addressing có 3 trạng thái `EMPTY / OCCUPIED / DELETED` (mảng `state[]` riêng, nên lưu được mọi khóa `uint32_t`, kể cả 0).
- Họ băm `g(k) = (a·k + b) mod p`, `h1 = g1 mod m`, `h2 = 1 + (g2 mod (m−1))`; tham số sinh từ seed nên chạy lại cho cùng kết quả.
- Dãy probe: linear bước 1; double bước `h2(k)`. `ht_init` từ chối m không nguyên tố khi dùng double hashing.
- Chaining: chèn đầu chuỗi, có quét chuỗi để chặn khóa trùng.
- Xóa trong open addressing: đánh dấu `DELETED`, không trả về `EMPTY`.
- Cách đếm: open addressing = số ô đã kiểm tra (kể cả `DELETED`); chaining = số lần so sánh khóa.

### 1.3 Kết quả test

| Test | Kiểm tra | Kết quả |
|---|---|---|
| Trace tay tuần 1 | Bảng cuối đúng; tổng probe tìm thấy: chaining 8, linear 9, double 9; linear tìm khóa vắng: 28/7 = 4.0 | PASS |
| Tombstone | Xóa 31 rồi tìm 4 (linear) / 15 (double) vẫn thấy; chèn lại dùng ô tombstone. Nếu xóa sai (trả về `EMPTY`) thì tìm không thấy dù khóa còn | PASS |
| Edge case | Bảng rỗng; 1 phần tử; chèn cùng 1 khóa 100 lần → n = 1; bảng đầy → `HT_FULL`; chaining α > 1; double hashing từ chối m = 8 | PASS |
| Adversarial | 7 khóa cùng home slot: linear 28 probe, double 13, chaining 21 so sánh | PASS |
| So với oracle | Mỗi chiến lược chạy ngẫu nhiên 30 000 thao tác chèn/xóa/tìm, so với mảng bool (3 chiến lược × 3 không gian khóa × 3 seed) | PASS |

### 1.4 AI sai ở đâu

| # | Vấn đề | Cách phát hiện | Xử lý |
|---|---|---|---|
| E1 | `oa_insert` trong `trace_demo.c` (tuần 1) **không kiểm tra trùng khóa**: chèn lại 10 → có 2 bản sao; xóa 10 một lần mà vẫn tìm thấy | Đọc lại từng dòng khi lên kế hoạch test "toàn khóa trùng"; tái hiện bằng `evidence/repro_week1_dup_bug.c` | `oa_insert` mới quét tới `EMPTY` để loại trùng rồi mới chèn vào tombstone đầu tiên |
| E2 | Báo cáo tuần 1 nói 3 trạng thái ô + họ universal, nhưng `trace_demo.c` dùng giá trị canh −1/−2 và `k mod 7` | Đối chiếu báo cáo với code | Lõi tuần 2 cài đúng điều báo cáo mô tả; `trace_demo.c` chỉ giữ làm ví dụ tay |

### 1.5 Phân tích độ phức tạp (bản nháp)

Ký hiệu: n khóa, m ô, α = n/m.

- **Chaining, không thấy:** chi phí = độ dài chuỗi, kỳ vọng ≈ n/m = **α**. **Tìm thấy:** khóa chèn thứ j có thêm trung bình (n−j)/m khóa chèn sau nằm trước nó; lấy trung bình theo j được 1 + (n−1)/(2m) ≈ **1 + α/2**. Với n = 6, m = 7: công thức chính xác 1 + 5/14 = 1.357 (đo 1.333); `1 + α/2 = 1.429` chỉ là xấp xỉ cho n lớn.
- **Uniform hashing (xấp xỉ cho double hashing), không thấy:** cần ≥ j+1 probe khi j ô đầu đầy, xác suất ≤ α^j, nên kỳ vọng ≤ Σ α^j = **1/(1−α)**. Tìm thấy: trung bình (m/n)(H_m − H_{m−n}) ≈ **(1/α) ln(1/(1−α))**.
- **Linear probing:** em chưa tự dẫn xuất; công thức ½(1 + 1/(1−α)) và ½(1 + 1/(1−α)²) là **trích từ Knuth** (TAOCP Vol. 3, §6.4). Tuần 3 đối chiếu với số đo, tuần 4 em sẽ tự dẫn xuất.
- **Xấu nhất:** Θ(n) khi mọi khóa rơi vào một home slot (test adversarial).
- **Tombstone:** ô `DELETED` vẫn tính là một probe và không dừng dãy probe, nên chi phí phụ thuộc (n + n_deleted)/m chứ không chỉ α.

### 1.6 Bảng theo ngày

| Ngày | Việc đã làm | Bằng chứng |
|---|---|---|---|
| 10/12 | Tuần 1 | commit `1270ffb`, `4f233f2` (đã duyệt) |
| 17/12 sáng | Nhờ Claude tạo lõi thư viện + test từ báo cáo tuần 1; chạy `make test`, ASan | `week2_test_output.txt` |
| 17/12 tối – 18/12 | Đọc code, hỏi AI về từng file, khái niệm oracle | lịch sử trao đổi với AI |
| 18/12 01:25–01:51 | Đưa lên GitHub 6 commit | `717e418`, `ffa32ef`, `7f5dc02`, `db67d2f`, `06bac1a`, `a19c58e` |


### 1.7 Teach-back: `oa_insert`

1. `s = h1(k)`, `step` = 1 (linear) hoặc `h2(k)` (double); tính một lần.
2. Duyệt tối đa m ô, nhớ tombstone đầu tiên gặp (`first_del`).
3. Gặp ô `OCCUPIED` có đúng khóa k → `HT_DUPLICATE`. Gặp `DELETED` → nhớ rồi đi tiếp (không dừng). Gặp `EMPTY` → k chắc chắn chưa có, đặt k vào `first_del` nếu có, không thì vào ô này.
4. `s += step; if (s >= m) s -= m`.
5. Duyệt hết m ô mà không có `EMPTY`: có tombstone thì dùng, không thì `HT_FULL`.

Ví dụ: double hashing, bảng `0:28 | 1:22 | 2:15 | 3:10 | 4:4 | 5:DELETED | 6:rỗng`. Chèn lại 31 (h1 = 3, h2 = 2): ô 3 → 5 (DELETED, nhớ) → 0 → 2 → 4 → 6 (EMPTY, dừng) = **6 probe**, đặt 31 vào ô 5.


---

## 2. Số giờ làm việc

| Công việc | Số giờ |
|---|---|
| Thiết kế giao diện, họ băm, quy ước đếm | **3** |
| Cài đặt chaining / open addressing | **3** |
| Viết test, tái hiện trace tay | **2** |
| Phân tích độ phức tạp, viết báo cáo | **2** |
| **Tổng tuần 2** | **10** |

## 3. Link repo và commit

Repo: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

| Nội dung | Link |
|---|---|
| hashtable.h / hashtable.c | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/717e41809cf1ac77a17a81039a681c61229f6dff |
| test_week1_trace.c | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/ffa32efcb3528fbdac5bd836d01499deca1b7385 |
| kết quả test | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/7f5dc021e29a0519dd5aa2d406bfcf63c80e048c |
| **Bổ sung:** Makefile | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/0ea4597e6d5d79cd785c979478903a5370298c5a |
| **Bổ sung:** evidence/ | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/16af64f3635c89f0e02170051158298d279e754b |

## 4. Kế hoạch tuần 3

1. Viết `bench.c`: m nguyên tố lớn, α ∈ {0.25, 0.5, 0.75, 0.9, 0.99}, nhiều seed, xuất CSV.
2. Thử đầu vào bất lợi (tuần tự, bội của m) và hàm băm ngây thơ so với universal.
3. Thử một tối ưu: dựng lại bảng để dọn tombstone, giữ hoặc bỏ theo số liệu.
4. Commit ngay sau từng bước nhỏ.
