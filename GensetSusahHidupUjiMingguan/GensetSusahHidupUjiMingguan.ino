/*
 * Pengingat Uji Mingguan Genset — ESP32 + RTC DS3231
 *
 * Genset susah hidup saat mati lampu biasanya karena lama
 * tidak diuji: aki lemah, bensin basi, karburator kotor.
 * Alat ini mengingatkan uji tiap minggu (buzzer + LED merah),
 * mendeteksi output genset lewat adaptor USB 5V kecil yang
 * dicolok ke stopkontak genset (sense terisolasi, dibagi
 * resistor ke GPIO34), membaca tegangan aki lewat pembagi
 * 100k/27k ke GPIO35, dan mencatat tanggal uji terakhir.
 *
 * JUJUR: alat ini TIDAK menstarter genset dan tidak
 * memperbaiki karburator/bensin. Tanpa transfer switch/ATS
 * jangan sambung genset ke instalasi rumah. Uji di ruang
 * berventilasi, gas buang genset beracun.
 *
 * Video YouTube (Short): https://youtube.com/shorts/vcotTE7FA9E
 * Video tutorial lengkap: https://www.youtube.com/watch?v=VkVgtVsUQOk
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 * (link video Short menyusul di header ini sesudah publish)
 */

#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>

// ---------------- Konfigurasi ----------------
const int PIN_BUZZER = 13;
const int PIN_LED_MERAH = 25;    // jatuh tempo uji
const int PIN_LED_HIJAU = 26;    // uji minggu ini lulus
const int PIN_LED_KUNING = 27;   // aki lemah
const int PIN_TOMBOL = 14;       // tunda pengingat 1 jam
const int PIN_SENSE_OUTPUT = 34; // ADC, adaptor USB via 10k/15k
const int PIN_SENSE_AKI = 35;    // ADC, aki via 100k/27k

const int HARI_UJI = 6;          // 0=Minggu ... 6=Sabtu
const int JAM_UJI = 9;           // jam mulai pengingat
const int MENIT_UJI = 0;
const unsigned long OUTPUT_STABIL_MS = 60000UL;  // 60 detik lulus
const unsigned long TUNDA_MS = 3600000UL;        // tombol: 1 jam
const float AKI_LEMAH_V = 11.8f;                 // di bawah: cas
const float SENSE_OUTPUT_AMBANG_V = 2.0f;        // dari adaptor 5V
// Kalibrasi dengan multimeter: tegangan aki = tegangan pin x
// (100k+27k)/27k x faktor ini.
const float AKI_RASIO_PEMBAGI = 127.0f / 27.0f;
const float AKI_KALIBRASI = 1.0f;
const float ADC_REF_V = 3.3f;
const float ADC_MAKS = 4095.0f;

RTC_DS3231 rtc;
LiquidCrystal_I2C lcd(0x27, 16, 2);
Preferences prefs;

bool jatuhTempo = false;
bool ujiLulusMingguIni = false;
unsigned long outputSejakMs = 0;   // 0 = output belum terdeteksi
unsigned long tundaSampaiMs = 0;
unsigned long buzzerTerakhirMs = 0;
uint32_t hariUjiTerakhir = 0;      // unixtime / 86400

float bacaTeganganPin(int pin) {
  // Rata-rata 16 sampel supaya bacaan ADC lebih tenang.
  long total = 0;
  for (int i = 0; i < 16; i++) total += analogRead(pin);
  return (total / 16.0f) / ADC_MAKS * ADC_REF_V;
}

float bacaTeganganAki() {
  return bacaTeganganPin(PIN_SENSE_AKI) * AKI_RASIO_PEMBAGI *
         AKI_KALIBRASI;
}

bool outputGensetAda() {
  return bacaTeganganPin(PIN_SENSE_OUTPUT) >= SENSE_OUTPUT_AMBANG_V;
}

uint32_t nomorHari(const DateTime &waktu) {
  return waktu.unixtime() / 86400UL;
}

