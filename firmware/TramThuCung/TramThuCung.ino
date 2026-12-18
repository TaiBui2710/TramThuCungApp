/*
 * =====================================================================
 *  TEST CỤM: BƠM + MOSFET + PHAO + ĐỘNG CƠ BƯỚC + SIÊU ÂM + CÂN + CẢM BIẾN NƯỚC + BLUETOOTH + LCD + CÒI + DS3231 + NÚT – BẢN 18 (HẾT HẠT KHÔNG MỞ CỬA, HẾT NƯỚC KHÔNG BƠM)
 * =====================================================================
 *  Nối dây:
 *    D3  -> MOSFET G (10k từ G xuống S/GND) | bơm: đỏ -> +adapter, đen -> D
 *    A1  -> phao (dây kia -> GND)            | phao RƠI XUỐNG = LOW = HẾT nước, phao NỔI = HIGH = CÒN nước
 *    D8, D9, D12, D13 -> ULN2003 IN1, IN2, IN3, IN4 | ULN +/- -> adapter 5V
 *    GND adapter nối chung GND Arduino
 *    HC-SR04: VCC -> 5V, Trig -> D6, Echo -> D7, GND -> GND
 *    HX711:   VCC -> 5V, GND -> GND, DT -> D4, SCK -> D5
 *    Loadcell -> HX711: đỏ E+, đen E-, trắng A-, xanh A+
 *    Cảm biến nước: S -> A0, + -> 5V, - -> GND
 *    HC-05: VCC -> 5V, GND -> GND, TXD -> D10, RXD <- D11 qua phân áp 10k/20k, STATE -> A3
 *    DS3231: VCC -> 5V, GND -> GND, SDA -> A4, SCL -> A5
 *    LCD I2C: VCC, GND, SDA, SCL -> nối tiếp từ hàng chân thứ 2 của DS3231 (hoặc chung A4, A5)
 *    Còi: + -> A2, - -> GND | Nút: một chân -> D2, chân kia -> GND
 *
 *  Thư viện: Stepper, EEPROM, Wire (có sẵn) + HX711 (Bogdan Necula) + RTClib (Adafruit)
 *            + LiquidCrystal I2C (Frank de Brabander). Serial Monitor 9600 "New Line" HOẶC điện thoại (Serial Bluetooth Terminal)
 *  – lệnh gõ ở đâu cũng được, kết quả hiện ở CẢ HAI nơi.
 *
 *  LỆNH:
 *    QUAY 1    -> quay 1/4 vòng thuận (QUAY -1 = nghịch, QUAY 2 = nửa vòng, từ -4 đến 4)
 *    MO / DONG -> chỉ mở cửa (-1/4 vòng) / chỉ đóng cửa (+1/4 vòng) – để căn chỉnh
 *    GOKET     -> mở rồi đóng cửa nhanh (giũ hạt kẹt)
 *    BOM 3     -> bơm 3 giây (1..10), tự tắt nếu phao báo hết nước
 *    STOP      -> dừng bơm và động cơ (gõ lúc động cơ đang quay cũng dừng)
 *    PHAO      -> xem trạng thái phao
 *    KC        -> đo siêu âm 1 lần, in 5 lần đo thô + trung vị + % hạt
 *    XEM       -> bật / tắt tự in số liệu mỗi 1 giây (mặc định BẬT)
 *    CAN       -> xem khối lượng + giá trị thô HX711
 *    TARE      -> đặt bát RỖNG lên cân rồi gõ (trừ bì, lưu EEPROM)
 *    CAL 200   -> đặt vật đã biết khối lượng (vd 200 g) rồi gõ (lưu EEPROM)
 *    XA        -> cho ăn: MỞ cửa (-1/4 vòng), giữ mở, ĐÓNG cửa (+1/4 vòng), báo số gam
 *    XA 3      -> như trên nhưng giữ cửa mở 3 giây (1..10). Mặc định giữ MS_MO_CUA
 *    NUOC      -> xem giá trị cảm biến nước (0..1023) và trạng thái bát
 *    AUTO      -> bật tự bơm: bát cạn -> bơm đến khi đầy (tối đa 20 s)
 *    PAUSE     -> tắt tự bơm | MOKHOA -> mở khoá bơm sau lỗi tắc ống
 *    TIME, TEMP -> xem giờ, nhiệt độ DS3231
 *    T 2026 12 10 16 30 00 -> chỉnh giờ (năm tháng ngày giờ phút giây)
 *    BEEP      -> thử còi
 *    HEN       -> xem lịch cho ăn (tối đa 6 giờ, lặp lại hằng ngày, lưu EEPROM, chạy theo DS3231)
 *    HEN 1 7 30 3 1 -> ô số 1: 07:30, mở cửa 3 giây, 1 = bật (0 = tắt tạm)
 *    HEN 1 0 0 0 0  -> xoá ô số 1 (số giây = 0)
 *  HẾT HẠT (<= 5 %): không mở cửa (XA, MO, nút, hẹn giờ) | HẾT NƯỚC (phao): không bơm. Cả hai đều kêu còi + báo LCD + báo app.
 *  NÚT: nhấn 0,5–3 s = cho ăn (mở rồi đóng cửa) | giữ 3 s = bơm 5 s | giữ 10 s = mở khoá bơm
 * =====================================================================
 */
#include <Stepper.h>
#include <HX711.h>
#include <EEPROM.h>
#include <SoftwareSerial.h>
#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <avr/wdt.h>               // watchdog: tự khởi động lại nếu chương trình bị treo

SoftwareSerial bt(10, 11);                 // RX = D10 (TXD HC-05), TX = D11 (qua phân áp)
const uint8_t PIN_STATE = A3;              // HIGH = điện thoại đã kết nối
bool daKetNoi = false;
String bufBT;

// Mọi dòng in ra đều gửi sang CẢ Serial Monitor và điện thoại
class InHaiNoi : public Print {
public:
  size_t write(uint8_t c) { Serial.write(c); bt.write(c); return 1; }
};
InHaiNoi out;

// ------------------------ CÒI, LCD, ĐỒNG HỒ ------------------------
// LOAI_COI: 0 = còi THỤ ĐỘNG (dùng tone), 1 = còi CHỦ ĐỘNG kêu khi HIGH, 2 = còi chủ động kêu khi LOW
#define LOAI_COI 0
const uint8_t PIN_COI = A2, PIN_NUT = 2;
RTC_DS3231 rtc;
LiquidCrystal_I2C* lcd = nullptr;
bool rtcOk = false;
bool dangKeu = false;
unsigned long coiTatLuc = 0;
char thongBao[17] = "";
unsigned long thongBaoDen = 0;
int kcCuoi = -1, pctCuoi = -1;            // số đo siêu âm gần nhất (cho LCD)

