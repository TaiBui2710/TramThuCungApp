/*
 * =====================================================================
 *  TEST GỘP CỤM 1 → 7 – Trạm cho thú cưng
 * =====================================================================
 *  Cụm 1: nút cho ăn D2 (nối GND), còi A2
 *  Cụm 2: LCD 1602 I2C + DS3231 (SDA = A4, SCL = A5)
 *  Cụm 3: HC-05: TXD -> D10 | RXD <- D11 qua phân áp 10k/20k | STATE -> A3
 *  Cụm 4: HC-SR04 Trig -> D6, Echo -> D7 | Cảm biến nước S -> A0 | Phao -> A1 (+ GND)
 *  Cụm 5: Loadcell -> HX711 (E+ E- A- A+) | HX711 DT -> D4, SCK -> D5
 *  Cụm 6: ULN2003 IN1..IN4 -> D8 D9 D12 D13 | ULN +/- lấy từ mạch nguồn động lực (adapter 5V)
 *  Cụm 7: D3 -> chân G MOSFET IRLZ44N (10k từ G xuống GND) | bơm giữa ray +5V và chân D
 *
 *  Thư viện: RTClib (Adafruit), LiquidCrystal I2C (Frank de Brabander),
 *            HX711 Arduino Library (Bogdan Necula)
 *
 *  NÚT:  nhấn ~1 s = CHO AN | giữ 3 s = BOM NUOC | giữ 10 s = XOA LOI
 *        (giữ tới 3 s và 10 s còi bíp nhắc để biết lúc thả tay)
 *
 *  LỆNH (gõ từ điện thoại HOẶC Serial Monitor 9600, chọn "New Line"):
 *    HELLO | BEEP | TIME | TEMP | STATUS | SENSOR | WEIGHT
 *    QUAY 1 / QUAY -1         -> động cơ quay 1 vòng thuận / nghịch
 *    GOKET                    -> lùi 1/4 vòng rồi tiến 1/4 vòng
 *    BOM 3                    -> bơm 3 giây (1..10 giây) | STOP -> dừng động cơ + bơm
 *    AUTO / PAUSE             -> bật / tắt bơm tự động theo cảm biến nước (mặc định TẮT)
 *    Giữ nút 3 s              -> bơm 5 giây | Giữ nút 10 s -> xoá khoá bơm
 *    Nhấn nút ~1 s            -> CHO ĂN THỬ: quay 1/2 vòng rồi báo số gam tăng thêm
 *    TARE                     -> đặt bát RỖNG lên cân rồi gửi lệnh này (trừ bì)
 *    CAL 200                  -> đặt vật đã biết khối lượng (vd 200 g) rồi gửi
 *                                (hệ số được lưu vào EEPROM, tắt điện không mất)
 *    T 2026 12 1 15 45 00     -> chỉnh giờ DS3231 (năm tháng ngày giờ phút giây)
 *    SAY xin chao             -> gửi chữ sang điện thoại
 * =====================================================================
 */
#include <Wire.h>
#include <SoftwareSerial.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <HX711.h>
#include <EEPROM.h>
#include <Stepper.h>

// ===== CHỌN LOẠI CÒI (xem kết quả code chẩn đoán còi) =====
//  0 = còi thụ động (kêu bằng tone)      -> "Cach 1" kêu
//  1 = còi chủ động (kêu khi chân HIGH)  -> "Cach 2" kêu
//  2 = module còi kêu khi chân LOW       -> "Cach 3" kêu
#define LOAI_COI 0

const uint8_t PIN_NUT = 2, PIN_COI = A2, PIN_STATE = A3;
const uint8_t PIN_TRIG = 6, PIN_ECHO = 7, PIN_NUOC = A0, PIN_PHAO = A1;
const uint8_t PIN_HX_DT = 4, PIN_HX_SCK = 5;
const uint8_t PIN_IN1 = 8, PIN_IN2 = 9, PIN_IN3 = 12, PIN_IN4 = 13;
const uint8_t PIN_BOM = 3;

// ===== Ngưỡng cụm 4 – chỉnh theo số đo thật của nhóm =====
const int BON_RONG_CM = 20;    // khoảng cách siêu âm khi bồn hạt RỖNG
const int BON_DAY_CM  = 4;     // khoảng cách khi bồn hạt ĐẦY
const int NUOC_THAP   = 250;   // giá trị A0 khi bát gần cạn (sẽ bật bơm ở cụm 7)
const int NUOC_CAO    = 450;   // giá trị A0 khi bát đầy (sẽ tắt bơm)

