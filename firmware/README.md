# Firmware Trạm thú cưng (Arduino)

| Thư mục | Nội dung |
|---|---|
| `TramThuCung/TramThuCung.ino` | **Firmware chính** (bản 18): cho ăn, hẹn giờ, cân, siêu âm, bơm nước, Bluetooth, LCD, còi, nút |
| `test_sketches/cum1_nut_coi/` | Sketch thử riêng cụm 1: nút nhấn + còi |
| `test_sketches/cum3_test_gop/` | Sketch thử gộp các cụm 1 → 7 trước khi viết firmware chính |

Dự án được làm theo từng **cụm** (module): thử riêng từng cụm phần cứng, sau đó mới gộp lại thành firmware hoàn chỉnh.

## Phần cứng đích

Vi điều khiển ATmega328P (Arduino Uno / Nano), nguồn 5 V. Sơ đồ nối dây xem [`../hardware/README.md`](../hardware/README.md).

## Thư viện cần cài

Cài trong Arduino IDE, mục **Tools → Manage Libraries**:

| Thư viện | Tác giả | Dùng cho |
|---|---|---|
| HX711 Arduino Library | Bogdan Necula | Đọc loadcell qua HX711 |
| RTClib (kèm Adafruit BusIO) | Adafruit | Đồng hồ DS3231 |
| LiquidCrystal I2C | Frank de Brabander | LCD 1602 I2C |

`Stepper`, `EEPROM`, `Wire`, `SoftwareSerial` và `avr/wdt.h` có sẵn trong Arduino IDE.

## Kiểm tra biên dịch

Firmware được biên dịch tự động bằng GitHub Actions mỗi lần push (xem [`.github/workflows/firmware.yml`](../.github/workflows/firmware.yml)).

Kết quả biên dịch cho Arduino Uno (ATmega328P), không có cảnh báo nào trong code của dự án:

| Sketch | Flash (tối đa 32 256 B) | RAM (tối đa 2 048 B) |
|---|---|---|
| `TramThuCung` | 31 518 B (97 %) | 1 628 B (79 %) |
| `cum1_nut_coi` | 3 740 B (11 %) | 210 B (10 %) |
| `cum3_test_gop` | 32 216 B (99 %) | 1 427 B (69 %) |

Firmware chính đã dùng gần hết bộ nhớ của ATmega328P. Chuỗi in ra đều được đặt trong `F()` để nằm ở Flash thay vì RAM. Nếu muốn thêm tính năng lớn, nên chuyển sang Arduino Mega hoặc ESP32.

## Nạp firmware

1. Mở `TramThuCung/TramThuCung.ino` bằng Arduino IDE.
2. **Tools → Board** chọn đúng board (Arduino Uno hoặc Nano), **Tools → Port** chọn cổng COM.
3. Nếu dùng còi chủ động thay vì còi thụ động, sửa `#define LOAI_COI` ở đầu file.
4. Bấm **Upload**.
5. Mở **Serial Monitor** (9600 baud, chọn "New Line"), gõ `HELLO` để kiểm tra.

## Hiệu chỉnh lần đầu

1. Đặt bát rỗng lên cân, gõ `TARE`.
2. Đặt vật mẫu đã biết khối lượng (ví dụ 200 g), gõ `CAL 200`.
3. Hệ số cân được lưu vào EEPROM, tắt điện không mất.
4. Các ngưỡng mức hạt (`BON_RONG_CM`, `BON_DAY_CM`) và mức nước (`NUOC_THAP`, `NUOC_CAO`) nằm ở đầu file. Hãy chỉnh lại theo số đo thực tế của bồn và bát.

Danh sách lệnh đầy đủ có ở phần chú thích đầu file `TramThuCung.ino` và trong [`../android-app/README.md`](../android-app/README.md).
