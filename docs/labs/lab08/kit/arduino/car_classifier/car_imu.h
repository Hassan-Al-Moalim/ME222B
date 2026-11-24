// car_imu.h  ME 222 smart car: IMU, 100 Hz sampling, trigger and 1 s window on the ESP32.
//
// The SAME file is in car_logger/ (data collection) and car_classifier/ (on-car CNN), so the
// windows used for training look exactly like the windows the model sees on the car.
// Change a setting here -> copy this file to BOTH folders, change train_car_cnn.py, re-record.
//
// Wiring: MPU-6050 VCC -> 3V3, GND -> GND, SDA -> GPIO 21, SCL -> GPIO 22
// Axes:   x forward, y left, z up (IMU flat on the chassis, X arrow forward)
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// ------------------------------- settings ----------------------------------
const int   kSampleHz    = 100;             // fixed sampling rate
const int   kChannels    = 6;               // ax ay az [g], gx gy gz [deg/s]
const int   kPre         = 30;              // 0.3 s kept before the trigger
const int   kPost        = 70;              // 0.7 s recorded after it
const int   kWin         = kPre + kPost;    // 100 samples = 1 s
const float kAccTrigG    = 0.20f;           // |a_xy|      > 0.20 g    (brake, accel)
const float kGyroTrigDps = 120.0f;          // |w_z|       > 120 deg/s (turn)
const float kBumpTrigG   = 0.50f;           // |a_z - 1 g| > 0.50 g    (bump)
const int   kRefractory  = 30;              // samples ignored after a window (0.3 s)

struct Window {
  uint32_t seq;                             // windows captured since power-up
  int8_t   label;                           // what captureGate() returned
  float    peak;                            // peak |a - gravity| in g during the window
  float    v[kWin * kChannels];             // row-major: sample t, channel c -> t * 6 + c
};

Adafruit_MPU6050 mpu;
QueueHandle_t winQueue;                     // finished windows: sampler (core 1) -> loop()
volatile uint32_t dropped = 0;              // windows lost because loop() was too slow

// Live values for the web page (written by the sampler, read by the page)
volatile float liveAx = 0, liveAy = 0, liveAz = 0, liveGz = 0;
volatile float peakAxy = 0, peakWz = 0, peakAz = 0;

// Each sketch decides what happens at every sample:
//   return -1 -> no window now;  return k >= 0 -> start a window and store k in Window.label.
// trigger = one of the three trigger conditions is true for this sample.
// msSinceWindow = time since the last window ended (or since power-up).
int captureGate(bool trigger, uint32_t msSinceWindow);

bool imuBegin() {
  Wire.begin(21, 22);
  Wire.setClock(400000);
  if (!mpu.begin()) return false;
  mpu.setAccelerometerRange(MPU6050_RANGE_4_G);     // bump spikes fit
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);          // a fast turn fits with margin
  mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);       // below the 50 Hz Nyquist limit
  return true;
}

static inline bool isTrigger(const float* s) {
  float axy = sqrtf(s[0] * s[0] + s[1] * s[1]);
  return axy > kAccTrigG || fabsf(s[5]) > kGyroTrigDps || fabsf(s[2] - 1.0f) > kBumpTrigG;
}

// Largest values since the last call, for the live bars on the web page; then reset.
void takePeaks(float* axy, float* wz, float* az) {
  *axy = peakAxy; *wz = peakWz; *az = peakAz;
  peakAxy = 0; peakWz = 0; peakAz = 0;
}

void samplerTask(void*) {
  static float ring[kPre][kChannels];
  static Window w;
  int head = 0, filled = 0, post = 0, refractory = 0;
  bool capturing = false;
  uint32_t lastWindowMs = millis();
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(1000 / kSampleHz);
  w.seq = 0;

  for (;;) {
    vTaskDelayUntil(&lastWake, period);             // steady 100 Hz clock

    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);                    // m/s^2 and rad/s
    float s[kChannels] = {
      a.acceleration.x / 9.80665f, a.acceleration.y / 9.80665f, a.acceleration.z / 9.80665f,
      g.gyro.x * 57.29578f,        g.gyro.y * 57.29578f,        g.gyro.z * 57.29578f};

    liveAx = s[0]; liveAy = s[1]; liveAz = s[2]; liveGz = s[5];
    float axy = sqrtf(s[0] * s[0] + s[1] * s[1]), wz = fabsf(s[5]), az = fabsf(s[2] - 1.0f);
    if (axy > peakAxy) peakAxy = axy;
    if (wz > peakWz) peakWz = wz;
    if (az > peakAz) peakAz = az;

    if (capturing) {                                // filling the 0.7 s after the trigger
      for (int c = 0; c < kChannels; c++) w.v[(kPre + post) * kChannels + c] = s[c];
      float p = sqrtf(s[0] * s[0] + s[1] * s[1] + (s[2] - 1.0f) * (s[2] - 1.0f));
      if (p > w.peak) w.peak = p;
      if (++post == kPost) {
        capturing = false;
        if (xQueueSend(winQueue, &w, 0) != pdTRUE) dropped = dropped + 1;
        refractory = kRefractory;
        filled = 0;                                 // refill the 0.3 s history first
        lastWindowMs = millis();
      }
      continue;
    }

    for (int c = 0; c < kChannels; c++) ring[head][c] = s[c];
    head = (head + 1) % kPre;
    if (filled < kPre) filled++;
    if (refractory > 0) { refractory--; continue; }
    if (filled < kPre) continue;

    int label = captureGate(isTrigger(s), millis() - lastWindowMs);
    if (label >= 0) {                               // start a window: copy the history, oldest first
      for (int i = 0; i < kPre; i++) {
        int idx = (head + i) % kPre;
        for (int c = 0; c < kChannels; c++) w.v[i * kChannels + c] = ring[idx][c];
      }
      w.label = (int8_t)label;
      w.peak = 0;
      w.seq++;
      post = 0;
      capturing = true;
    }
  }
}

// Sampling on core 1 at a higher priority than loop(); Wi-Fi runs on core 0.
void startSampler() {
  winQueue = xQueueCreate(4, sizeof(Window));
  xTaskCreatePinnedToCore(samplerTask, "sampler", 4096, nullptr, 3, nullptr, 1);
}