SoftwareSerial bt(10, 11);              // RX = D10 (TXD HC-05), TX = D11 (qua phân áp)
RTC_DS3231 rtc;
LiquidCrystal_I2C* lcd = nullptr;
bool rtcOk = false, daKetNoi = false;
String bufBT, bufUSB;
char thongBao[17] = "";
unsigned long thongBaoDen = 0;

// ============================ CÒI ============================
bool dangKeu = false;
unsigned long coiTatLuc = 0;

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
void bip(int f, int ms) { coiBat(f); dangKeu = true; coiTatLuc = millis() + ms; }   // không chặn chương trình
void bipCho(int f, int ms) { coiBat(f); delay(ms); coiTat(); delay(60); }            // dùng lúc khởi động

// ========================= TIỆN ÍCH =========================
bool coThietBi(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

String gioHienTai() {
  if (!rtcOk) return String("--:--:--");
  DateTime t = rtc.now(); char s[9];
  snprintf(s, sizeof(s), "%02d:%02d:%02d", t.hour(), t.minute(), t.second());
  return String(s);
}

void guiDT(const String& s) {
  bt.println(s);
  Serial.print(F("[-> DT] ")); Serial.println(s);
}

void hienThongBao(const String& s) {          // hiện 3 giây ở dòng 2 LCD
  s.toCharArray(thongBao, sizeof(thongBao));
  thongBaoDen = millis() + 3000;
}

void lcdDong(uint8_t dong, const char* s) {
  if (!lcd) return;
  lcd->setCursor(0, dong); lcd->print(s);
  for (uint8_t i = strlen(s); i < 16; i++) lcd->print(' ');
}

// ========================= CỤM 4: CẢM BIẾN =========================
int kc = -1, pctHat = -1, mucNuoc = 0;
bool bonCoNuoc = true;
uint8_t mucCanhBaoHat = 0;     // 0 bình thường, 1 sắp hết, 2 hết
bool batCan = false;

int doMotLan() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long t = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (t == 0) return -1;
  int cm = t / 58;
  return (cm < 2 || cm > 400) ? -1 : cm;
}

int doKhoangCach() {               // đo 5 lần, lấy trung vị
  int v[5], n = 0;
  for (int i = 0; i < 5; i++) { int d = doMotLan(); if (d > 0) v[n++] = d; delay(20); }
  if (n < 3) return -1;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && v[j - 1] > v[j]; j--) { int t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[n / 2];
}

void docCamBien() {
  // Siêu âm -> % hạt
  kc = doKhoangCach();
  if (kc > 0) pctHat = constrain((long)(BON_RONG_CM - kc) * 100 / (BON_RONG_CM - BON_DAY_CM), 0, 100);
  else pctHat = -1;
  uint8_t muc = (pctHat < 0) ? mucCanhBaoHat : (pctHat <= 5 ? 2 : (pctHat <= 20 ? 1 : (pctHat >= 25 ? 0 : mucCanhBaoHat)));
  if (muc != mucCanhBaoHat) {
    mucCanhBaoHat = muc;
    if (muc == 2)      { guiDT(F("CANH_BAO,HET_HAT"));     hienThongBao(F("HET HAT!"));     bip(2500, 400); }
    else if (muc == 1) { guiDT(F("CANH_BAO,SAP_HET_HAT")); hienThongBao(F("Sap het hat"));  bip(2500, 150); }
    else               { guiDT(F("XOA,CANH_BAO_HAT"));     hienThongBao(F("Hat da du"));    }
  }

  // Cảm biến nước trong bát
  long tong = 0;
  for (int i = 0; i < 10; i++) { tong += analogRead(PIN_NUOC); delay(2); }
  mucNuoc = tong / 10;
  if (!batCan && mucNuoc < NUOC_THAP) { batCan = true;  guiDT(F("THONG_BAO,BAT_CAN_NUOC")); hienThongBao(F("Bat can nuoc")); }
  if (batCan && mucNuoc >= NUOC_CAO)  { batCan = false; guiDT(F("THONG_BAO,BAT_DAY_NUOC")); hienThongBao(F("Bat day nuoc")); }

  // Phao: LOW = có nước (đứt dây đọc HIGH = hết nước -> an toàn)
  bool coNuoc = digitalRead(PIN_PHAO) == LOW;
  if (coNuoc != bonCoNuoc) {
    bonCoNuoc = coNuoc;
    if (!coNuoc) { guiDT(F("CANH_BAO,HET_NUOC_BON")); hienThongBao(F("HET NUOC BON!")); bip(2500, 400); }
    else         { guiDT(F("XOA,HET_NUOC_BON"));      hienThongBao(F("Bon co nuoc"));   bip(2000, 100); }
  }
}

