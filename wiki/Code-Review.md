# Hasil Review Kode Firmware

> **Cakupan:** Seluruh *firmware* [`flying_wing_fc/`](../flying_wing_fc/) (target utama RP2040-Zero, PCB VaniFlight V1.0)
> **Versi yang direview:** `v0.5.0` (review awal), dievaluasi ulang setelah `v0.5.1`
> **Status per:** `v0.5.2` (2026-12-02)

Dokumen ini mencatat temuan review kode: bug, risiko keselamatan, dan kualitas kode. Temuan yang sudah diperbaiki dirinci di [CHANGELOG](../CHANGELOG.md); dokumen ini fokus pada **apa yang masih terbuka** dan **cara memverifikasinya** sebelum terbang.

> **⚠️ Belum diuji di hardware:** Semua perbaikan di `v0.5.1` dan `v0.5.2` baru diverifikasi lewat *compile* dan simulasi *host-side*. Lakukan cek meja di bawah (baling-baling dilepas) sebelum terbang.

---

## Ringkasan Status

| Kategori | Sudah Diperbaiki | Masih Terbuka |
| :--- | :---: | :---: |
| 🔴 Kritis (bisa menyebabkan jatuh / cedera) | 6 | 0 |
| 🟠 Tinggi | 3 | 7 |
| 🟡 Sedang / Kecil | 1 | 11 |

---

## Sudah Diperbaiki

### `v0.5.1` — Failsafe, Arming, Kalibrasi Gyro, AHRS
1. **Failsafe tanpa GPS men-*disarm* pesawat di udara**, mode jatuh ke `MANUAL` dengan stik tengah, dan pilot wajib *re-arm* saat sinyal kembali. Kini tetap ARMED, motor mati, mode `ANGLE` sayap datar.
2. **RTH *failsafe* bisa *disarm* di tengah jalan** karena satu paket GPS dengan satelit < 4. Kini RTH terkunci sampai sinyal kembali, ditambah deteksi mendarat (diam > 10 detik).
3. **Arming *level-triggered***: pesawat bisa arm sendiri ketika GPS *lock*, pesawat didatarkan, atau *throttle* diturunkan sementara sakelar masih `ON`. Kini *edge-triggered* (flag `ARM_SW_CYCLE`).
4. **Kegagalan kalibrasi gyro saat *boot* diabaikan** (bias 0, MPU-6050 bisa ±20 dps). Kini flag `GYRO_CAL` memblokir *arming* dan kalibrasi diulang otomatis.
5. **Madgwick tanpa kompensasi sentripetal**: saat *loiter*, bank 20° terbaca ~1° setelah 60 detik (risiko *spiral dive*). Kini dikoreksi dengan `ω × v`.
6. **Build STM32 (Omnibus F4) gagal *compile*** (`fail_count_`, `softwareEsp32Passthrough`). *(🟠)*

### `v0.5.2` — Pesawat Memuntir Saat *Launch*
7. **Regresi `v0.5.1`**: asumsi kecepatan 14 m/s aktif saat pesawat masih di tangan sehingga gerakan pilot terbaca sebagai kemiringan palsu (yaw 8 dps selama 3 detik menghasilkan roll palsu 11,3°). Kini hanya dipakai setelah *launch* terdeteksi ([`launch.h`](../flying_wing_fc/launch.h)).
8. **Integral PID menumpuk saat pesawat dipegang** dengan motor menyala (simulasi 3 detik: roll −13 µs, pitch −32 µs). Kini ditahan sampai *launch*. *(🟠)*
9. **Kendali roll hilang saat servo mentok** (pitch besar saat tarik naik). Kini *mixer* memprioritaskan roll. *(🟠)*
10. Akumulator kalibrasi gyro otomatis tidak terinisialisasi jika IMU baru terdeteksi setelah *boot*. *(🟡)*

---

## Masih Terbuka — 🟠 Tinggi