void coiBat(int f) {
#if LOAI_COI == 0
  tone(PIN_COI, f);
#elif LOAI_COI == 1
  (void)f; digitalWrite(PIN_COI, HIGH);
#else
  (void)f; digitalWrite(PIN_COI, LOW);
#endif
}
void coiTat() {
#if LOAI_COI == 0
  noTone(PIN_COI); digitalWrite(PIN_COI, LOW);
#elif LOAI_COI == 1
  digitalWrite(PIN_COI, LOW);
#else
  digitalWrite(PIN_COI, HIGH);
#endif
}
void bip(int f, int ms) { coiBat(f); dangKeu = true; coiTatLuc = millis() + ms; }   // không chặn
void bipCho(int f, int ms) { coiBat(f); delay(ms); coiTat(); delay(60); }            // chỉ dùng lúc khởi động

bool coThietBi(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

void lcdDong(uint8_t dong, const char* s) {     // in 1 dòng, xoá phần thừa, không nháy màn hình
  if (!lcd) return;
  lcd->setCursor(0, dong); lcd->print(s);
  for (uint8_t i = strlen(s); i < 16; i++) lcd->print(' ');
}
// LCD bị nhiễu (bơm, động cơ) có thể mất đồng bộ và hiện chữ rác mãi.
// Cách chữa bằng phần mềm: khởi động lại LCD sau mỗi lần bơm / động cơ chạy, và định kỳ mỗi 30 s.
unsigned long lcdHenInit = 0;             // 0 = không hẹn
void henKhoiDongLaiLCD(unsigned long sauMs) { lcdHenInit = millis() + sauMs; if (lcdHenInit == 0) lcdHenInit = 1; }
// Giải phóng bus I2C khi một module (LCD / DS3231) bị nhiễu giữ chặt chân SDA:
// phát 9 xung SCL bằng tay rồi tạo điều kiện STOP, sau đó khởi động lại Wire.
void giaiPhongI2C() {
  Wire.end();
  pinMode(SDA, INPUT_PULLUP); pinMode(SCL, INPUT_PULLUP);
  delayMicroseconds(10);
  for (uint8_t i = 0; i < 9 && digitalRead(SDA) == LOW; i++) {
    pinMode(SCL, OUTPUT); digitalWrite(SCL, LOW); delayMicroseconds(10);
    pinMode(SCL, INPUT_PULLUP); delayMicroseconds(10);
  }
  pinMode(SDA, OUTPUT); digitalWrite(SDA, LOW); delayMicroseconds(10);   // STOP: SDA lên khi SCL đang cao
  pinMode(SDA, INPUT_PULLUP); delayMicroseconds(10);
  Wire.begin();
  Wire.setWireTimeout(1000, true);
  Wire.clearWireTimeoutFlag();
}

unsigned long lcdNghiDen = 0;             // LCD lỗi liên tục -> tạm ngừng gửi để vòng lặp không bị chậm
uint8_t lcdLoiLienTiep = 0;

void khoiDongLaiLCD() {
  if (!lcd) return;
  Wire.clearWireTimeoutFlag();
  lcd->init();                            // gửi lại chuỗi khởi tạo -> LCD về đúng chế độ 4 bit
  lcd->backlight();
}

void hienThongBao(const char* s) {              // hiện 3 s ở dòng 2 LCD
  strncpy(thongBao, s, 16); thongBao[16] = 0;
  thongBaoDen = millis() + 3000;
}

const uint8_t PIN_BOM = 3, PIN_PHAO = A1;
const uint8_t PIN_TRIG = 6, PIN_ECHO = 7;
const int BON_RONG_CM = 13;   // đo từ 13 cm trở lên = HẾT HẠT (0 %)
const int BON_DAY_CM  = 3;    // khoảng cách khi bồn ĐẦY (không đổ hạt sát cảm biến hơn 3 cm)
const int NGOAI_BON_CM = BON_RONG_CM + 8;   // đo xa hơn mức này = cảm biến chưa gắn vào bồn
const int HAT_HET = 5;        // <= 5 % = HẾT HẠT -> báo và không mở cửa
uint8_t mucHat = 0;           // 0 = đủ, 1 = sắp hết (<= 20 %), 2 = hết (<= HAT_HET)
bool tuIn = true;
const uint8_t PIN_HX_DT = 4, PIN_HX_SCK = 5;
const uint8_t PIN_NUOC = A0;
const int NUOC_UOT  = 200;    // dưới mức này chỉ là cảm biến còn ướt -> hiện 0 (lệnh NUOC vẫn in số thật)
const int NUOC_THAP = 250;    // dưới mức này = bát CẠN (đo thật rồi sửa)
const int NUOC_CAO  = 400;    // từ mức này trở lên = bát ĐẦY -> không bơm nữa (AUTO, lệnh BOM, nút nhấn)
int mucNuoc = 0;
bool batCan = false, tuDong = false, khoaBom = false, bomTuDongLan = false;
int mucLucBat = 0;
unsigned long lanBomCuoi = 0;
int docNuoc(uint8_t n);
void capNhatLCD();
void capNhatLCDAnToan();
void capNhatMucHat();
const uint8_t PIN_IN1 = 8, PIN_IN2 = 9, PIN_IN3 = 12, PIN_IN4 = 13;

const long BUOC_1_4 = 512;                                  // 2048 bước = 1 vòng -> 512 bước = 1/4 vòng
Stepper dongCo(2048, PIN_IN1, PIN_IN3, PIN_IN2, PIN_IN4);   // thứ tự IN1, IN3, IN2, IN4

bool dangBom = false, boQuaPhao = false;
// Phao có lọc nhiễu: chỉ đổi trạng thái khi giá trị mới giữ ổn định LOC_PHAO_MS
const unsigned long LOC_PHAO_MS = 800;
bool phaoTho = true, phaoLoc = true;      // true = còn nước
unsigned long phaoDoiLuc = 0;
unsigned int soLanNhieu = 0;              // số lần chân A1 nháy rồi trở lại (nhiễu)
unsigned long bomBatDau = 0, bomToiDa = 0;
String buf;

// ---------------------------- PHAO ----------------------------
// Phao đang dùng: rơi xuống -> tiếp điểm ĐÓNG -> A1 = LOW -> HẾT nước. Nổi lên -> tiếp điểm HỞ -> HIGH -> CÒN nước.
// Lưu ý: đứt dây phao cũng ra HIGH = tưởng còn nước. Gõ PHAO để thử; nếu lật quả phao thì đổi HIGH thành LOW.
const uint8_t PHAO_CO_NUOC = HIGH;
bool docPhaoTho() { return digitalRead(PIN_PHAO) == PHAO_CO_NUOC; }
bool docPhao() { return phaoLoc; }                            // giá trị đã lọc

void capNhatPhao() {                       // gọi liên tục trong loop()
  bool r = docPhaoTho();
  if (r != phaoTho) {
    phaoTho = r; phaoDoiLuc = millis();
    if (r == phaoLoc) soLanNhieu++;        // nháy đi rồi quay lại trước khi kịp đổi -> nhiễu
  }
  if (r != phaoLoc && millis() - phaoDoiLuc >= LOC_PHAO_MS) {
    phaoLoc = r;
    out.println(r ? F("[PHAO] -> CON NUOC") : F("[PHAO] -> HET NUOC"));
    if (!r) { bip(600, 400); hienThongBao("Khay HET nuoc!"); }
  }
}

// ---------------------------- BƠM -----------------------------
void tatBom(const char* lyDo) {
  digitalWrite(PIN_BOM, LOW);
  if (!dangBom) return;
  dangBom = false; bomTuDongLan = false; lanBomCuoi = millis();
  henKhoiDongLaiLCD(300);                 // chờ nhiễu tắt hẳn rồi làm mới LCD
  out.print(F("[BOM] TAT - ")); out.print(lyDo);
  out.print(F(" - chay ")); out.print((millis() - bomBatDau) / 1000.0, 1); out.print(F(" s"));
  out.print(F(" - phao nhieu ")); out.print((long)soLanNhieu); out.println(F(" lan"));
}

void batBom(unsigned long ms, bool epBom) {
  if (dangBom) { out.println(F("[BOM] dang chay roi")); return; }
  if (docNuoc(10) >= NUOC_CAO) {
    out.println(F("ERR: bat nuoc DAY, khong bom"));
    bip(700, 400); hienThongBao("Bat nuoc DAY!");
    return;
  }
  if (!epBom && !docPhao()) {
    out.println(F("[BOM] KHONG BOM: phao bao HET NUOC "));
    bip(600, 400); hienThongBao("Khay HET nuoc!");
    return;
  }
  if (khoaBom) { out.println(F("[BOM] DANG KHOA (go MOKHOA)")); return; }   // phải kiểm tra TRƯỚC khi bật bơm
  lcdDong(0, "Dang bom nuoc...");
  lcdDong(1, "");
  digitalWrite(PIN_BOM, HIGH);
  dangBom = true; boQuaPhao = epBom; soLanNhieu = 0;
  bomBatDau = millis(); bomToiDa = ms; mucLucBat = docNuoc(4);
  out.print(F("[BOM] BAT ")); out.print(ms / 1000); out.print(F(" s"));
  out.println(epBom ? F(" (bo qua phao)") : F(""));
}

void capNhatBom() {                       // gọi liên tục trong loop()
  if (dangBom) {
    unsigned long da = millis() - bomBatDau;
    int muc = docNuoc(4);
    if (!boQuaPhao && !docPhao()) tatBom("PHAO BAO HET NUOC");
    else if (muc >= NUOC_CAO) tatBom("BAT DAY");                        // mọi cách bơm đều dừng khi bát đầy
    else if (bomTuDongLan && da >= 8000 && muc < mucLucBat + 30) {      // bơm 8 s mà nước không lên
      tatBom("NUOC KHONG LEN"); khoaBom = true;
      out.println(F("[BOM] CANH BAO: tac ong hoac hong bom -> da KHOA bom (go MOKHOA)"));
      bip(500, 800); hienThongBao("Loi bom! Khoa");
    }
    else if (da >= bomToiDa) tatBom("HET GIO");
    return;
  }
  // Tự bơm: bát cạn, phao còn nước, cách lần bơm trước ít nhất 30 s
  if (tuDong && !khoaBom && batCan && docPhao() && millis() - lanBomCuoi > 30000UL && docNuoc(10) < NUOC_CAO) {
    batBom(20000, false); bomTuDongLan = dangBom;
  }
}

// ------------------------- CẢM BIẾN NƯỚC -------------------------
int docNuoc(uint8_t n) {                  // trung bình n lần đọc ADC
  long t = 0;
  for (uint8_t i = 0; i < n; i++) { t += analogRead(PIN_NUOC); delayMicroseconds(200); }
  return t / n;
}

void capNhatNuoc() {                      // gọi mỗi 1 s
  mucNuoc = docNuoc(10);
  if (mucNuoc < NUOC_UOT) mucNuoc = 0;
  if (!batCan && mucNuoc < NUOC_THAP) { batCan = true;  out.println(F("[NUOC] -> BAT CAN")); hienThongBao("Bat nuoc can"); }
  if (batCan && mucNuoc >= NUOC_CAO)  { batCan = false; out.println(F("[NUOC] -> BAT DAY")); hienThongBao("Bat nuoc day"); }
}

// ----------------------------- CÂN -----------------------------
HX711 can;
struct HieuChuan { uint16_t ma; long boBi; float heSo; };
HieuChuan hc;
const uint16_t MA_HC = 0xCA15;            // dấu nhận biết EEPROM đã có hiệu chuẩn
long mau[5]; uint8_t soMau = 0, viTri = 0;
long thoCuoi = 0;
float gam = 0;                            // khối lượng tính được (thô, có lẻ)
int gamHien = 0;                          // khối lượng hiển thị: làm tròn 1 g, vùng chết ±1.5 g
const float VUNG_CHET_G = 2.5;            // |gam| < 2.5 g -> hiện 0
const float BAM_KHONG_G = 5.0;            // trong ±5 g và đứng yên 3 s -> tự đưa về 0
float gamLoc = 0;                         // khối lượng đã làm mượt
int gamLanXa = -1;                        // số gam lần cho ăn gần nhất (cho LCD)
unsigned long onDinhTu = 0; float gamMoc = 0;
bool canOk = false;
unsigned long canLanCuoi = 0;

void luuHieuChuan() { hc.ma = MA_HC; EEPROM.put(0, hc); }
void napHieuChuan() {
  EEPROM.get(0, hc);
  if (hc.ma != MA_HC || !(hc.heSo > 1.0f || hc.heSo < -1.0f)) { hc.ma = 0; hc.boBi = 0; hc.heSo = 420.0f; }
}
bool daHieuChuan() { return hc.ma == MA_HC; }

long trungViCan() {
  long v[5]; for (uint8_t i = 0; i < soMau; i++) v[i] = mau[i];
  for (uint8_t i = 1; i < soMau; i++)
    for (uint8_t j = i; j > 0 && v[j - 1] > v[j]; j--) { long t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[soMau / 2];
}

void docCan() {                           // không chặn: chỉ đọc khi HX711 có mẫu mới
  if (can.is_ready()) {
    long r = can.read();
    if (r > 8300000L || r < -8300000L) return;          // bão hoà = đứt dây loadcell
    thoCuoi = r;
    mau[viTri] = r; viTri = (viTri + 1) % 5; if (soMau < 5) soMau++;
    float g = (trungViCan() - hc.boBi) / hc.heSo;       // m = (R - R0) / k
    // Làm mượt: thay đổi lớn (đặt / nhấc vật) thì nhận ngay, dao động nhỏ thì lọc dần
    if (fabs(g - gamLoc) > 15) gamLoc = g; else gamLoc += 0.25f * (g - gamLoc);
    gam = gamLoc;
    canLanCuoi = millis();
    // Bám điểm 0: cân gần 0 và đứng yên 3 s -> cập nhật lại bì (chỉ trong RAM)
    if (fabs(gam) < BAM_KHONG_G) {
      if (fabs(gam - gamMoc) > 1.5) { gamMoc = gam; onDinhTu = millis(); }
      else if (millis() - onDinhTu > 3000) { hc.boBi = trungViCan(); gam = gamLoc = 0; gamMoc = 0; onDinhTu = millis(); }
    } else { gamMoc = gam; onDinhTu = millis(); }
    gamHien = (fabs(gam) < VUNG_CHET_G) ? 0 : (int)lround(gam);
    if (!canOk) { canOk = true; out.println(F("[CAN] HX711 OK")); }
  } else if (canOk && millis() - canLanCuoi > 1500) {
    canOk = false; out.println(F("[CAN] LOI: HX711 khong co du lieu (kiem tra DT D4, SCK D5, VCC, GND)"));
  }
}

long docTrungBinh(uint8_t n) {            // dùng khi TARE / CAL (chặn ~1-2 s)
  long tong = 0; uint8_t ok = 0;
  for (uint8_t i = 0; i < n; i++) { wdt_reset(); if (can.wait_ready_timeout(300)) { tong += can.read(); ok++; } }
  return ok ? tong / ok : 0;
}

void choCanOnDinh(unsigned long ms) {     // chờ mà vẫn đọc cân
  unsigned long t = millis();
  while (millis() - t < ms) { wdt_reset(); docCan(); }
}

// --------------------------- SIÊU ÂM --------------------------
int doMotLan() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);       // xung Trig 10 µs
  digitalWrite(PIN_TRIG, LOW);
  unsigned long t = pulseIn(PIN_ECHO, HIGH, 30000UL);       // đo độ rộng Echo, chờ tối đa 30 ms
  if (t == 0) return -1;                                    // không có sóng dội
  int cm = t / 58;                                          // d = t / 58 (cm)
  return (cm < 2 || cm > 400) ? -1 : cm;
}

