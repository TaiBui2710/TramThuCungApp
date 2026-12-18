/*
 * CỤM 1: Nút D2 + còi A2
 * Nhấn ngắn = CHO AN | giữ 3 s = BOM NUOC | giữ 10 s = XOA LOI
 */
const uint8_t PIN_NUT = 2, PIN_COI = A2;
bool dangNhan = false;
unsigned long batDau = 0;

void bip(int f, int ms) { tone(PIN_COI, f, ms); delay(ms + 30); }

void setup() {
  Serial.begin(9600);
  pinMode(PIN_NUT, INPUT_PULLUP);
  pinMode(PIN_COI, OUTPUT);
  Serial.println(F("=== CUM 1: NUT + COI ==="));
  bip(1500, 120); bip(2000, 120); bip(2500, 200);
}

void loop() {
  bool nhan = digitalRead(PIN_NUT) == LOW;
  if (nhan && !dangNhan) { delay(30); if (digitalRead(PIN_NUT) == LOW) { dangNhan = true; batDau = millis(); } }
  if (!nhan && dangNhan) {
    delay(30);
    if (digitalRead(PIN_NUT) == HIGH) {
      dangNhan = false;
      unsigned long giu = millis() - batDau;
      Serial.print(F("Giu ")); Serial.print(giu); Serial.print(F(" ms -> "));
      if (giu >= 10000)     { Serial.println(F("XOA LOI"));  bip(800, 600); }
      else if (giu >= 3000) { Serial.println(F("BOM NUOC")); bip(1200, 150); bip(1200, 150); }
      else if (giu >= 500)  { Serial.println(F("CHO AN"));   bip(2000, 250); }
      else                  Serial.println(F("qua ngan, bo qua"));
    }
  }
}