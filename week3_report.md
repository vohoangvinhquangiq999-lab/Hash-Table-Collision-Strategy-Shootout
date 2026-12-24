# Báo cáo tuần 3 – Hash Table Collision Strategy Shootout

Github: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

Tuần 3: benchmark, so với công thức Knuth, đầu vào bất lợi, một tối ưu thử nghiệm.

---

## 1. Công việc đã làm

### 1.1 Tóm tắt

- **Benchmark:** `bench.c` (lệnh `selftest`, `main`, `robust`, `churn`).
- **Tối ưu thử nghiệm:** `ht_rebuild()` dựng lại bảng open addressing để xóa hết tombstone, kèm `test_week3.c` (**1 673 325 kiểm tra, 0 lỗi**, ASan/UBSan sạch). `test_week1_trace.c` của tuần 2 không đổi, vẫn **1 626 101 kiểm tra, 0 lỗi**.
- **Kết quả chính:** (1) chaining và double hashing khớp Knuth; linear probing khớp tới α = 0.9 nhưng đo **thấp hơn** công thức ở α = 0.99. (2) Hàm băm `k mod m` có thể làm tệ đi hàng trăm lần với đầu vào có cấu trúc, họ universal thì không. (3) Xóa liên tục mà không dựng lại thì tìm khóa vắng tốn m probe; `ht_rebuild` đưa về cỡ chục probe.

### 1.2 Cách đo

- m = 100 003 (nguyên tố), 20 seed, khóa ngẫu nhiên phân biệt, họ universal, α = n/m.
- *Tìm thấy*: tìm cả n khóa đã chèn. *Không thấy*: tìm 10 000 khóa ngẫu nhiên không có trong bảng. Đơn vị: số ô kiểm tra (open addressing) / số lần so sánh khóa (chaining), như tuần 1.
- Tự kiểm tra: `./bench selftest` tái hiện đúng trace tay tuần 1 (1.333 / 1.5 / 1.5 khi tìm thấy; chaining 0.857 và linear 4.0 khi không thấy). Với open addressing, tổng probe lúc chèn phải bằng tổng probe tìm thấy; harness tự kiểm tra điều này.
- Chạy lại `./bench main` cho CSV giống từng byte (`cmp`).

### 1.3 Kết quả so với công thức Knuth (trung bình 20 seed)

| Chiến lược | α | Tìm thấy: đo | Knuth | Không thấy: đo | Knuth |
|---|---|---|---|---|---|
| Separate chaining | 0.25 | 1.125 | 1.125 | 0.252 | 0.250 |
| Separate chaining | 0.50 | 1.251 | 1.250 | 0.502 | 0.500 |
| Separate chaining | 0.75 | 1.376 | 1.375 | 0.754 | 0.750 |
| Separate chaining | 0.90 | 1.451 | 1.450 | 0.904 | 0.900 |
| Separate chaining | 0.99 | 1.495 | 1.495 | 0.994 | 0.990 |
| Linear probing | 0.25 | 1.168 | 1.167 | 1.392 | 1.389 |
| Linear probing | 0.50 | 1.501 | 1.500 | 2.506 | 2.500 |
| Linear probing | 0.75 | 2.506 | 2.500 | 8.577 | 8.500 |
| Linear probing | 0.90 | 5.506 | 5.500 | 50.469 | 50.503 |
| Linear probing | 0.99 | 45.256 | 50.502 | 3,505 | 5,001 |
| Double hashing | 0.25 | 1.151 | 1.151 | 1.335 | 1.333 |
| Double hashing | 0.50 | 1.388 | 1.386 | 2.000 | 2.000 |
| Double hashing | 0.75 | 1.850 | 1.848 | 4.005 | 4.000 |
| Double hashing | 0.90 | 2.558 | 2.558 | 9.993 | 10.000 |
| Double hashing | 0.99 | 4.648 | 4.652 | 100.0 | 100.0 |

Nhận xét:

1. **Chaining và double hashing khớp Knuth** (trong ±1%; double hashing trong ±0.15%).
2. **Linear probing khớp tới α = 0.9 (lệch ≤ 0.9%) nhưng ở α = 0.99 đo thấp hơn công thức:** tìm thấy 45.3 so với 50.5 (−10%), không thấy 3 505 so với 5 001 (−30%). Đổi m thì độ lệch đổi (linear, α = 0.99, không thấy):

   | m | Đo | Knuth | Lệch |
   |---|---|---|---|
   | 10 007 | 1 452 | 5 008 | −71.0% |
   | 100 003 | 3 505 | 5 001 | −29.9% |
   | 1 000 003 | 4 927 | 5 001 | −1.5% |

   Công thức Knuth là giới hạn khi m → ∞, còn ở α = 0.99 bảng hầu như đầy nên m hữu hạn ảnh hưởng mạnh. Số đo khớp với cách giải thích này (m lớn dần thì độ lệch co lại), nhưng em chưa chứng minh nó.
3. **Linear probing dao động theo seed rất mạnh ở α = 0.99:** "không thấy" nằm giữa 1 905 và 7 588 tùy seed, trong khi double hashing chỉ 98–102. Đây là hiện tượng primary clustering: cụm liên tiếp dễ nối vào nhau.

### 1.4 Đầu vào bất lợi

m = 1 009, α = 0.75, 20 seed. Mỗi ô là *tìm thấy / không thấy* (probe hoặc so sánh):

| Đầu vào | Hàm băm | Chaining | Linear | Double |
|---|---|---|---|---|
| khóa ngẫu nhiên | universal | 1.38 / 0.76 | 2.44 / 8.20 | 1.84 / 4.01 |
| khóa ngẫu nhiên | k mod m | 1.38 / 0.75 | 2.45 / 7.85 | 1.85 / 3.94 |
| khóa là bội của m | universal | 1.28 / 0.54 | 6.38 / 12.26 | 2.01 / 4.27 |
| khóa là bội của m | k mod m | 379 / 757 | 379 / 758 | 2.00 / 7.78 |

- Khóa là bội của m, hàm băm `k mod m`: mọi khóa có cùng `h1 = 0`, thành một chuỗi/cụm dài (khoảng 379 / 757), cả chaining và linear đều rất tệ.
- Double hashing thoát được vì `h2 = 1 + k mod (m−1)` với k = i·m cho `k mod (m−1) = i mod (m−1)`, tức bước nhảy khác nhau giữa các khóa. Với bội của m(m−1) thì cả `h1` lẫn `h2` đều trùng và double hashing suy biến thành linear (379 / 757, đã đo).
- Họ universal không gặp thảm họa nào (chaining 1.28 / 0.54 trên cùng đầu vào).

### 1.5 Tombstone và tối ưu `ht_rebuild`

**Vấn đề.** Xóa chỉ đổi ô thành `DELETED`, nên số ô `EMPTY` không bao giờ tăng. Xóa + chèn liên tục thì `EMPTY` chỉ giảm dần, và tìm khóa vắng phải đi tới khi gặp `EMPTY`, tức có thể tốn m probe.

**Tối ưu.** `ht_rebuild` chèn lại mọi khóa `OCCUPIED` vào mảng mới (dùng chính `oa_insert`, nên bất biến được giữ). Tự động gọi khi `n_deleted ≥ 50% × (m − n)`, tức khi tombstone đã chiếm nửa số ô không còn dùng được.

Thí nghiệm: m = 10 007, 10 seed, n cố định, mỗi vòng xóa 1 khóa rồi chèn 1 khóa mới, chạy 10·m vòng:

| Chiến lược | α | Không dựng lại: probe khi không thấy | Dựng lại (ngưỡng 50% số ô trống): probe khi không thấy | Chi phí cập nhật TB (đã gồm dựng lại) |
|---|---|---|---|---|
| Linear probing | 0.75 | 10,007 | 12.2 | 13.2 |
| Linear probing | 0.90 | 10,007 | 74.8 | 66.7 |
| Double hashing | 0.75 | 10,007 | 6.3 | 7.9 |
| Double hashing | 0.90 | 10,007 | 13.4 | 25.2 |

- Không dựng lại: khóa vắng tốn **10 007 = m probe** trong mọi trường hợp.
- Có dựng lại: giảm xuống 6–75 probe, và chi phí cập nhật trung bình (đã tính cả chi phí dựng lại) vẫn chỉ 8–67 probe.
- **Kết luận: GIỮ** `ht_rebuild`. Lợi ích là từ 10 007 xuống cỡ chục probe, không phải vài phần trăm.
- Lần chạy đầu em thử ngưỡng theo m (`n_deleted ≥ τ·m`). Số liệu cho thấy nó không bao giờ kích hoạt khi τ ≥ 1 − α (ví dụ α = 0.9, τ = 25%), nên đổi sang ngưỡng theo `m − n`.

