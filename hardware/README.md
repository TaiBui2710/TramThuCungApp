# Phần cứng

## Linh kiện

| Cụm | Linh kiện | Nhiệm vụ |
|---|---|---|
| Điều khiển | Arduino Uno / Nano (ATmega328P) | Vi điều khiển trung tâm |
| 1 | Nút nhấn, còi | Cho ăn / bơm / mở khoá bằng tay, báo bằng âm thanh |
| 2 | LCD 1602 I2C, RTC DS3231 | Hiển thị trạng thái, đồng hồ cho lịch hẹn giờ |
| 3 | Bluetooth HC-05 | Giao tiếp với app Android (SPP, 9600 baud) |
| 4 | Siêu âm HC-SR04, cảm biến mực nước (analog), phao | Đo mức hạt trong bồn, mức nước trong bát, nước trong khay |
| 5 | Loadcell + HX711 | Cân số gam hạt rơi xuống bát |
| 6 | Động cơ bước + driver ULN2003 | Mở / đóng cửa xả hạt (2048 bước/vòng) |
| 7 | Bơm mini 5 V + MOSFET IRLZ44N | Bơm nước vào bát |
| Nguồn | Adapter 5 V | Cấp nguồn động lực cho bơm và động cơ (GND chung với Arduino) |

## Sơ đồ nối dây

| Linh kiện | Chân linh kiện | Arduino |
|---|---|---|
| Nút nhấn | 1 chân / chân còn lại | D2 / GND |
| Còi | + / − | A2 / GND |
| HC-05 | TXD | D10 |
| HC-05 | RXD | D11 qua phân áp 10k/20k (5 V → 3,3 V) |
| HC-05 | STATE | A3 |
| DS3231 và LCD I2C | SDA / SCL | A4 / A5 |
| HC-SR04 | Trig / Echo | D6 / D7 |
| Cảm biến mực nước | S | A0 |
| Phao | 1 dây / dây còn lại | A1 / GND (nổi = HIGH = còn nước) |
| HX711 | DT / SCK | D4 / D5 |
| Loadcell → HX711 | đỏ / đen / trắng / xanh | E+ / E− / A− / A+ |
| ULN2003 | IN1 / IN2 / IN3 / IN4 | D8 / D9 / D12 / D13 |
| MOSFET IRLZ44N | G | D3 (điện trở 10k từ G xuống GND) |
| Bơm | đỏ / đen | +5 V adapter / chân D của MOSFET |

Lưu ý:
- Chân RXD của HC-05 chạy ở mức 3,3 V, nên bắt buộc phải có cầu phân áp.
- Động cơ và bơm lấy nguồn từ adapter riêng, **không** lấy từ chân 5 V của Arduino.

<!-- Thêm sơ đồ nguyên lý và ảnh mạch thật vào thư mục này, ví dụ:
![Sơ đồ nguyên lý](so_do_nguyen_ly.png)
![Mạch thật](mach_that.jpg)
-->
