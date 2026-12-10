# Báo cáo tuần 1 – Hash Table Collision Strategy Shootout

Github: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout

Add week1_report: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/4f233f26837c06630380eb17b665e243e08136cb

Add trace_demo.c: https://github.com/vohoangvinhquangiq999-lab/Hash-Table-Collision-Strategy-Shootout/commit/1270ffb343e24bb78536943cbf0ccb48bf0f6863

## 1. Phát biểu lại bài toán

Mục tiêu của đồ án là **kiểm chứng lý thuyết bằng thực nghiệm**: Knuth (TAOCP Vol. 3, §6.4) đưa ra công thức
cho số lần kiểm tra trung bình của các cách xử lý va chạm khác nhau theo hệ số tải α = n/m
(n = số khóa, m = số ô)

## 2. Hướng tiếp cận & cấu trúc dữ liệu

| Quyết định | Lựa chọn | Lý do |
|---|---|---|
| Ngôn ngữ | C (lõi + benchmark), Python/matplotlib để vẽ | C cho phép kiểm soát bộ nhớ và đếm probe chính xác; đã quen từ các lab DSA |
| Kích thước bảng m | **Số nguyên tố** | Với double hashing, nếu m nguyên tố thì mọi bước nhảy h2 ∈ [1, m−1] đều nguyên tố cùng nhau với m ⇒ dãy probe duyệt hết m ô |
| Họ hàm băm | Universal: h(k) = ((a·k + b) mod p) mod m, p nguyên tố > khóa lớn nhất, a ∈ [1,p−1], b ∈ [0,p−1] ngẫu nhiên | Chung một họ cho cả 3 chiến lược; h1, h2 lấy độc lập từ họ; đổi seed để chạy nhiều lần |
| h2 (double hashing) | h2(k) = 1 + (g(k) mod (m−1)), g lấy từ họ trên | Không bao giờ bằng 0 |
| Chaining | Mảng m con trỏ, mỗi bucket là danh sách liên kết đơn | Tái sử dụng kiến thức danh sách liên kết (L6–L7); α có thể > 1 nhưng ở đồ án chỉ ≤ 0.99 |
| Open addressing | Mảng m ô, mỗi ô có 3 trạng thái: `EMPTY`, `OCCUPIED`, `DELETED` | Tombstone giữ cho dãy probe không bị đứt khi xóa |
| Quy ước đếm | Open addressing: **số ô được kiểm tra** (kể cả ô DELETED). Chaining: **số lần so sánh khóa** | Cố định trước để so sánh với công thức Knuth nhất quán |

### Công thức lý thuyết sẽ đối chiếu

| Chiến lược | Tìm thấy (Cn) | Không thấy (C′n) |
|---|---|---|
| Separate chaining | 1 + α/2 | α |
| Linear probing | (1/2) · (1 + 1/(1−α)) | (1/2) · (1 + 1/(1−α)²) |
| Double hashing (xấp xỉ *uniform hashing*) | (1/α) · ln(1/(1−α)) | 1/(1−α) |

Giá trị lý thuyết tại các α cần đo:

| α | Chain – thấy | Chain – không | Linear – thấy | Linear – không | Double – thấy | Double – không |
|---|---|---|---|---|---|---|
| 0.25 | 1.125 | 0.250 | 1.167 | 1.389 | 1.151 | 1.333 |
| 0.50 | 1.250 | 0.500 | 1.500 | 2.500 | 1.386 | 2.000 |
| 0.75 | 1.375 | 0.750 | 2.500 | 8.500 | 1.848 | 4.000 |
| 0.90 | 1.450 | 0.900 | 5.500 | 50.50 | 2.558 | 10.00 |
| 0.99 | 1.495 | 0.990 | 50.50 | 5000.5 | 4.652 | 100.0 |

## 3. Ví dụ trace tay (m = 7, 6 khóa)

Khóa chèn theo thứ tự: **10, 22, 31, 4, 15, 28**. m = 7 ⇒ α = 6/7 ≈ 0.857.
h1(k) = k mod 7, h2(k) = 1 + (k mod 6).

| k | h1 | h2 |
|---|---|---|
| 10 | 3 | 5 |
| 22 | 1 | 5 |
| 31 | 3 | 2 |
| 4 | 4 | 5 |
| 15 | 1 | 4 |
| 28 | 0 | 5 |


### 3.1 Separate chaining (chèn vào đầu chuỗi)

| Bước | Khóa | Bucket | Trạng thái sau khi chèn |
|---|---|---|---|
| 1 | 10 | 3 | b3: [10] |
| 2 | 22 | 1 | b1: [22] |
| 3 | 31 | 3 | b3: [31 → 10] |
| 4 | 4 | 4 | b4: [4] |
| 5 | 15 | 1 | b1: [15 → 22] |
| 6 | 28 | 0 | b0: [28] |

Kết quả: b0:[28], b1:[15→22], b2:[], b3:[31→10], b4:[4], b5:[], b6:[].
Số so sánh khi tìm thấy: 10→2, 22→2, 31→1, 4→1, 15→1, 28→1 ⇒ tổng 8, **trung bình 1.333**
(công thức 1 + α/2 = 1.429).
Không thấy, trung bình qua 7 bucket: tổng độ dài chuỗi 6 / 7 = **0.857 = α**.

### 3.2 Linear probing

| Bước | Khóa | Dãy ô thử | Ô đặt | Probe |
|---|---|---|---|---|
| 1 | 10 | 3 | 3 | 1 |
| 2 | 22 | 1 | 1 | 1 |
| 3 | 31 | 3 (có 10) → 4 | 4 | 2 |
| 4 | 4 | 4 (có 31) → 5 | 5 | 2 |
| 5 | 15 | 1 (có 22) → 2 | 2 | 2 |
| 6 | 28 | 0 | 0 | 1 |

Bảng: `0:28 | 1:22 | 2:15 | 3:10 | 4:31 | 5:4 | 6:rỗng`.
Cụm liên tiếp ở ô 0–5 là minh họa **primary clustering**: khóa 4 có home là ô 4 nhưng phải nằm ở ô 5 vì 31 (home 3) đã lấn sang ô 4.
Tìm thấy: tổng 9 probe ⇒ **1.5**. Không thấy (trung bình qua 7 home slot): 7+6+5+4+3+2+1 = 28 ⇒ **4.0**.

### 3.3 Double hashing

| Bước | Khóa | Dãy ô thử (h1 + i·h2 mod 7) | Ô đặt | Probe |
|---|---|---|---|---|
| 1 | 10 | 3 | 3 | 1 |
| 2 | 22 | 1 | 1 | 1 |
| 3 | 31 | 3 (có 10) → (3+2)=5 | 5 | 2 |
| 4 | 4 | 4 | 4 | 1 |
| 5 | 15 | 1 (có 22) → (1+4)=5 (có 31) → (1+8) mod 7 = 2 | 2 | 3 |
| 6 | 28 | 0 | 0 | 1 |

Bảng: `0:28 | 1:22 | 2:15 | 3:10 | 4:4 | 5:31 | 6:rỗng`. Tìm thấy: tổng 9 probe ⇒ **1.5**.
Khóa 31 và 4 có cùng nhóm đụng độ ban đầu nhưng khác bước nhảy, nên 4 không còn bị đẩy lệch như ở linear probing.