| # | Temuan | Lokasi | Dampak | Saran Perbaikan |
| :-: | :--- | :--- | :--- | :--- |
| 1 | **CRSF tanpa cek CRC8** | [`rc_input.h:609`](../flying_wing_fc/rc_input.h) | *Frame* rusak diterima sebagai channel valid (lonjakan stik / sakelar palsu) | Validasi CRC8 (poly `0xD5`) di akhir *frame* |
| 2 | **I2C 100 kHz** (dokumentasi menyebut 400 kHz) | [`imu.h:110`](../flying_wing_fc/imu.h) | Baca MPU-6050 ~1,6 ms + baro ~0,8 ms; loop tidak konsisten 500 Hz | `Wire.setClock(400000)`, uji stabilitas kabel |
| 3 | **PPM hanya 8 channel**, padahal mode & autotrim di CH9/CH10 | [`rc_input.h:214`](../flying_wing_fc/rc_input.h), [`:302`](../flying_wing_fc/rc_input.h) | Receiver PPM selalu terkunci di `MANUAL` | Decode hingga 10 channel atau pindahkan mode ke CH5–CH8 untuk PPM |
| 4 | **Settings EEPROM** | [`flying_wing_fc.ino:109`](../flying_wing_fc/flying_wing_fc.ino), [`settings.h:217`](../flying_wing_fc/settings.h) | `ANGLE_KP_PITCH` tidak terpakai (pitch memakai gain roll); gain di EEPROM diam-diam menimpa `config.h`; gain tidak dicek NaN | Simpan `angle_kp_pitch` terpisah, validasi rentang gain, versi struct |
| 5 | **Target non-RP2040 tidak fungsional** | [`rc_input.h:197`](../flying_wing_fc/rc_input.h), [`:201`](../flying_wing_fc/rc_input.h) | ESP32/Teensy: baud RC selalu 115200 (SBUS/CRSF tidak jalan); STM32: GPS dibaca dari port RC | Perbaiki atau tandai resmi sebagai tidak didukung |
| 6 | **`platformio.ini`** tanpa `lib_deps` Adafruit NeoPixel, `board = pico` | [`platformio.ini`](../platformio.ini) | Build `pio` di mesin bersih kemungkinan gagal | Tambah `lib_deps`, board RP2040-Zero |
| 7 | **Motor ~52% saat sakelar RTH dinyalakan di darat** setelah ARMED | [`mixer.h:156`](../flying_wing_fc/mixer.h) | Motor tiba-tiba berputar walau stik gas nol | Wajibkan *launch* terdeteksi sebelum *cruise throttle* RTH |

## Masih Terbuka — 🟡 Sedang / Kecil

| # | Temuan | Lokasi |
| :-: | :--- | :--- |
| 1 | Lonjakan D-term saat pindah `MANUAL` → `ANGLE` (`reset()` mengeset `prev_meas_dps = 0`, bukan gyro saat ini) | [`pid.h:41`](../flying_wing_fc/pid.h) |
| 2 | Mode `ACRO` tidak bisa dipilih dari sakelar; perintah CLI `[m]` langsung ditimpa RC | [`telemetry_cli.h:364`](../flying_wing_fc/telemetry_cli.h) |
| 3 | Baro tidak pernah *reconnect* setelah dianggap putus; `read16LE` tidak cek error I2C | [`baro.h:110`](../flying_wing_fc/baro.h) |
| 4 | GPS: Home dikunci saat *fix* pertama (bukan saat arm); `course_valid` tetap true saat kecepatan 0 | [`gps.h:357`](../flying_wing_fc/gps.h), [`:548`](../flying_wing_fc/gps.h) |
| 5 | `configureUbloxM10()` tidak pernah dipanggil (dan `CFG-PRT` tidak relevan untuk M10) | [`gps.h:59`](../flying_wing_fc/gps.h) |
| 6 | Koordinat disimpan sebagai `float` (presisi bujur ~0,7 m di Indonesia) | [`gps.h`](../flying_wing_fc/gps.h) |
| 7 | `rgb_led.show()` dipanggil 500×/detik saat ARMED; cukup saat status berubah | [`flying_wing_fc.ino:78`](../flying_wing_fc/flying_wing_fc.ino) |
| 8 | Telemetri Serial 10 Hz (~250 byte) dicetak di dalam loop kendali (risiko jitter / blok) | [`telemetry_cli.h`](../flying_wing_fc/telemetry_cli.h) |
| 9 | Deteksi mendarat saat *failsafe* tanpa GPS hanya memakai gyro; *glide* di udara sangat tenang bisa dianggap mendarat (motor sudah mati, jadi hanya mempersulit *re-arm*) | [`rc_input.h`](../flying_wing_fc/rc_input.h) |
| 10 | Versi di header file (`v0.4.x`) tidak konsisten dengan `FW_VERSION_STR` | semua `*.h` |
| 11 | Simulasi *host-side* (stub Arduino, 42 pengecekan) belum masuk repo, jadi belum bisa dijalankan ulang otomatis | — |