int doKhoangCach(bool inTho) {                              // đo 5 lần, lấy trung vị
  int v[5], n = 0;
  if (inTho) out.print(F("[SA] 5 lan do:"));
  for (int i = 0; i < 5; i++) {
    int d = doMotLan();
    if (inTho) { out.print(' '); out.print(d); }
    if (d > 0) v[n++] = d;
    delay(20);
  }
  if (inTho) out.println();
  if (n < 3) return -1;                                     // quá nhiều lần lỗi
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && v[j - 1] > v[j]; j--) { int t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[n / 2];
}

int phanTramHat(int kc) {
  if (kc < 0 || kc > NGOAI_BON_CM) return -1;          // lỗi đo hoặc chưa gắn vào bồn
  return constrain((long)(BON_RONG_CM - kc) * 100 / (BON_RONG_CM - BON_DAY_CM), 0, 100);
}

void inSieuAm(bool inTho, Print& p) {      // p = nơi in (Serial, hoặc cả hai)
  int kc = doKhoangCach(inTho);
  kcCuoi = kc; pctCuoi = phanTramHat(kc);
  p.print(F("[CB] cach "));
  if (kc < 0) p.print(F("LOI"));
  else {
    p.print(kc); p.print(F(" cm | hat "));
    if (pctCuoi >= 0) { p.print(pctCuoi); p.print(F(" %")); } else p.print(F("? (ngoai bon)"));
  }
  p.print(F(" | can "));
  if (canOk) { p.print(gamHien); p.print(F(" g")); } else p.print(F("LOI"));
  p.print(F(" | nuoc ")); p.print(mucNuoc); p.print(batCan ? F(" (CAN)") : F(" (DU)"));
  p.print(F(" | phao ")); p.print(docPhao() ? F("CO") : F("HET"));
  if (tuDong) p.print(F(" | AUTO"));
  p.println(daHieuChuan() ? F("") : F(" (chua hieu chuan)"));
}

