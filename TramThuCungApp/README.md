# App điều khiển Trạm thú cưng qua HC-05

App Android viết bằng Kotlin, điều khiển sketch `Documents/Arduino/cum2/cum2.ino` (bản 16).
Sketch đã nhận sẵn lệnh từ HC-05. Hãy nạp lại `cum2.ino` một lần để có bản sửa lỗi ngày 11/12/2026
(trước đó, ra lệnh bơm khi bơm đang bị khoá sẽ làm bơm chạy mãi không tự tắt).

## Chạy trên máy thật

1. Cài Android Studio từ https://developer.android.com/studio, chọn kiểu cài **Standard** (tự tải Android SDK).
2. **File > Open**, chọn thư mục `TramThuCungApp`, chờ Gradle Sync xong (lần đầu cần mạng).
   Nếu Studio báo thiếu SDK 36 thì bấm **Install missing SDK package**.
3. Trên điện thoại (Android 8.0 trở lên): **Cài đặt > Giới thiệu điện thoại**, chạm **Số bản dựng** 7 lần,
   rồi vào **Tuỳ chọn nhà phát triển**, bật **Gỡ lỗi USB**. Máy Xiaomi bật thêm **Cài đặt qua USB**.
4. Cắm cáp USB, chọn **Cho phép gỡ lỗi** trên điện thoại.
5. Cấp nguồn cho trạm. Vào **Cài đặt > Bluetooth** của điện thoại, ghép đôi với **HC-05**, mã `1234` hoặc `0000`.
6. Trong Android Studio chọn tên điện thoại ở thanh trên cùng, bấm **Run**.
7. Trong app bấm **Kết nối**, cho phép quyền **Thiết bị ở gần**, chọn HC-05.
   Đèn HC-05 đổi từ nháy nhanh sang nháy đôi chậm là đã nối.

Không dùng máy ảo: máy ảo Android không nối được tới HC-05.

## Bảng lệnh

| Nút trong app | Lệnh gửi | Trạm làm gì |
|---|---|---|
| Cho ăn (1–10 giây) | `XA 3` | Mở cửa, giữ 3 giây, đóng cửa, báo số gam |
| Mở cửa / Đóng cửa | `MO` / `DONG` | Quay −¼ / +¼ vòng |
| Giũ hạt kẹt | `GOKET` | Mở rồi đóng nhanh |
| Quay ±¼ vòng | `QUAY 1` / `QUAY -1` | Căn chỉnh động cơ (tự gõ được từ -4 đến 4) |
| Bơm nước (1–10 giây) | `BOM 3` | Bơm 3 giây, tự tắt khi phao báo hết nước |
| Tự bơm khi bát cạn | `AUTO` / `PAUSE` | Bật / tắt bơm tự động |
| Mở khoá bơm | `MOKHOA` | Xoá khoá sau lỗi tắc ống |
| **DỪNG** | `STOP` | Tắt bơm, đóng cửa, ngắt động cơ |
| Cập nhật | `KC` | Đo siêu âm và gửi toàn bộ số liệu |
| Trừ bì | `TARE` | Đặt bát rỗng = 0 g |
| Hiệu chuẩn | `CAL 200` | Tính hệ số cân theo vật mẫu 200 g |
| Xem giờ / Nhiệt độ | `TIME` / `TEMP` | Đọc DS3231 |
| Đặt giờ theo điện thoại | `T 2026 12 10 16 30 0` | Chỉnh DS3231 |
| Thử còi | `BEEP` | Kêu 0,3 giây |
| Tự động khi vừa nối | `HELLO`, `KC` | Kiểm tra trạm có trả lời không |
| Ô lệnh tự gõ | `NUOC`, `PHAO`, `CAN`, `XEM`… | Xem từng cảm biến, bật / tắt tự gửi số liệu |

## Cấu trúc code

| File | Nhiệm vụ |
|---|---|
| `Lenh.kt` | Tất cả câu lệnh, và cách nhận biết mỗi lệnh đã chạy xong |
| `KetNoiHC05.kt` | Mở socket Bluetooth SPP, gửi chữ, đọc từng dòng |
| `TramViewModel.kt` | Kết nối, gửi lệnh có xác nhận, dừng khẩn cấp |
| `TrangThaiTram.kt` | Đổi các dòng Arduino gửi về thành số liệu |
| `MainActivity.kt` | Giao diện, quyền Bluetooth, gắn nút với lệnh |

Cách gửi một lệnh: app gửi `\nXA 3\n`, trạm in lại `> XA 3`. Thấy dòng đó app mới coi là lệnh đã tới.
Nếu lệnh bị nhiễu (trạm trả `ERR`), app gửi lại. Nếu trạm im lặng, app **không** tự gửi lại, vì lệnh có thể
đã chạy và gửi lại sẽ cho ăn hai lần.

## Điều cần biết khi dùng

- Khi đang **cho ăn**, Arduino chỉ xử lý STOP sau khi chu trình mở, giữ, đóng cửa chạy xong. Lúc bơm, STOP có tác dụng ngay.
- `XA 5` cũng đổi thời gian mở cửa của nút nhấn trên trạm thành 5 giây, tới khi trạm khởi động lại.
- Số liệu tự cập nhật mỗi 5 giây nếu chân STATE của HC-05 đã nối vào A3.
- HC-05 chỉ nhận một máy mỗi lúc: thoát Serial Bluetooth Terminal trước khi nối bằng app.

## Lỗi thường gặp

| Hiện tượng | Cách xử lý |
|---|---|
| Không nối được | Đèn HC-05 phải đang nháy nhanh. Ngắt app khác, hoặc bỏ ghép đôi rồi ghép lại |
| Nối được nhưng "Trạm không phản hồi" | Kiểm tra TXD → D10, RXD ← D11 qua phân áp, GND chung, HC-05 ở 9600 baud |
| Trả về chữ lạ | Sai baud: HC-05 phải là 9600 |
| Không thấy số liệu tự nhảy | Kiểm tra dây STATE → A3, hoặc gõ lệnh `XEM` để bật lại |