// Jatuh tempo bila sudah lewat jadwal uji minggu ini dan
// belum ada uji lulus pada/ sesudah hari jadwal itu.
bool hitungJatuhTempo(const DateTime &sekarang) {
  int selisihHari = (sekarang.dayOfTheWeek() - HARI_UJI + 7) % 7;
  DateTime jadwal(sekarang.year(), sekarang.month(), sekarang.day(),
                  JAM_UJI, MENIT_UJI, 0);
  jadwal = jadwal - TimeSpan(selisihHari, 0, 0, 0);
  if (sekarang < jadwal) {
    // Jadwal minggu ini belum tiba: pakai jadwal minggu lalu.
    jadwal = jadwal - TimeSpan(7, 0, 0, 0);
  }
  return hariUjiTerakhir < nomorHari(jadwal);
}

void bunyiPengingat() {
  unsigned long sekarangMs = millis();
  if (sekarangMs < tundaSampaiMs) return;
  if (sekarangMs - buzzerTerakhirMs >= 2000UL) {
    buzzerTerakhirMs = sekarangMs;
    digitalWrite(PIN_BUZZER, HIGH);
    delay(180);
    digitalWrite(PIN_BUZZER, LOW);
  }
}

void tampilLayar(const DateTime &sekarang, float akiV, bool outputAda) {
  lcd.setCursor(0, 0);
  if (outputAda) {
    unsigned long stabilDetik =
        outputSejakMs ? (millis() - outputSejakMs) / 1000UL : 0;
    lcd.print("OUTPUT ADA ");
    lcd.print(stabilDetik);
    lcd.print("d   ");
  } else if (jatuhTempo) {
    lcd.print("WAKTUNYA UJI!   ");
  } else {
    lcd.print("GENSET SIAP     ");
  }
  lcd.setCursor(0, 1);
  lcd.print("Aki ");
  lcd.print(akiV, 1);
  lcd.print("V ");
  if (hariUjiTerakhir > 0) {
    DateTime terakhir(hariUjiTerakhir * 86400UL);
    lcd.print(terakhir.day());
    lcd.print("/");
    lcd.print(terakhir.month());
    lcd.print("   ");
  } else {
    lcd.print("blm uji ");
  }
  (void)sekarang;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_LED_KUNING, OUTPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  analogReadResolution(12);

  Wire.begin(21, 22);  // SDA, SCL untuk RTC + LCD
  lcd.init();
  lcd.backlight();
  if (!rtc.begin()) {
    lcd.print("RTC tidak ada!");
    Serial.println("RTC DS3231 tidak terdeteksi");
  }
  // Sekali saja bila RTC baru: rtc.adjust(DateTime(F(__DATE__),
  // F(__TIME__)));

  prefs.begin("genset-uji", false);
  hariUjiTerakhir = prefs.getUInt("hariUji", 0);
}

void loop() {
  DateTime sekarang = rtc.now();
  float akiV = bacaTeganganAki();
  bool outputAda = outputGensetAda();

  jatuhTempo = hitungJatuhTempo(sekarang);
  ujiLulusMingguIni = !jatuhTempo;

  // Tombol: tunda bunyi pengingat 1 jam (LED tetap menyala).
  if (digitalRead(PIN_TOMBOL) == LOW) {
    tundaSampaiMs = millis() + TUNDA_MS;
    delay(250);  // anti-bouncing sederhana
  }

  // Uji lulus bila output stabil terus selama 60 detik.
  if (outputAda) {
    if (outputSejakMs == 0) outputSejakMs = millis();
    if (millis() - outputSejakMs >= OUTPUT_STABIL_MS &&
        hariUjiTerakhir != nomorHari(sekarang)) {
      hariUjiTerakhir = nomorHari(sekarang);
      prefs.putUInt("hariUji", hariUjiTerakhir);
      Serial.println("Uji genset lulus, tanggal dicatat");
    }
  } else {
    outputSejakMs = 0;
  }

  digitalWrite(PIN_LED_MERAH, jatuhTempo && !outputAda ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, ujiLulusMingguIni ? HIGH : LOW);
  digitalWrite(PIN_LED_KUNING, akiV < AKI_LEMAH_V ? HIGH : LOW);
  if (jatuhTempo && !outputAda) bunyiPengingat();

  tampilLayar(sekarang, akiV, outputAda);
  delay(500);
}