// --------------------------- ĐỘNG CƠ --------------------------
void ngatDongCo() {
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
}

long quayCo(long buoc, bool choDung) {     // trả về số bước đã quay thật (có dấu)
  if (dangBom) tatBom("DE QUAY DONG CO");   // không chạy bơm và động cơ cùng lúc
  long daQuay = 0;
  long conLai = buoc < 0 ? -buoc : buoc;
  int chieu = buoc < 0 ? -1 : 1;
  unsigned long t0 = millis();
  out.print(F("[DC] quay ")); out.print(buoc); out.println(F(" buoc..."));
  while (conLai > 0) {
    int doan = conLai > 128 ? 128 : conLai;
    dongCo.step(chieu * doan);
    conLai -= doan;
    daQuay += chieu * doan;
    wdt_reset();
    docCan();                               // giữa các đoạn vẫn đọc cân
    if (choDung && (Serial.available() || bt.available())) {   // có lệnh gõ vào -> dừng
      out.println(F("[DC] DUNG giua chung"));
      while (Serial.available()) Serial.read();
      while (bt.available()) bt.read();
      break;
    }
  }
  ngatDongCo();
  henKhoiDongLaiLCD(200);
  out.print(F("[DC] xong trong ")); out.print((millis() - t0) / 1000.0, 1); out.println(F(" s"));
  return daQuay;
}
long quay(long buoc) { return quayCo(buoc, true); }

