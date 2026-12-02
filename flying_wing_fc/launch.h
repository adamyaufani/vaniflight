/*
 * ============================================================================
 * @file        launch.h
 * @project     Flying Wing Autonomous Flight Controller
 * @version     v0.5.2
 * @since       v0.5.2 (2026-12-02)
 * @brief       Deteksi Launch (Hand-Launch / Takeoff) & Sumber Kecepatan AHRS
 *
 * Selama pesawat ARMED tetapi masih dipegang di tangan, FC tidak boleh berperilaku
 * seolah sedang terbang:
 *   - Integral PID akan menumpuk (pesawat tidak bisa bergerak) -> servo tidak netral saat dilepas.
 *   - Asumsi kecepatan jelajah pada kompensasi sentripetal membuat gerakan badan pilot
 *     terbaca sebagai sayap miring (simulasi: yaw 8 dps selama 3 detik -> roll palsu 11 deg).
 * Keduanya membuat pesawat memuntir saat dilempar di mode ANGLE.
 *
 * Riwayat Perubahan (Changelog):
 *   - v0.5.2 (2026-12-02): Implementasi awal (akselerasi lemparan, kecepatan GPS, cadangan gas).
 * ============================================================================
 */
#ifndef LAUNCH_H
#define LAUNCH_H

#include <Arduino.h>
#include "config.h"

class LaunchDetector {
public:
  bool launched = false; // True sejak launch terdeteksi sampai DISARM

  void update(bool armed, float throttle_norm, float accel_mag_g, bool gps_fix, float gps_speed_mps) {
    if (!armed) {
      launched      = false;
      accel_active_ = false;
      thr_active_   = false;
      return;
    }
    if (launched) return;

    uint32_t now = millis();

    // 1. Lonjakan akselerasi lemparan (harus bertahan, bukan sekadar puncak getaran motor)
    if (isfinite(accel_mag_g) && accel_mag_g >= LAUNCH_ACCEL_G) {
      if (!accel_active_) {
        accel_active_   = true;
        accel_since_ms_ = now;
      } else if (now - accel_since_ms_ >= LAUNCH_ACCEL_MS) {
        launched = true;
      }
    } else {
      accel_active_ = false;
    }

    // 2. Pesawat sudah melaju (takeoff landasan / bungee / lemparan pelan)
    if (gps_fix && isfinite(gps_speed_mps) && gps_speed_mps >= LAUNCH_GPS_SPEED_MPS) {
      launched = true;
    }

    // 3. Cadangan tanpa GPS jika lemparan terlalu pelan untuk terdeteksi akselerometer
    if (throttle_norm > 0.15f) {
      if (!thr_active_) {
        thr_active_   = true;
        thr_since_ms_ = now;
      } else if (now - thr_since_ms_ >= LAUNCH_THROTTLE_FALLBACK_MS) {
        launched = true;
      }
    } else {
      thr_active_ = false;
    }
  }

private:
  bool     accel_active_   = false;
  bool     thr_active_     = false;
  uint32_t accel_since_ms_ = 0;
  uint32_t thr_since_ms_   = 0;
};

// Kecepatan untuk kompensasi sentripetal AHRS (m/s, 0 = kompensasi mati):
// - GPS fix  -> selalu ikuti kecepatan GPS (diam di tanah = 0, meski sudah ARMED)
// - Tanpa GPS -> asumsi kecepatan jelajah HANYA setelah launch terdeteksi
inline float ahrsSpeedHint(bool launched, bool gps_fix, float gps_speed_mps) {
  if (gps_fix) return gps_speed_mps;
  return launched ? AHRS_ASSUMED_AIRSPEED_MPS : 0.0f;
}

#endif // LAUNCH_H