// ========================= CỤM 5: CÂN =========================
HX711 can;
struct HieuChuan { uint16_t ma; long boBi; float heSo; };
HieuChuan hc;
const uint16_t MA_HC = 0xCA15;
long mau[5]; uint8_t soMau = 0, viTri = 0;
float gam = 0;
bool canOk = false, matBat = false;
uint8_t lanLoi = 0;

void luuHieuChuan() { hc.ma = MA_HC; EEPROM.put(0, hc); }
void napHieuChuan() {
  EEPROM.get(0, hc);
  if (hc.ma != MA_HC || !(hc.heSo > 1.0f || hc.heSo < -1.0f)) { hc.ma = 0; hc.boBi = 0; hc.heSo = 420.0f; }
}
bool daHieuChuan() { return hc.ma == MA_HC; }

long trungVi() {
  long v[5]; for (uint8_t i = 0; i < soMau; i++) v[i] = mau[i];
  for (uint8_t i = 1; i < soMau; i++)
    for (uint8_t j = i; j > 0 && v[j - 1] > v[j]; j--) { long t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[soMau / 2];
}

void docCan() {                       // không chặn: chỉ đọc khi HX711 sẵn sàng
  static unsigned long lanCuoi = 0;
  if (can.is_ready()) {
    long r = can.read();
    if (r > 8300000L || r < -8300000L) return;      // giá trị bão hoà (đứt dây)
    mau[viTri] = r; viTri = (viTri + 1) % 5; if (soMau < 5) soMau++;
    gam = (trungVi() - hc.boBi) / hc.heSo;
    lanCuoi = millis();
    if (!canOk) { canOk = true; lanLoi = 0; guiDT(F("XOA,LOI_CAN")); }
  } else if (millis() - lanCuoi > 1500 && canOk) {
    canOk = false; guiDT(F("CANH_BAO,LOI_CAN")); hienThongBao(F("LOI CAN!")); bip(800, 400);
  }
  if (canOk) {
    if (!matBat && gam < -15) { matBat = true;  guiDT(F("CANH_BAO,MAT_BAT")); hienThongBao(F("MAT BAT AN!")); bip(2500, 300); }
    if (matBat && gam > -5)   { matBat = false; guiDT(F("XOA,MAT_BAT"));      hienThongBao(F("Da co bat")); }
  }
}

long docTrungBinh(uint8_t n) {        // dùng khi hiệu chuẩn (chặn ~1-2 s)
  long tong = 0; uint8_t ok = 0;
  for (uint8_t i = 0; i < n; i++) if (can.wait_ready_timeout(300)) { tong += can.read(); ok++; }
  return ok ? tong / ok : 0;
}

String chuoiCamBien() {
  return String(kc) + "," + String(pctHat) + "," + String(mucNuoc) + "," + (bonCoNuoc ? "1" : "0") + "," + (canOk ? String((int)gam) : String("--"));
}

// ========================= CỤM 7: BƠM =========================
bool dangBom = false, khoaBom = false, tuDong = false, bomTuDongLan = false;
unsigned long bomBatDau = 0, bomToiDa = 0, lanBomCuoi = 0;
int mucLucBat = 0;

int docNuocNhanh() { long t = 0; for (int i = 0; i < 4; i++) t += analogRead(PIN_NUOC); return t / 4; }

void tatBom(const char* lyDo) {
  digitalWrite(PIN_BOM, LOW);
  if (!dangBom) return;
  dangBom = false; lanBomCuoi = millis();
  Serial.print(F("[BOM] TAT: ")); Serial.print(lyDo); Serial.print(F(" sau "));
  Serial.print((millis() - bomBatDau) / 1000.0, 1); Serial.println(F(" s"));
  guiDT(String("BOM,TAT,") + lyDo);
  hienThongBao(String("Bom tat: ") + lyDo);
}

bool batBom(unsigned long ms, bool tuDongLan) {
  if (dangBom) return false;
  if (khoaBom)    { guiDT(F("ERR,BOM_DANG_KHOA (giu nut 10s de mo)")); bip(600, 200); return false; }
  if (!bonCoNuoc) { guiDT(F("ERR,HET_NUOC_BON")); hienThongBao(F("HET NUOC BON!")); bip(600, 200); return false; }
  digitalWrite(PIN_BOM, HIGH);
  dangBom = true; bomTuDongLan = tuDongLan;
  bomBatDau = millis(); bomToiDa = ms; mucLucBat = docNuocNhanh();
  guiDT(String("BOM,BAT,") + String((long)(ms / 1000)) + "s");
  hienThongBao(F("Dang bom nuoc.."));
  bip(1500, 80);
  return true;
}

void capNhatBom() {
  if (dangBom) {
    int muc = docNuocNhanh();
    unsigned long da = millis() - bomBatDau;
    if (!bonCoNuoc || digitalRead(PIN_PHAO) != LOW) tatBom("HET_NUOC_BON");     // chống bơm chạy khô
    else if (bomTuDongLan && muc >= NUOC_CAO)  tatBom("BAT_DAY");
    else if (bomTuDongLan && da >= 8000 && muc < mucLucBat + 30) {             // bơm mà nước không lên
      tatBom("KHONG_LEN_NUOC"); khoaBom = true; guiDT(F("CANH_BAO,TAC_ONG_HOAC_HONG_BOM")); bip(2500, 400);
    }
    else if (da >= bomToiDa) tatBom("HET_GIO");
    return;
  }
  if (tuDong && !khoaBom && bonCoNuoc && mucNuoc < NUOC_THAP && millis() - lanBomCuoi > 60000UL)
    batBom(20000, true);                                                        // tự động: tối đa 20 s
}

// ========================= CỤM 6: ĐỘNG CƠ =========================
Stepper dongCo(2048, PIN_IN1, PIN_IN3, PIN_IN2, PIN_IN4);   // thứ tự IN1, IN3, IN2, IN4

void ngatDongCo() {          // tắt cuộn dây cho động cơ không nóng
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
}

void quay(long buoc) {       // quay từng đoạn nhỏ, giữa chừng vẫn đọc cân
  long conLai = buoc < 0 ? -buoc : buoc;
  int chieu = buoc < 0 ? -1 : 1;
  unsigned long t0 = millis();
  while (conLai > 0) {
    int doan = conLai > 128 ? 128 : conLai;
    dongCo.step(chieu * doan);
    conLai -= doan;
    docCan();
  }
  ngatDongCo();
  Serial.print(F("[DC] quay ")); Serial.print(buoc); Serial.print(F(" buoc trong "));
  Serial.print((millis() - t0) / 1000.0, 1); Serial.println(F(" s"));
}

void choAnThu() {
  if (dangBom) tatBom("DE_CHO_AN");          // không chạy bơm và động cơ cùng lúc
  float truoc = gam;
  hienThongBao(F("Dang xa hat..."));
  lcdDong(1, "Dang xa hat...");
  quay(1024);                                  // nửa vòng
  unsigned long t = millis();
  while (millis() - t < 1200) docCan();        // chờ hạt rơi hết, cân ổn định
  float tang = gam - truoc;
  guiDT(String("FEED,THU,") + (canOk ? String(tang, 1) : String("--")) + ",g");
  if (canOk) hienThongBao(String("Xa duoc ") + String((int)tang) + " g");
  else hienThongBao(F("Xa xong (loi can)"));
}

// ========================= NÚT NHẤN =========================
void suKienNut(const char* lcdTxt, const char* maDT, int f, int ms) {
  bip(f, ms);
  hienThongBao(String("Nut: ") + lcdTxt);
  guiDT(String("NUT,") + maDT + "," + gioHienTai());
}

void xuLyNut() {
  static bool docTruoc = HIGH, dangNhan = false;
  static unsigned long lanDoi = 0, batDau = 0;
  static uint8_t daNhac = 0;
  bool doc = digitalRead(PIN_NUT);
  if (doc != docTruoc) { docTruoc = doc; lanDoi = millis(); }
  if (millis() - lanDoi < 30) return;                 // chống dội
  bool nhan = (doc == LOW);

  if (nhan && !dangNhan) { dangNhan = true; batDau = millis(); daNhac = 0; }
  if (nhan && dangNhan) {
    unsigned long giu = millis() - batDau;
    if (giu >= 3000 && daNhac < 1)  { daNhac = 1; bip(1200, 60); }
    if (giu >= 10000 && daNhac < 2) { daNhac = 2; bip(800, 60); }
    if (giu >= 30000 && daNhac < 3) { daNhac = 3; guiDT(F("CANH_BAO,NUT_KET")); hienThongBao(F("Nut bi ket!")); }
  }
  if (!nhan && dangNhan) {
    dangNhan = false;
    unsigned long giu = millis() - batDau;
    Serial.print(F("Nut giu ")); Serial.print(giu); Serial.println(F(" ms"));
    if (giu >= 30000)      return;                          // nút kẹt -> bỏ qua
    else if (giu >= 10000) { suKienNut("XOA LOI", "XOA_LOI", 800, 500); khoaBom = false; }
    else if (giu >= 3000)  { suKienNut("BOM NUOC", "BOM_NUOC", 1200, 300); if (dangBom) tatBom("NUT_NHAN"); else batBom(5000, false); }
    else if (giu >= 500)   { suKienNut("CHO AN", "CHO_AN", 2000, 250); choAnThu(); }
    else Serial.println(F("  qua ngan, bo qua"));
  }
}

// =========================== LỆNH ===========================
void xuLyLenh(String c) {
  c.trim();
  if (c.length() == 0) return;
  String hoa = c; hoa.toUpperCase();
  Serial.print(F("[LENH] ")); Serial.println(c);
  hienThongBao(String("Lenh: ") + hoa);

  int y, mo, d, h, mi, se;
  if (hoa == "HELLO")       guiDT(F("OK,Xin chao tu tram thu cung!"));
  else if (hoa == "BEEP")   { bip(2000, 300); guiDT(F("OK,BEEP")); }
  else if (hoa == "TIME")   guiDT(String("OK,TIME,") + gioHienTai());
  else if (hoa == "TEMP")   { if (rtcOk) guiDT(String("OK,TEMP,") + String(rtc.getTemperature(), 1)); else guiDT(F("ERR,KHONG_CO_RTC")); }
  else if (hoa == "STATUS") guiDT(String("D,") + gioHienTai() + "," + (rtcOk ? String(rtc.getTemperature(), 1) : String("--")) + "," + (daKetNoi ? "BT" : "--"));
  else if (hoa == "SENSOR") guiDT(String("S,") + chuoiCamBien());
  else if (hoa.startsWith("QUAY ")) {
    long v = hoa.substring(5).toInt();
    if (v < -5 || v > 5 || v == 0) guiDT(F("ERR,QUAY_TU_-5_DEN_5_VONG"));
    else { guiDT(String("OK,QUAY,") + String(v)); quay(v * 2048L); guiDT(F("OK,QUAY_XONG")); }
  }
  else if (hoa == "GOKET") { quay(-512); quay(512); guiDT(F("OK,GOKET")); }
  else if (hoa.startsWith("BOM ")) {
    long g = hoa.substring(4).toInt();
    if (g < 1 || g > 10) guiDT(F("ERR,BOM_TU_1_DEN_10_GIAY")); else batBom(g * 1000UL, false);
  }
  else if (hoa == "STOP")  { tatBom("LENH_STOP"); ngatDongCo(); guiDT(F("OK,STOP")); }
  else if (hoa == "AUTO")  { tuDong = true;  guiDT(F("OK,BOM_TU_DONG_BAT")); }
  else if (hoa == "PAUSE") { tuDong = false; tatBom("TAM_DUNG"); guiDT(F("OK,BOM_TU_DONG_TAT")); }
  else if (hoa == "WEIGHT") { if (canOk) guiDT(String("OK,WEIGHT,") + String(gam, 1)); else guiDT(F("ERR,LOI_CAN")); }
  else if (hoa == "TARE") {
    if (!can.wait_ready_timeout(500)) guiDT(F("ERR,LOI_CAN"));
    else { hc.boBi = docTrungBinh(10); if (!daHieuChuan()) hc.heSo = 420.0f; luuHieuChuan(); soMau = 0; guiDT(F("OK,TARE")); bip(2000, 150); }
  }
  else if (hoa.startsWith("CAL ")) {
    int g = hoa.substring(4).toInt();
    if (g < 10 || g > 2000) guiDT(F("ERR,CAL_TU_10_DEN_2000_GAM"));
    else if (!can.wait_ready_timeout(500)) guiDT(F("ERR,LOI_CAN"));
    else {
      float hs = (docTrungBinh(10) - hc.boBi) / (float)g;
      if (hs > 1.0f || hs < -1.0f) { hc.heSo = hs; luuHieuChuan(); soMau = 0; guiDT(String("OK,CAL,HE_SO,") + String(hs, 2)); bip(2500, 200); }
      else guiDT(F("ERR,CHUA_DAT_VAT_LEN_CAN"));
    }
  }
  else if (hoa.startsWith("SAY ")) guiDT(String("PC: ") + c.substring(4));
  else if (sscanf(hoa.c_str(), "T %d %d %d %d %d %d", &y, &mo, &d, &h, &mi, &se) == 6) {
    if (rtcOk && y >= 2024 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h < 24 && mi < 60 && se < 60) {
      rtc.adjust(DateTime(y, mo, d, h, mi, se));
      guiDT(String("OK,DA_CHINH_GIO,") + gioHienTai()); bip(2500, 100);
    } else guiDT(F("ERR,GIO_KHONG_HOP_LE"));
  }
  else { guiDT(String("ERR,LENH_KHONG_RO,") + hoa); bip(600, 200); }
}

void docDong(Stream& s, String& buf) {
  while (s.available()) {
    char ch = s.read();
    if (ch == '\n') { xuLyLenh(buf); buf = ""; }
    else if (ch != '\r' && buf.length() < 40) buf += ch;
  }
}

// =========================== SETUP ===========================
void setup() {
  digitalWrite(PIN_BOM, LOW);          // tắt bơm NGAY khi khởi động
  pinMode(PIN_BOM, OUTPUT);
  Serial.begin(9600);
  bt.begin(9600);
  pinMode(PIN_NUT, INPUT_PULLUP);
  pinMode(PIN_STATE, INPUT);
  pinMode(PIN_COI, OUTPUT);
  coiTat();
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_PHAO, INPUT_PULLUP);
  napHieuChuan();
  dongCo.setSpeed(12);
  ngatDongCo();
  can.begin(PIN_HX_DT, PIN_HX_SCK);

  Wire.begin();
  Wire.setWireTimeout(3000, true);
  Serial.println(F("=== TEST CUM 1 + 2 + 3 ==="));
  Serial.println(F("Quet I2C:"));
  for (uint8_t a = 1; a < 127; a++) if (coThietBi(a)) {
    Serial.print(F("  0x")); if (a < 16) Serial.print('0'); Serial.print(a, HEX);
    if (a == 0x27 || a == 0x3F) Serial.println(F("  LCD"));
    else if (a == 0x68) Serial.println(F("  DS3231"));
    else if (a == 0x57) Serial.println(F("  EEPROM tren DS3231 (binh thuong)"));
    else Serial.println();
  }

  uint8_t addr = coThietBi(0x27) ? 0x27 : (coThietBi(0x3F) ? 0x3F : 0);
  if (addr) { lcd = new LiquidCrystal_I2C(addr, 16, 2); lcd->init(); lcd->backlight(); }
  else Serial.println(F("LOI: khong thay LCD"));

  rtcOk = coThietBi(0x68) && rtc.begin();
  if (!rtcOk) Serial.println(F("LOI: khong thay DS3231"));
  else if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    Serial.println(F("DS3231 mat gio -> da dat theo gio may tinh"));
  }

  lcdDong(0, "Tram thu cung");
  lcdDong(1, rtcOk ? "Cum 1-7 san sang" : "Loi DS3231!");
  bipCho(1500, 120); bipCho(2000, 120); bipCho(2500, 200);     // 3 tiếng = còi OK
  bonCoNuoc = digitalRead(PIN_PHAO) == LOW;
  canOk = can.wait_ready_timeout(1000);
  if (!canOk) Serial.println(F("LOI: HX711 khong phan hoi -> kiem tra DT D4, SCK D5, VCC, GND"));
  if (!daHieuChuan()) Serial.println(F("Can CHUA hieu chuan: dat bat rong -> go TARE, dat vat mau -> go CAL <so gam>"));
  Serial.println(F("San sang. Lenh: HELLO BEEP TIME TEMP STATUS SENSOR WEIGHT TARE CAL QUAY GOKET BOM STOP AUTO PAUSE T ..."));
  delay(800);
}