// ---------------------------- CHO ĂN ----------------------------
// Cửa xả: QUAY ÂM (-1/4 vòng) = NHẤC LÊN / MỞ, QUAY DƯƠNG (+1/4 vòng) = HẠ XUỐNG / ĐÓNG.
// Khi cấp điện, cửa phải đang ĐÓNG.
const long BUOC_MO_CUA = -BUOC_1_4;       // đổi dấu ở đây nếu lắp ngược chiều
unsigned long MS_MO_CUA = 1500;           // thời gian giữ cửa mở (ms) – chỉnh để ra đủ số gam
long buocDaMo = 0;                        // > 0 nghĩa là cửa đang mở (lưu để đóng đúng chỗ)

// Bồn hết hạt -> báo và trả về true, nơi gọi phải bỏ qua việc mở cửa.
// Siêu âm lỗi (pctCuoi = -1) thì KHÔNG chặn: không biết chắc là hết thì vẫn cho thú cưng ăn.
bool baoHetHat() {
  if (pctCuoi < 0 || pctCuoi > HAT_HET) return false;
  out.println(F("ERR: HET HAT, khong mo cua"));
  bip(700, 400); hienThongBao("HET HAT!");
  return true;
}

void moCua()  { if (buocDaMo != 0) { out.println(F("[CUA] dang mo roi")); return; }
                if (baoHetHat()) return;
                buocDaMo = quayCo(BUOC_MO_CUA, true); out.println(F("[CUA] DA MO")); }
void dongCua(){ if (buocDaMo == 0) { out.println(F("[CUA] dang dong roi")); return; }
                quayCo(-buocDaMo, false);      // đóng: quay ngược đúng số bước đã mở, không cho ngắt giữa chừng
                buocDaMo = 0; out.println(F("[CUA] DA DONG")); }

// mở cửa, giữ msMo, đóng cửa, báo số gam rơi xuống. theoHen = true: cân hỏng vẫn cho ăn (chỉ là không biết số gam)
void choAn(unsigned long msMo, bool theoHen) {
  if (baoHetHat()) return;
  if (!canOk && !theoHen) { out.println(F("ERR: can dang loi")); hienThongBao("Loi can!"); return; }
  hienThongBao("Dang xa hat...");
  lcdDong(1, "Dang xa hat...");
  choCanOnDinh(500);
  float truoc = gam;
  if (buocDaMo == 0) buocDaMo = quayCo(BUOC_MO_CUA, false);   // 1) nhấc lên (mở)
  out.print(F("[XA] mo cua, giu ")); out.print((long)msMo); out.println(F(" ms"));
  choCanOnDinh(msMo);                     // 2) giữ mở cho hạt rơi
  dongCua();                              // 3) hạ xuống (đóng)
  choCanOnDinh(1500);                     // chờ hạt rơi hết, cân ổn định
  float tang = gam - truoc;
  gamLanXa = (int)lround(tang);
  out.print(F("[XA] hat roi xuong: ")); if (canOk) out.print(tang, 1); else out.print('?'); out.println(F(" g"));
  char s[17]; snprintf(s, sizeof(s), "Da xa %d g", (int)lround(tang));
  hienThongBao(s);
}

// ------------------------- HẸN GIỜ CHO ĂN -------------------------
// Lịch nằm trong EEPROM: mất điện không mất lịch, và không cần điện thoại ở gần.
struct Hen { uint8_t gio, phut, giay, bat; };                 // giay = 0 -> ô trống
const uint8_t SO_HEN = 6, MA_HEN = 0xA7;
const int EE_HEN_MA = 32, EE_HEN_CUOI = 34, EE_HEN = 40;      // byte 0..9 là hiệu chuẩn cân

void napHen() {                           // lần đầu dùng: xoá sạch vùng nhớ lịch
  if (EEPROM.read(EE_HEN_MA) == MA_HEN) return;
  for (uint8_t i = EE_HEN_CUOI; i < EE_HEN + SO_HEN * sizeof(Hen); i++) EEPROM.update(i, 0);
  EEPROM.update(EE_HEN_MA, MA_HEN);
}

void inGio(uint8_t g, uint8_t p) {
  if (g < 10) out.print('0');
  out.print(g); out.print(':');
  if (p < 10) out.print('0');
  out.print(p);
}

void inHen() {                            // app đọc các dòng này để hiện lịch
  out.println(F("[HEN] danh sach"));
  for (uint8_t i = 0; i < SO_HEN; i++) {
    Hen h; EEPROM.get(EE_HEN + i * sizeof(Hen), h);
    if (h.giay == 0) continue;
    out.print(F("[HEN] ")); out.print(i + 1); out.print(' '); inGio(h.gio, h.phut);
    out.print(' '); out.print(h.giay); out.println(h.bat ? F(" s BAT") : F(" s TAT"));
  }
  out.println(F("[HEN] het"));
}

void kiemTraHen() {                       // gọi mỗi 1 s
  if (!rtcOk) return;
  DateTime t = rtc.now();
  if (t.year() < 2024) return;            // đọc DS3231 lỗi
  uint32_t nay = (t.month() * 31UL + t.day()) * 1440UL + t.hour() * 60U + t.minute(), cuoi;
  EEPROM.get(EE_HEN_CUOI, cuoi);
  if (nay == cuoi) return;                // phút này đã cho ăn rồi
  for (uint8_t i = 0; i < SO_HEN; i++) {
    Hen h; EEPROM.get(EE_HEN + i * sizeof(Hen), h);
    if (h.giay == 0 || !h.bat || h.gio != t.hour() || h.phut != t.minute()) continue;
    EEPROM.put(EE_HEN_CUOI, nay);         // ghi TRƯỚC khi cho ăn: sụt áp khởi động lại cũng không cho ăn hai lần
    out.print(F("[HEN] den gio ")); inGio(h.gio, h.phut); out.println();
    choAn(h.giay * 1000UL, true);
    return;
  }
}

