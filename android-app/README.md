# App điều khiển Trạm thú cưng qua HC-05

App Android viết bằng Kotlin, điều khiển firmware [`firmware/TramThuCung/TramThuCung.ino`](../firmware/TramThuCung/TramThuCung.ino) (bản 17 trở lên).
Hãy nạp firmware này một lần để có hẹn giờ cho ăn và bản sửa lỗi ngày 11/12/2026
(trước đó, ra lệnh bơm khi bơm đang bị khoá sẽ làm bơm chạy mãi không tự tắt).

## Chạy trên máy thật

1. Cài Android Studio từ https://developer.android.com/studio, chọn kiểu cài **Standard** (tự tải Android SDK).
2. **File > Open**, chọn thư mục `android-app` trong repo, chờ Gradle Sync xong (lần đầu cần mạng).
   Nếu Studio báo thiếu SDK 36 thì bấm **Install missing SDK package**.
3. Trên điện thoại (Android 8.0 trở lên): **Cài đặt > Giới thiệu điện thoại**, chạm **Số bản dựng** 7 lần,
   rồi vào **Tuỳ chọn nhà phát triển**, bật **Gỡ lỗi USB**. Máy Xiaomi bật thêm **Cài đặt qua USB**.
4. Cắm cáp USB, chọn **Cho phép gỡ lỗi** trên điện thoại.
5. Cấp nguồn cho trạm. Vào **Cài đặt > Bluetooth** của điện thoại, ghép đôi với **TramThuCung** (tên gốc của module là HC-05), mã `1234` hoặc `0000`.
6. Trong Android Studio chọn tên điện thoại ở thanh trên cùng, bấm **Run**.
7. Trong app bấm **Kết nối**, cho phép quyền **Thiết bị ở gần**, chọn TramThuCung.
   Đèn HC-05 đổi từ nháy nhanh sang nháy đôi chậm là đã nối.

Không dùng máy ảo: máy ảo Android không nối được tới HC-05.

## Bảng lệnh

| Nút trong app | Lệnh gửi | Trạm làm gì |
|---|---|---|
| Cho ăn (1–10 giây) | `XA 3` | Mở cửa, giữ 3 giây, đóng cửa, báo số gam |
| Thêm giờ cho ăn | `HEN 1 7 30 3 1` | Ô số 1: 07:30, mở cửa 3 giây, bật (số cuối `0` = tắt tạm) |
| Xoá giờ cho ăn | `HEN 1 0 0 0 0` | Xoá ô số 1 |
| Mở cửa / Đóng cửa | `MO` / `DONG` | Quay −¼ / +¼ vòng |
| Giũ hạt kẹt | `QUAY 1` rồi `QUAY -1` | Quay +¼ vòng, chờ xong rồi quay −¼ vòng |
| Quay ±¼ vòng | `QUAY 1` / `QUAY -1` | Căn chỉnh động cơ (tự gõ được từ -4 đến 4) |
| Bơm nước (1–10 giây) | `BOM 3` | Bơm 3 giây, tự tắt khi phao báo hết nước |
| Tự bơm khi bát cạn | `AUTO` / `PAUSE` | Bật / tắt bơm tự động |
| Mở khoá bơm | `MOKHOA` | Cho phép bơm lại sau khi trạm tự khoá (xem bên dưới) |
| **DỪNG** | `STOP` | Tắt bơm, đóng cửa, ngắt động cơ |
| Cập nhật | `KC`, `HEN` | Đo siêu âm, gửi toàn bộ số liệu và lịch cho ăn |
| Trừ bì | `TARE` | Đặt bát rỗng = 0 g |
| Hiệu chuẩn | `CAL 200` | Tính hệ số cân theo vật mẫu 200 g |
| Xem giờ / Nhiệt độ | `TIME` / `TEMP` | Đọc DS3231 |
| Đặt giờ theo điện thoại | `T 2026 12 10 16 30 0` | Chỉnh DS3231 |
| Thử còi | `BEEP` | Kêu 0,3 giây |
| Tự động khi vừa nối | `HELLO`, `KC`, `HEN` | Kiểm tra trạm có trả lời không, lấy số liệu và lịch |
| Ô lệnh tự gõ | `NUOC`, `PHAO`, `CAN`, `XEM`, `GOKET`… | Xem từng cảm biến, bật / tắt tự gửi số liệu |

## Cấu trúc code

| File | Nhiệm vụ |
|---|---|
| `Lenh.kt` | Tất cả câu lệnh, và cách nhận biết mỗi lệnh đã chạy xong |
| `KetNoiHC05.kt` | Mở socket Bluetooth SPP, gửi chữ, đọc từng dòng |
| `TramViewModel.kt` | Kết nối, gửi lệnh có xác nhận, giũ kẹt, sửa lịch, dừng khẩn cấp |
| `HenGio.kt` | Một giờ cho ăn: đọc dòng lịch của trạm, chọn ô nhớ |
| `TrangThaiTram.kt` | Đổi các dòng Arduino gửi về thành số liệu |
| `MainActivity.kt` | Giao diện, quyền Bluetooth, gắn nút với lệnh |

Cách gửi một lệnh: app gửi `\nXA 3\n`, trạm in lại `> XA 3`. Thấy dòng đó app mới coi là lệnh đã tới.
Nếu lệnh bị nhiễu (trạm trả `ERR`), app gửi lại. Nếu trạm im lặng, app **không** tự gửi lại, vì lệnh có thể
đã chạy và gửi lại sẽ cho ăn hai lần.

## Hẹn giờ cho ăn

Lịch lưu trong EEPROM của Arduino và chạy theo đồng hồ DS3231, nên trạm tự cho ăn mà **không cần điện thoại**.
Cần nạp `TramThuCung.ino` **bản 17** trở lên.

Trong app: kết nối, bấm **Thêm giờ cho ăn**, chọn giờ rồi chọn số giây mở cửa. Mỗi giờ lặp lại hằng ngày, tắt tạm
bằng công tắc. Khi thêm giờ, app cũng chỉnh đồng hồ của trạm theo điện thoại.

- Tối đa 6 giờ. Thêm một giờ đã có thì chỉ đổi số giây.
- Mất điện không mất lịch. Nếu đúng phút hẹn mà trạm mất điện thì bữa đó bị bỏ qua, không cho ăn bù.
- DS3231 cần pin cúc áo còn tốt. Hết pin thì sau mỗi lần mất điện, đồng hồ quay về giờ nạp sketch và lịch chạy sai giờ.
  Khi đó thay pin, rồi bấm **Đặt giờ theo điện thoại**.
- Cân bị lỗi thì trạm vẫn cho ăn theo lịch, chỉ không báo được số gam.

## Bơm bị khoá là gì

Ở chế độ tự bơm, nếu bơm chạy 8 giây mà nước trong bát không lên, trạm cho rằng ống bị tắc, bị tuột hoặc bơm hỏng.
Trạm tắt bơm và **khoá** lại, từ chối mọi lệnh bơm. Kiểm tra ống và bơm xong mới bấm **Mở khoá bơm**
(hoặc giữ nút trên trạm 10 giây). Tắt nguồn trạm rồi bật lại cũng làm mất khoá.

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
| "Trạm chưa có chức năng hẹn giờ" | Arduino còn chạy bản cũ: nạp lại `TramThuCung.ino` (bản 17 trở lên) |
| Trả về chữ lạ | Sai baud: HC-05 phải là 9600 |
| Không thấy số liệu tự nhảy | Kiểm tra dây STATE → A3, hoặc gõ lệnh `XEM` để bật lại |
