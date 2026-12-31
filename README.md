# Pengingat Uji Mingguan Genset — ESP32 + RTC

Genset susah hidup saat mati lampu biasanya karena lama
tidak diuji: aki lemah, bensin basi, karburator kotor —
ketahuannya justru saat darurat. Alat ini mengingatkan uji
tiap minggu: Sabtu jam 09:00 buzzer berbunyi dan LED merah
menyala sampai genset diuji manual dan outputnya
terdeteksi. Tanggal uji terakhir dicatat, tegangan aki
dipantau terus.

Video YouTube (Short): https://youtube.com/shorts/vcotTE7FA9E
Video tutorial lengkap: https://www.youtube.com/watch?v=VkVgtVsUQOk
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. RTC DS3231 menjaga jadwal. Tiap Sabtu 09:00 (bisa
   diubah di konfigurasi sketch) alat masuk keadaan jatuh
   tempo: buzzer berbunyi berkala, LED merah menyala.
2. Pemilik menyalakan genset manual seperti biasa. Adaptor
   USB 5V kecil yang dicolok ke stopkontak output genset
   memberi sinyal sense 5V terisolasi ke ESP32 lewat
   pembagi resistor 10k/15k (GPIO34).
3. Output stabil 60 detik = uji lulus. Tanggal uji
   disimpan di memori NVS, LED hijau menyala, buzzer
   berhenti. Anjuran tetap uji genset sekitar 5 menit
   dengan beban ringan.
4. Tegangan aki dibaca lewat pembagi 100k/27k (GPIO35).
   Di bawah 11,8V LED kuning menyala: aki perlu dicas.
5. Tombol menunda bunyi pengingat 1 jam (LED tetap
   menyala). LCD menampilkan status output, tegangan aki,
   dan tanggal uji terakhir.

## Jujur dulu

- Alat ini **tidak menstarter genset** dan tidak
  memperbaiki karburator, busi, atau bensin basi. Dia
  hanya mengingatkan uji dan mencatat hasilnya supaya
  kelemahan ketahuan saat uji, bukan saat mati lampu.
- **Tanpa transfer switch/ATS, jangan sambung output
  genset ke instalasi rumah.** Tegangan balik ke jaringan
  PLN bisa membahayakan petugas. Beban uji colok langsung
  ke stopkontak genset saja.
- Uji genset di ruang terbuka/berventilasi: gas buang
  genset beracun. Jauhkan dari bensin cadangan.
- Sisi 220V hanya masuk adaptor USB kecil. Jangan pernah
  menyambung 220V langsung ke pin ESP32.
- Pembacaan aki perkiraan ADC ESP32; kalibrasi
  `AKI_KALIBRASI` dengan multimeter sebelum percaya
  angkanya.
- Belum dites fisik oleh pembuat video; angka di video
  (aki 12,6V vs 11,2V) adalah contoh tegangan aki
  istirahat sehat vs lemah.

## Wiring

| Dari | Ke | Catatan |
|---|---|---|
| Adaptor 5V PLN + | ESP32 VIN | daya ESP32 |
| Adaptor 5V PLN GND | GND bersama | |
| LCD 16x2 I2C VCC | 5V | alamat 0x27 |
| LCD SDA / SCL | GPIO21 / GPIO22 | I2C |
| RTC DS3231 VCC | ESP32 3V3 | |
| RTC SDA / SCL | GPIO21 / GPIO22 | bus I2C sama |
| Stopkontak output genset | Adaptor USB 5V kecil | sense terisolasi |
| Adaptor USB +5V | GPIO34 lewat 10k, node ke GND lewat 15k | 5V menjadi 3,0V |
| Adaptor USB GND | GND bersama | |
| Aki genset +12V | GPIO35 lewat 100k, node ke GND lewat 27k | 14,4V menjadi ±3,06V |
| Aki genset − | GND bersama | |
| Buzzer aktif 5V + | 5V | |
| Buzzer − | Kolektor 2N2222 | emitor ke GND, basis GPIO13 lewat 1k |
| LED merah | GPIO25 lewat 220 ohm | jatuh tempo uji |
| LED hijau | GPIO26 lewat 220 ohm | uji lulus |
| LED kuning | GPIO27 lewat 220 ohm | aki lemah |
| Tombol tunda | GPIO14 ke GND | pull-up internal |

Skema lengkap: `schematic.png`.

## Compile terverifikasi

arduino-cli 1.6.0, FQBN `esp32:esp32:esp32`, core ESP32
4.0.0, library RTClib + LiquidCrystal I2C (ZIP di folder
`libraries/`).

- Sketch: 337.077 byte (25% dari 1.310.720)
- Variabel global: 24.848 byte (7% dari 327.680)

## Konfigurasi di sketch

`HARI_UJI` (0=Minggu … 6=Sabtu), `JAM_UJI`, `MENIT_UJI`,
`OUTPUT_STABIL_MS` (60 detik), `TUNDA_MS` (1 jam),
`AKI_LEMAH_V` (11,8V), `AKI_KALIBRASI`. RTC baru: aktifkan
sekali baris `rtc.adjust(...)` di `setup()` untuk menyetel
jam, lalu nonaktifkan lagi.

## Lisensi

MIT — lihat `LICENSE`.