// ---------------------------- NÚT NHẤN ----------------------------
void xuLyNut() {
  static bool docTruoc = HIGH, dangNhan = false;
  static unsigned long lanDoi = 0, batDau = 0;
  static uint8_t daNhac = 0;
  bool doc = digitalRead(PIN_NUT);
  if (doc != docTruoc) { docTruoc = doc; lanDoi = millis(); }
  if (millis() - lanDoi < 30) return;                 // chống dội 30 ms
  bool nhan = (doc == LOW);
  if (nhan && !dangNhan) { dangNhan = true; batDau = millis(); daNhac = 0; }
  if (nhan && dangNhan) {                             // đang giữ: bíp ở mốc 3 s và 10 s
    unsigned long giu = millis() - batDau;
    if (giu >= 3000 && daNhac < 1)  { daNhac = 1; bip(1200, 80); }
    if (giu >= 10000 && daNhac < 2) { daNhac = 2; bip(800, 80); }
    if (giu >= 30000 && daNhac < 3) { daNhac = 3; out.println(F("[NUT] CANH BAO: nut bi ket")); hienThongBao("Nut bi ket!"); }
  }
  if (!nhan && dangNhan) {                            // vừa thả tay
    dangNhan = false;
    unsigned long giu = millis() - batDau;
    out.print(F("[NUT] giu ")); out.print((long)giu); out.println(F(" ms"));
    if (giu >= 30000) return;
    else if (giu >= 10000) { bip(800, 400); khoaBom = false; hienThongBao("Nut: XOA LOI"); out.println(F("[NUT] mo khoa bom")); }
    else if (giu >= 3000)  { bip(1200, 200); hienThongBao("Nut: BOM NUOC"); if (dangBom) tatBom("NUT NHAN"); else batBom(5000, false); }
    else if (giu >= 500)   { bip(2000, 150); hienThongBao("Nut: CHO AN"); choAn(MS_MO_CUA, false); }
  }
}

// ---------------------------- LỆNH ----------------------------
// Tách tối đa toiDa số nguyên không âm, bắt đầu từ vị trí i (không dùng sscanf cho nhẹ bộ nhớ)
uint8_t tachSo(const String& c, unsigned int i, unsigned int* v, uint8_t toiDa) {
  uint8_t n = 0;
  while (n < toiDa) {
    while (i < c.length() && c.charAt(i) == ' ') i++;
    if (i >= c.length() || !isDigit(c.charAt(i))) break;
    v[n] = 0;
    while (i < c.length() && isDigit(c.charAt(i))) { v[n] = v[n] * 10 + (c.charAt(i) - '0'); i++; }
    n++;
  }
  return n;
}

void xuLyLenh(String c) {
  c.trim(); c.toUpperCase();
  if (c.length() == 0) return;
  out.print(F("> ")); out.println(c);

  if (c.startsWith("QUAY ")) {
    long v = c.substring(5).toInt();
    if (v < -4 || v > 4 || v == 0) out.println(F("ERR: QUAY tu -4 den 4 (don vi 1/4 vong)"));
    else quay(v * BUOC_1_4);
  }
    else if (c == "GOKET") { quayCo(256, false); quayCo(-256, false); }
  else if (c.startsWith("BOM ")) {
    long g = c.substring(4).toInt();
    if (g < 1 || g > 10) out.println(F("ERR: BOM tu 1 den 10 giay"));
    else batBom(g * 1000UL, false);
  }
  else if (c == "STOP") { tatBom("LENH STOP"); if (buocDaMo != 0) dongCua(); ngatDongCo(); out.println(F("OK STOP")); }
  else if (c == "PHAO") {
    out.print(F("Phao (da loc): ")); out.print(docPhao() ? F("CON NUOC") : F("HET NUOC"));
    out.print(F(" | chan A1 doc: ")); out.println(digitalRead(PIN_PHAO) == LOW ? F("LOW") : F("HIGH"));
  }
  else if (c == "KC")  inSieuAm(true, out);
  else if (c == "NUOC") {
    int v = docNuoc(10);
    out.print(F("[NUOC] gia tri ")); out.print(v);
    out.print(F(" | bat ")); out.print(batCan ? F("CAN") : F("DU"));
    out.print(F(" | nguong can < ")); out.print(NUOC_THAP); out.print(F(", day >= ")); out.println(NUOC_CAO);
  }
  else if (c == "AUTO")   { tuDong = true;  out.println(F("OK: TU BOM BAT")); }
  else if (c == "PAUSE")  { tuDong = false; tatBom("TAM DUNG"); out.println(F("OK: TU BOM TAT")); }
  else if (c == "HELLO")  out.println(F("OK: Xin chao tu tram thu cung!"));
  else if (c == "MOKHOA") { khoaBom = false; out.println(F("OK: DA MO KHOA BOM")); }
  else if (c == "CAN") {
    out.print(F("[CAN] ")); if (canOk) { out.print(gamHien); out.print(F(" g (le: ")); out.print(gam, 1); out.print(F(")")); } else out.print(F("LOI"));
    out.print(F(" | tho ")); out.print(thoCuoi);
    out.print(F(" | bi ")); out.print(hc.boBi);
    out.print(F(" | he so ")); out.println(hc.heSo, 2);
  }
  else if (c == "TARE") {
    if (!can.wait_ready_timeout(500)) out.println(F("ERR: HX711 khong phan hoi"));
    else {
      hc.boBi = docTrungBinh(10);
      if (!daHieuChuan()) hc.heSo = 420.0f;
      luuHieuChuan(); soMau = 0;
      out.print(F("OK TARE, bi = ")); out.println(hc.boBi);
    }
  }
  else if (c.startsWith("CAL ")) {
    int g = c.substring(4).toInt();
    if (g < 10 || g > 2000) out.println(F("ERR: CAL tu 10 den 2000 gam"));
    else if (!can.wait_ready_timeout(500)) out.println(F("ERR: HX711 khong phan hoi"));
    else {
      float hs = (docTrungBinh(10) - hc.boBi) / (float)g;   // k = (R - R0) / n
      if (hs > 1.0f || hs < -1.0f) { hc.heSo = hs; luuHieuChuan(); soMau = 0; out.print(F("OK CAL, he so = ")); out.println(hs, 2); }
      else out.println(F("ERR: chua dat vat len can (hoac chua TARE)"));
    }
  }
  else if (c == "XA") choAn(MS_MO_CUA, false);
  else if (c.startsWith("XA ")) {
    long v = c.substring(3).toInt();
    if (v < 1 || v > 10) out.println(F("ERR: XA tu 1 den 10 giay"));
    else { MS_MO_CUA = v * 1000UL; out.print(F("Thoi gian mo cua moi lan: ")); out.print(v); out.println(F(" s"));
           choAn(MS_MO_CUA, false); }
  }
  else if (c == "MO")   moCua();
  else if (c == "DONG") dongCua();
  else if (c == "TIME") {
    if (!rtcOk) out.println(F("ERR: khong thay DS3231"));
    else { DateTime t = rtc.now(); char s[24];
      snprintf(s, sizeof(s), "%02d/%02d/%04d %02d:%02d:%02d", t.day(), t.month(), t.year(), t.hour(), t.minute(), t.second());
      out.print(F("[RTC] ")); out.println(s); }
  }
  else if (c == "TEMP") {
    if (!rtcOk) out.println(F("ERR: khong thay DS3231"));
    else { out.print(F("[RTC] nhiet do ")); out.print(rtc.getTemperature(), 2); out.println(F(" C")); }
  }
  else if (c.startsWith("T ")) {
    unsigned int v[6];
    if (tachSo(c, 1, v, 6) == 6 && rtcOk && v[0] >= 2024 && v[0] < 2100 && v[1] >= 1 && v[1] <= 12 &&
        v[2] >= 1 && v[2] <= 31 && v[3] < 24 && v[4] < 60 && v[5] < 60) {
      rtc.adjust(DateTime(v[0], v[1], v[2], v[3], v[4], v[5])); out.println(F("OK: da chinh gio")); bip(1500, 100);
    } else out.println(F("ERR: dung mau T 2026 12 10 16 30 00"));
  }
  else if (c == "HEN" || c.startsWith("HEN ")) {
    unsigned int v[5];
    uint8_t n = tachSo(c, 3, v, 5);
    if (!rtcOk) out.println(F("ERR: khong thay DS3231"));
    else if (n == 0) inHen();
    else if (n == 5 && v[0] >= 1 && v[0] <= SO_HEN && v[1] < 24 && v[2] < 60 && v[3] <= 10) {
      Hen h = { (uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3], (uint8_t)(v[4] ? 1 : 0) };
      EEPROM.put(EE_HEN + (v[0] - 1) * sizeof(Hen), h);
      inHen();
    } else out.println(F("ERR: dung mau HEN 1 7 30 3 1"));
  }
  else if (c == "BEEP") { bip(2000, 300); hienThongBao("Beep!"); out.println(F("OK BEEP")); }
  else if (c == "XEM") { tuIn = !tuIn; out.println(tuIn ? F("Tu in khoang cach: BAT") : F("Tu in khoang cach: TAT")); }
  else out.println(F("ERR: lenh khong ro"));
}