---

## Dicek dan Ternyata Bukan Bug

- **Pemetaan sumbu IMU `ROTATION_DEFAULT`**: matriks akselerometer berdeterminan −1 (cermin), tetapi gyro ditransformasi sebagai vektor aksial sehingga hasilnya konsisten secara matematis (setara cerminan frame FLU). Tanda roll, pitch, dan yaw sesuai komentar di kode.
- **PWM servo RP2040**: pemetaan *slice* (GP2/GP3 Slice 1, GP14 Slice 7A, GP13 Slice 6B, beeper GP15 via SIO) benar dan tidak bertabrakan.

---

## Cek Meja Sebelum Terbang

Lepas baling-baling, buka Serial Monitor (115200), ketik `r`.

| Cek | Langkah | Hasil yang Benar |
| :-: | :--- | :--- |
| **A. Channel** | Gerakkan stik pitch saja | Hanya `CH2` berubah. Jika `CH1` ikut berubah, matikan *mix* Elevon/Delta di remote (FC sudah melakukan *mixing* sendiri) |
| **B. Tanda IMU** | Turunkan sayap **kanan**; angkat **hidung** | `R` positif; `P` positif. Jika terbalik/tertukar, `BOARD_ROTATION` salah |
| **C. Arah koreksi** | Sakelar mode tengah (`ANGLE`), turunkan sayap kanan; angkat hidung | Elevon kanan turun & kiri naik; kedua elevon turun. Jika memperparah kemiringan = *positive feedback* |
| **D. Arah stik (MANUAL)** | Stik roll kanan; tarik stik pitch | Elevon kanan naik & kiri turun; kedua elevon naik |
| **E. Failsafe** | ARMED (gas nol), cabut receiver | Mode `ANGLE`, motor `1000 µs`; pasang lagi → langsung terkendali |
| **F. Arming** | Nyalakan sakelar Arm sebelum GPS *lock*, tunggu *lock* | Tidak arm sendiri; flag `ARM_SW_CYCLE` |
| **G. Kalibrasi gyro** | Goyang pesawat saat *boot*, lalu diamkan | Flag `GYRO_CAL`, lalu bunyi *beep* sukses setelah diam |

### Diagnosis Pesawat Memuntir Saat *Launch*

| Gejala | Kemungkinan Penyebab |
| :--- | :--- |
| Berguling cepat ke satu sisi begitu dilepas, juga saat cek C | Arah koreksi IMU terbalik (`BOARD_ROTATION`) |
| Bank ke satu sisi saat menahan stik naik | *Mix* Elevon/Delta aktif di remote (cek A) |
| Berguling berlawanan arah putaran baling-baling, juga di `MANUAL` | Torsi motor; kurangi gas saat lempar atau tambah *throw* elevon |
| Pelan miring ke sudut tertentu lalu bertahan | Kalibrasi gyro/level trim (lakukan `[c]` di meja datar) |

---

## Catatan Operasional

- **Failsafe receiver wajib di-set** ke *No Pulses*/Off (FlySky iBUS/SBUS). Jika receiver tetap mengirim nilai terakhir saat sinyal hilang, FC tidak dapat mendeteksi *failsafe*.
- Sesuaikan `AHRS_ASSUMED_AIRSPEED_MPS` di [`config.h`](../flying_wing_fc/config.h) dengan kecepatan jelajah pesawat.
- Lempar dengan tegas dan sayap datar; hindari memegang pesawat dengan motor menyala > 5 detik sebelum dilempar.

## Metode Verifikasi

- `arduino-cli compile` untuk `rp2040:rp2040:waveshare_rp2040_zero` dan `STMicroelectronics:stm32:GenF4:pnum=GENERIC_F405RGTX`.
- Simulasi *host-side* (stub `Arduino.h`/`Wire.h`, *frame* iBUS, data IMU sintetis): arming, failsafe, RTH, deteksi mendarat, kalibrasi gyro otomatis, AHRS saat belok, detektor *launch*, integral PID, dan *mixer* saturasi — 42/42 lulus.
