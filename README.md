# 🐾 Trạm thú cưng thông minh: Arduino + App Android

Trạm tự động **cho ăn theo lịch** và **cấp nước** cho thú cưng, theo dõi lượng hạt và nước bằng cảm biến, điều khiển qua **app Android tự viết** bằng Bluetooth HC-05.

> *Smart pet feeding & watering station. ATmega328P firmware (C/C++) with scheduled feeding, load-cell weighing, ultrasonic level sensing and pump safety interlocks, plus a native Android app (Kotlin, Coroutines, StateFlow) talking to the device over Bluetooth SPP.*

![Arduino](https://img.shields.io/badge/Arduino-ATmega328P-00979D?logo=arduino&logoColor=white)
![C++](https://img.shields.io/badge/Firmware-C%2FC%2B%2B-00599C?logo=cplusplus&logoColor=white)
![Kotlin](https://img.shields.io/badge/App-Kotlin-7F52FF?logo=kotlin&logoColor=white)
![Bluetooth](https://img.shields.io/badge/Bluetooth-HC--05%20SPP-0082FC?logo=bluetooth&logoColor=white)
[![Build firmware](https://github.com/TaiBui2710/TramThuCungApp/actions/workflows/firmware.yml/badge.svg)](https://github.com/TaiBui2710/TramThuCungApp/actions/workflows/firmware.yml)

## Demo

<!-- Bỏ dấu ghi chú dòng dưới sau khi thêm ảnh vào docs/images/
![Trạm thú cưng](docs/images/tram.jpg)
![App Android](docs/images/app.jpg)
-->
<!-- Video demo: [Xem trên YouTube](https://youtu.be/...) -->

## Tính năng

**Cho ăn**
- Cho ăn bằng nút trên trạm, bằng app, hoặc **tự động theo lịch** (tối đa 6 giờ/ngày, lưu EEPROM, chạy theo RTC DS3231). Trạm **không cần điện thoại** vẫn cho ăn đúng giờ.
- Cửa xả hạt dùng động cơ bước. Sau mỗi lần cho ăn, **loadcell + HX711 cân số gam** hạt đã rơi xuống bát.
- Cảm biến siêu âm đo mức hạt trong bồn (lấy trung vị 5 lần đo) và cảnh báo khi sắp hết. **Hết hạt thì không mở cửa.**

**Cấp nước**
- Tự bơm khi bát cạn, dựa theo cảm biến mực nước.
- Phao báo **khay hết nước thì không bơm**, tránh bơm chạy khô.
- **Phát hiện tắc ống / hỏng bơm**: bơm 8 giây mà mực nước không tăng thì tự tắt và **khoá bơm** cho tới khi người dùng mở khoá.

**App Android**
- Kết nối HC-05, xem số liệu cập nhật mỗi 5 giây, cho ăn, bơm, sửa lịch hẹn giờ, đồng bộ giờ theo điện thoại, hiệu chuẩn cân, nút **DỪNG** khẩn cấp.

## Kiến trúc hệ thống

```mermaid
flowchart LR
    subgraph App["App Android (Kotlin)"]
        UI[MainActivity] --> VM[TramViewModel]
        VM --> BT[KetNoiHC05<br/>Bluetooth SPP]
    end
    BT <-->|lệnh văn bản, 9600 baud| HC05[HC-05]
    subgraph Tram["Trạm (Arduino ATmega328P)"]
        HC05 --> MCU[Firmware TramThuCung.ino]
        MCU --> M[Động cơ bước + ULN2003<br/>cửa xả hạt]
        MCU --> P[MOSFET + bơm nước]
        MCU --> LCD[LCD 1602 I2C]
        RTC[DS3231 RTC] --> MCU
        HX[Loadcell + HX711] --> MCU
        US[HC-SR04 mức hạt] --> MCU
        WS[Cảm biến nước + phao] --> MCU
        BTN[Nút nhấn + còi] <--> MCU
    end
```

## Điểm kỹ thuật đáng chú ý

| Vấn đề gặp phải | Cách giải quyết |
|---|---|
| Bơm và động cơ gây nhiễu, LCD hiện chữ rác, bus I2C bị treo | Đặt timeout cho I2C. Khi bus kẹt thì **giải phóng bằng 9 xung SCL** rồi tạo điều kiện STOP. Tự khởi tạo lại LCD sau mỗi lần bơm/quay và định kỳ 30 giây |
| Chương trình có thể bị treo do nhiễu | **Watchdog 4 giây** tự khởi động lại. Các vòng chờ dài đều gọi `wdt_reset()` |
| Phao rung khi bơm làm tín hiệu nhảy liên tục | Lọc nhiễu: chỉ đổi trạng thái khi tín hiệu ổn định đủ 800 ms |
| Cân bị trôi và dao động quanh 0 | Lọc trung vị, vùng chết ±2,5 g, tự về 0 khi đứng yên 3 giây trong khoảng ±5 g. Hệ số hiệu chuẩn lưu EEPROM. Phát hiện đứt dây loadcell khi giá trị bão hoà |
| Lệnh Bluetooth có thể bị nhiễu hoặc mất | Giao thức có **xác nhận (echo)**: trạm in lại `> LỆNH`. App chỉ gửi lại khi trạm trả `ERR`, **không** gửi lại khi trạm im lặng, để tránh cho ăn hai lần |
| Vòng lặp chính không được dừng | Còi, đọc cân, phao, bơm đều chạy **không chặn** (dựa trên `millis()`) |
| HC-05 chạy logic 3,3 V | Cầu phân áp 10k/20k trên chân RXD |

## Cấu trúc repo

```
├── .github/workflows/firmware.yml    # CI: tự biên dịch firmware mỗi lần push
├── firmware/
│   ├── TramThuCung/TramThuCung.ino   # firmware chính (C/C++, ~820 dòng)
│   └── test_sketches/                # sketch thử từng cụm phần cứng
├── android-app/                      # app Android (Kotlin, ViewBinding, Coroutines, StateFlow, JUnit)
├── hardware/                         # linh kiện, sơ đồ nối dây
└── docs/images/                      # ảnh, GIF demo
```

## Chạy thử

1. **Phần cứng**: lắp theo [`hardware/README.md`](hardware/README.md).
2. **Firmware**: cài thư viện và nạp code theo [`firmware/README.md`](firmware/README.md).
3. **App**: mở thư mục `android-app` bằng Android Studio, làm theo [`android-app/README.md`](android-app/README.md). Ở đó cũng có bảng lệnh đầy đủ.

App có unit test (JUnit) cho phần đọc dữ liệu từ trạm, tạo lệnh và lịch hẹn giờ. Chạy bằng cách bấm chuột phải vào thư mục `app/src/test` trong Android Studio rồi chọn **Run Tests**.

## Hướng phát triển

- Chuyển sang ESP32 để điều khiển qua Wi-Fi / MQTT từ xa.
- Thiết kế PCB thay cho mạch cắm dây.
- Lưu lịch sử cho ăn và lượng nước uống để theo dõi sức khoẻ thú cưng.

## Tác giả

**TaiBui2710** · [GitHub](https://github.com/TaiBui2710)
<!-- Thêm email / LinkedIn của bạn ở đây -->

Phát hành theo giấy phép [MIT](LICENSE).