// ---------------------------- SETUP ---------------------------
void setup() {
  wdt_disable();                          // tắt watchdog trong lúc khởi động (trừ bì mất vài giây)
  digitalWrite(PIN_BOM, LOW);             // tắt bơm NGAY khi khởi động
  pinMode(PIN_BOM, OUTPUT);
  pinMode(PIN_PHAO, INPUT_PULLUP);
  pinMode(PIN_TRIG, OUTPUT); digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  ngatDongCo();
  dongCo.setSpeed(12);                    // 12 vòng/phút -> 1 vòng ~5 s
  napHieuChuan();                         // đọc bì + hệ số cân từ EEPROM
  napHen();
  can.begin(PIN_HX_DT, PIN_HX_SCK);
  Serial.begin(9600);
  bt.begin(9600);
  pinMode(PIN_STATE, INPUT);
  pinMode(PIN_NUT, INPUT_PULLUP);
  pinMode(PIN_COI, OUTPUT); coiTat();

  Wire.begin();
  Wire.setWireTimeout(1000, true);        // giao dịch I2C lỗi -> bỏ sau 1 ms, không làm chậm vòng lặp
  uint8_t diaChi = coThietBi(0x27) ? 0x27 : (coThietBi(0x3F) ? 0x3F : 0);
  if (diaChi) { lcd = new LiquidCrystal_I2C(diaChi, 16, 2); lcd->init(); lcd->backlight(); }
  rtcOk = coThietBi(0x68) && rtc.begin();
  if (rtcOk && rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));   // mất giờ -> lấy giờ biên dịch
  lcdDong(0, "Tram thu cung");
  lcdDong(1, rtcOk ? "Khoi dong OK" : "Loi DS3231!");
  bipCho(1500, 80); bipCho(2000, 80);
  phaoTho = phaoLoc = docPhaoTho();
  mucNuoc = docNuoc(10); batCan = mucNuoc < NUOC_THAP;
  out.println(F("=== TEST BOM + PHAO + DONG CO - BAN 18 ==="));
  out.print(F("Phao luc khoi dong: ")); out.println(phaoLoc ? F("CON NUOC") : F("HET NUOC"));
  out.print(F("LCD: ")); out.println(diaChi ? F("OK") : F("KHONG THAY (kiem tra SDA A4, SCL A5, nguon)"));
  out.print(F("DS3231: ")); out.println(rtcOk ? F("OK") : F("KHONG THAY"));
  canOk = can.wait_ready_timeout(1000);
  if (!canOk) out.println(F("LOI: HX711 khong phan hoi -> kiem tra DT D4, SCK D5, VCC, GND"));
  else {
    // Tự trừ bì lúc khởi động: số đọc hiện tại (bát RỖNG) = 0 g. Hệ số CAL giữ nguyên từ EEPROM.
    lcdDong(1, "Dang tru bi...");
    long r0 = docTrungBinh(15);
    hc.boBi = r0; gam = gamLoc = 0; gamHien = 0; soMau = 0;
    canLanCuoi = millis();
    out.println(F("Can: da tru bi, bat rong = 0 g"));
  }
  if (!daHieuChuan()) out.println(F("Can CHUA hieu chuan: so gam chi gan dung. Dat vat mau -> CAL <so gam>"));
  wdt_enable(WDTO_4S);                   // treo quá 4 s -> tự khởi động lại
}

// ---------------------------- LOOP ----------------------------
void docDong(Stream& s, String& b) {      // gom ký tự đến khi gặp xuống dòng
  while (s.available()) {
    char ch = s.read();
    if (ch == '\n') { xuLyLenh(b); b = ""; }
    else if (ch != '\r' && b.length() < 30) b += ch;
  }
}