### 1.6 Edge case

| Edge case | Kiểm tra bằng | Kết quả |
|---|---|---|
| Bảng rỗng; 1 phần tử (khóa 0) | test tuần 2 | PASS |
| Chèn cùng 1 khóa 100 lần | test tuần 2 | PASS (n = 1) |
| Bảng đầy → `HT_FULL`; chaining α > 1; double hashing từ chối m không nguyên tố | test tuần 2 | PASS |
| `ht_rebuild` sau khi xóa hết | test tuần 3 | PASS (mọi ô `EMPTY`) |
| `ht_rebuild` khi bảng đầy có 1 tombstone | test tuần 3 | PASS |
| `ht_rebuild` với chaining | test tuần 3 | PASS (không làm gì) |
| Khóa bội của m, của m(m−1) | `robust` | mục 1.4 |

### 1.7 Teach-back: `ht_rebuild` trên ví dụ tay

Bảng linear tuần 1 (m = 7): `0:28 | 1:22 | 2:15 | 3:10 | 4:31 | 5:4 | 6:rỗng`. Xóa 31 → ô 4 là `DELETED`; tìm 4 tốn 2 probe (qua ô 4 rồi tới ô 5).

Dựng lại: duyệt ô cũ 0..6, chèn lại từng khóa vào bảng mới:

| Khóa | Home | Ô đặt | Probe |
|---|---|---|---|
| 28 | 0 | 0 | 1 |
| 22 | 1 | 1 | 1 |
| 15 | 1 | 2 (ô 1 có 22) | 2 |
| 10 | 3 | 3 | 1 |
| 4 | 4 | 4 | 1 |

Kết quả `0:28 | 1:22 | 2:15 | 3:10 | 4:4`, tổng **6 probe**, `n_deleted = 0`. Giờ tìm 4 chỉ 1 probe; tìm 31 (vắng) tốn 3 probe. Đây là test 1 của `test_week3.c`.


### 1.8 Hạn chế

- Chỉ đếm probe, chưa đo thời gian chạy (cache, cấp phát bộ nhớ chưa được tính).
- Số liệu chạy trên một máy cloud; khóa 32-bit; họ `((a·k+b) mod p) mod m` chỉ gần universal.
- Giải thích cho lệch ở α = 0.99 (mục 1.3) mới là phù hợp với số đo, chưa chứng minh.

---

## 2. Số giờ làm việc

| Công việc | Giờ |
|---|---|
| Đọc `ht_rebuild`, `test_week3.c`, `bench.c` | 2 |
| Chạy thí nghiệm, đọc kết quả | 2 |
| Viết báo cáo, teach-back | 2 |
| **Tổng tuần 3** | 6 |

## 3. Link repo và commit

Repo: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

| # | Commit | Link |
|---|---|---|
| 1 | `add ht_rebuild` | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/7d10d5f679e77bcc637994e5cf4a3ace8c60ae4a https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/069eff981562caa05e8e74c73d71627fee2e8d62 |
| 2 | `add bench.c` | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/52ebdb0b9b088e2c34af16de2d241f45c4cb9e9e |
| 3 | `update Makefile` | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/51c5fba63edbdd8cf77901da5ebf6c0b8e1e4892 |
| 4 | `testweek3` | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/87792ec2c123cde2ec88b3307279ee0a62833519 |
| 5 | `add week3_report.md` | https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/f858505105b1e1d20e852e751b2886597a1dd446 |

Commit theo đúng thứ tự em làm, mỗi bước một commit.


## 4. Kế hoạch tuần 4

1. Tự dẫn xuất linear probing.
2. Báo cáo cuối: bài toán, thiết kế, bằng chứng test, hạn chế, nhật ký AI cả 4 tuần.
3. Dọn repo: README (cách build/chạy), `evidence/`, bỏ file thừa.
4. Luyện vấn đáp không dùng AI: tự trace tay; tập sửa trực tiếp (tự tăng kích thước bảng, đổi hàm băm); giải thích vì sao không trả ô về `EMPTY` khi xóa, vì sao m nguyên tố cho double hashing, vì sao đo thấp hơn Knuth ở α = 0.99.