// ============================ LOOP ============================
void loop() {
  // Tắt còi đúng giờ
  if (dangKeu && (long)(millis() - coiTatLuc) >= 0) { coiTat(); dangKeu = false; }

  // Cụm 1: nút
  xuLyNut();

  // Cụm 3: lệnh từ điện thoại và từ Serial Monitor
  docDong(bt, bufBT);
  docDong(Serial, bufUSB);

  // Cụm 3: trạng thái kết nối
  bool kn = digitalRead(PIN_STATE) == HIGH;
  if (kn != daKetNoi) {
    daKetNoi = kn;
    Serial.println(kn ? F("*** DIEN THOAI DA KET NOI ***") : F("*** MAT KET NOI ***"));
    if (kn) { bip(2500, 150); guiDT(F("OK,KET_NOI_THANH_CONG")); hienThongBao(F("BT da ket noi")); }
    else    { bip(700, 300); hienThongBao(F("BT mat ket noi")); }
  }

  // Cụm 5: cân (đọc liên tục, không chặn)
  docCan();

  // Cụm 7: bơm (kiểm tra liên tục khi đang bơm)
  capNhatBom();

  // Cụm 4: đọc cảm biến mỗi giây
  static unsigned long truocCB = 0;
  if (millis() - truocCB >= 1000) {
    truocCB = millis();
    docCamBien();
    Serial.print(F("[CB] cach ")); Serial.print(kc); Serial.print(F(" cm | hat ")); Serial.print(pctHat);
    Serial.print(F(" % | nuoc bat ")); Serial.print(mucNuoc); Serial.print(F(" | bon ")); Serial.print(bonCoNuoc ? F("CO NUOC") : F("HET NUOC"));
    Serial.print(F(" | can ")); if (canOk) { Serial.print(gam, 1); Serial.print(F(" g")); } else Serial.print(F("LOI"));
    Serial.print(F(" | bom ")); Serial.println(dangBom ? F("CHAY") : (khoaBom ? F("KHOA") : (tuDong ? F("TU DONG") : F("TAT"))));
  }

  // Cụm 2: cập nhật LCD mỗi giây, luân phiên trang giờ / trang cảm biến mỗi 3 giây
  static unsigned long truocLcd = 0;
  if (millis() - truocLcd >= 1000) {
    truocLcd = millis();
    char d0[17], d1[17];
    uint8_t trang = (millis() / 3000) % 3;
    bool trangCB = trang == 1;
    if (trang == 2) {
      if (canOk) snprintf(d0, sizeof(d0), "Can bat:%5d g", (int)gam); else strcpy(d0, "Can: LOI HX711");
      strcpy(d1, daHieuChuan() ? (matBat ? "MAT BAT AN!" : "Hieu chuan: OK") : "Chua hieu chuan");
      if ((long)(thongBaoDen - millis()) > 0) strcpy(d1, thongBao);
    } else if (trangCB) {
      if (pctHat >= 0) snprintf(d0, sizeof(d0), "Hat:%3d%% %3dcm", pctHat, kc); else strcpy(d0, "Hat: loi sieu am");
      snprintf(d1, sizeof(d1), "Nuoc:%4d Bon:%s", mucNuoc, bonCoNuoc ? "OK" : "HET");
      if ((long)(thongBaoDen - millis()) > 0) strcpy(d1, thongBao);
    } else if (rtcOk) {
      DateTime t = rtc.now();
      snprintf(d0, sizeof(d0), "%02d:%02d:%02d  BT:%s", t.hour(), t.minute(), t.second(), daKetNoi ? "OK" : "--");
      if ((long)(thongBaoDen - millis()) > 0) strcpy(d1, thongBao);
      else snprintf(d1, sizeof(d1), "%02d/%02d/%04d %dC", t.day(), t.month(), t.year(), (int)rtc.getTemperature());
    } else {
      snprintf(d0, sizeof(d0), "--:--:--  BT:%s", daKetNoi ? "OK" : "--");
      if ((long)(thongBaoDen - millis()) > 0) strcpy(d1, thongBao); else strcpy(d1, "Loi DS3231!");
    }
    lcdDong(0, d0);
    lcdDong(1, d1);
  }

  // Cụm 3: gửi dữ liệu định kỳ mỗi 5 giây khi có kết nối
  static unsigned long truocDT = 0;
  if (daKetNoi && millis() - truocDT >= 5000) {
    truocDT = millis();
    guiDT(String("D,") + gioHienTai() + "," + (rtcOk ? String(rtc.getTemperature(), 1) : String("--")) + "," + chuoiCamBien());
  }
}