void loop() {
  wdt_reset();                            // báo "vẫn sống" cho watchdog mỗi vòng lặp
  docDong(Serial, buf);                   // lệnh từ Serial Monitor
  docDong(bt, bufBT);                     // lệnh từ điện thoại

  static unsigned long stateDoiLuc = 0;       // theo dõi kết nối Bluetooth, lọc nhiễu 1 s
  static bool stateTho = false;
  bool kn = digitalRead(PIN_STATE) == HIGH;
  if (kn != stateTho) { stateTho = kn; stateDoiLuc = millis(); }
  if (kn != daKetNoi && millis() - stateDoiLuc >= 1000) {
    daKetNoi = kn;
    out.println(kn ? F("*** DIEN THOAI DA KET NOI ***") : F("*** MAT KET NOI BLUETOOTH ***"));
  }

  if (dangKeu && (long)(millis() - coiTatLuc) >= 0) { coiTat(); dangKeu = false; }

  static unsigned long lcdInitCuoi = 0;
  bool canInit = false;
  if (lcdHenInit && (long)(millis() - lcdHenInit) >= 0 && !dangBom) { lcdHenInit = 0; canInit = true; }
  if (millis() - lcdInitCuoi >= 30000UL && !dangBom) canInit = true;      // định kỳ 30 s
  if (canInit) { lcdInitCuoi = millis(); giaiPhongI2C(); khoiDongLaiLCD(); lcdLoiLienTiep = 0; lcdNghiDen = 0; capNhatLCDAnToan(); }
  xuLyNut();
  capNhatPhao();
  capNhatBom();
  docCan();

  static unsigned long truocSA = 0;       // mỗi 1 giây: đọc nước, in số liệu
  if (millis() - truocSA >= 1000) {
    truocSA = millis();
    capNhatNuoc();
    static uint8_t dem = 0;
    dem++;
    // Mỗi 1 s in ra Serial Monitor; mỗi 5 s gửi thêm sang điện thoại (nếu đang kết nối).
    // Không gửi điện thoại mỗi giây vì HC-05 (SoftwareSerial) không nhận lệnh được lúc đang gửi.
    if (tuIn) {
      if (daKetNoi && dem % 5 == 0) inSieuAm(false, out);
      else inSieuAm(false, Serial);
    } else { kcCuoi = doKhoangCach(false); pctCuoi = phanTramHat(kcCuoi); }
    capNhatMucHat();
    capNhatLCDAnToan();
    kiemTraHen();
  }
}

// Cảnh báo mức hạt (có trễ: chỉ xoá khi lên lại >= 25 %)
void capNhatMucHat() {
  if (pctCuoi < 0) return;                // chưa đo được -> không báo
  uint8_t moi = mucHat;
  if (pctCuoi <= HAT_HET) moi = 2;
  else if (pctCuoi <= 20) { if (mucHat == 0) moi = 1; }
  else if (pctCuoi >= 25) moi = 0;
  if (moi == mucHat) return;
  if (moi > mucHat) {
    bip(700, 400);
    if (moi == 2) { out.println(F("[HAT] CANH BAO: HET HAT")); hienThongBao("HET HAT!"); }
    else          { out.println(F("[HAT] CANH BAO: SAP HET HAT")); hienThongBao("Sap het hat!"); }
  } else if (moi == 0) { out.println(F("[HAT] Da du hat")); hienThongBao("Da them hat"); }
  mucHat = moi;
}

// LCD: 5 trang, mỗi trang 5 s, số liệu cập nhật mỗi 1 s. Có thông báo -> hiện ở dòng 2 trong 3 s.
//   Trang 1: giờ, nhiệt độ, ngày, Bluetooth
//   Trang 2: % hạt, khoảng cách, tình trạng bồn hạt
//   Trang 3: khối lượng bát ăn, lần cho ăn gần nhất
//   Trang 4: mức nước trong bát
//   Trang 5: khay chứa nước (phao), trạng thái bơm
const unsigned long MS_MOI_TRANG = 5000;
// Gọi LCD an toàn: không ghi I2C khi bơm đang chạy (nhiễu mạnh); I2C lỗi thì khôi phục bus;
// lỗi 3 lần liên tiếp thì nghỉ 5 s để nút nhấn và các chức năng khác vẫn chạy nhanh.
void capNhatLCDAnToan() {
  if (!lcd || dangBom) return;
  if (lcdNghiDen && (long)(millis() - lcdNghiDen) < 0) return;
  lcdNghiDen = 0;
  Wire.clearWireTimeoutFlag();
  capNhatLCD();
  if (Wire.getWireTimeoutFlag()) {
    Wire.clearWireTimeoutFlag();
    lcdLoiLienTiep++;
    out.println(F("[I2C] loi bus (nhieu) -> khoi phuc LCD"));
    giaiPhongI2C();
    khoiDongLaiLCD();
    if (lcdLoiLienTiep >= 3) { lcdNghiDen = millis() + 5000; out.println(F("[I2C] loi lien tuc -> tam dung LCD 5 s")); }
  } else lcdLoiLienTiep = 0;
}

void capNhatLCD() {
  if (!lcd) return;
  char d0[17], d1[17];
  uint8_t trang = (millis() / MS_MOI_TRANG) % 5;
  if (trang == 0) {
    if (rtcOk) {
      DateTime t = rtc.now();
      snprintf(d0, sizeof(d0), "%02d:%02d:%02d   %2dC", t.hour(), t.minute(), t.second(), (int)lround(rtc.getTemperature()));
      snprintf(d1, sizeof(d1), "%02d/%02d/%04d BT%s", t.day(), t.month(), t.year(), daKetNoi ? "+" : "-");
    } else { strcpy(d0, "--:--:--"); strcpy(d1, "Loi DS3231!"); }
  } else if (trang == 1) {
    if (pctCuoi >= 0) snprintf(d0, sizeof(d0), "Hat:%3d%% (%2dcm)", pctCuoi, kcCuoi);
    else if (kcCuoi > NGOAI_BON_CM) strcpy(d0, "Hat: ngoai bon?");
    else strcpy(d0, "Hat: loi sieu am");
    strcpy(d1, mucHat == 2 ? "Bon: HET HAT!" : (mucHat == 1 ? "Bon: SAP HET" : "Bon: DU HAT"));
  } else if (trang == 2) {
    if (canOk) snprintf(d0, sizeof(d0), "Bat an:%5d g", gamHien); else strcpy(d0, "Can: LOI HX711");
    if (!daHieuChuan()) strcpy(d1, "Chua hieu chuan");
    else if (gamLanXa >= 0) snprintf(d1, sizeof(d1), "Lan xa: %d g", gamLanXa);
    else strcpy(d1, "Chua cho an");
  } else if (trang == 3) {
    snprintf(d0, sizeof(d0), "Nuoc bat: %4d", mucNuoc);
    strcpy(d1, batCan ? "Bat nuoc: CAN" : "Bat nuoc: DU");
  } else {
    strcpy(d0, docPhao() ? "Khay nuoc: CO" : "Khay nuoc: HET!");
    strcpy(d1, dangBom ? "Bom: DANG CHAY" : (khoaBom ? "Bom: KHOA (loi)" : (tuDong ? "Bom: TU DONG" : "Bom: TAT")));
  }
  if ((long)(thongBaoDen - millis()) > 0) strcpy(d1, thongBao);
  lcdDong(0, d0);
  lcdDong(1, d1);
}