// car_classifier.ino  ME 222 smart car, stage 3: the trained CNN runs on the car.
//
// Every triggered 1 s window is classified ON the ESP32: brake, accel, turn, bump or normal.
// Results go to (1) the Serial Monitor, (2) a live page on your phone (Wi-Fi "SmartCar-Edge",
// http://192.168.4.1) and (3) optionally the lab's ThingsBoard on the Raspberry Pi. Only events travel.
//
// Test without driving: python/send_test_windows.py (laptop on SmartCar-Edge) sends synthetic
// windows to /test; the ESP32 classifies each one and the phone page shows it, marked TEST.
//
// Board:      ESP32 Dev Module (esp32 by Espressif Systems, Arduino IDE 2.x)
// Libraries:  Adafruit MPU6050 (+ Unified Sensor, BusIO), Chirale_TensorFlowLite,
//             PubSubClient by Nick O'Leary (the same as Labs 6 and 7)
// Files:      car_imu.h   the same sampling, trigger and window as car_logger (copy, do not edit)
//             car_model.h written by train_car_cnn.py / .ipynb (a DEMO model is included)
// Cores:      sampling + CNN on core 1; Wi-Fi and the ThingsBoard upload on core 0.

#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include "car_imu.h"
#include "car_model.h"

#include <Chirale_TensorFlowLite.h>
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"

static_assert(kModelWindow == kWin && kModelChannels == kChannels,
              "car_model.h was trained with another window: retrain or check car_imu.h");

// ------------------------------- settings ----------------------------------
const char* AP_SSID = "SmartCar-Edge";           // the phone joins this network
const char* AP_PASS = "me222-lab";
const float kMinConfidence = 0.60f;              // below this the window is "unsure"

// Optional: send each event to the lab's ThingsBoard on the Raspberry Pi (MQTT, as in Labs 6 and 7).
const bool  USE_THINGSBOARD = false;             // true to send events
const char* WIFI_SSID = "TP-Link_DA7D";          // the lab router
const char* WIFI_PASS = "LAB_WIFI_PASSWORD";     // given in the lab
const char* TB_HOST   = "RASPBERRY_PI_IP";       // given in the lab
const int   TB_PORT   = 1883;
const char* TB_TOKEN  = "YOUR_DEVICE_TOKEN";     // access token of a NEW ThingsBoard device for this ESP32

// ------------------------------- CNN ---------------------------------------
tflite::MicroMutableOpResolver<7> resolver;      // only the operators this CNN uses
tflite::MicroInterpreter* interpreter = nullptr;
TfLiteTensor* input = nullptr;
TfLiteTensor* output = nullptr;
constexpr int kArenaSize = 24 * 1024;
alignas(16) static uint8_t tensorArena[kArenaSize];

// ------------------------------- results -----------------------------------
struct Event {                                   // what travels: a few bytes, not 600 numbers
  uint32_t seq;
  int8_t   label;                                // index into kLabels, or -1 = unsure
  float    conf, peak;
  uint32_t us;
};
QueueHandle_t eventQueue;                        // core 1 -> uploader task on core 0
WebServer server(80);
int      counts[kNumClasses] = {0};
int      unsure = 0;
Event    last = {0, -1, 0, 0, 0};
float    lastProbs[kNumClasses] = {0};
float    lastWin[kWin * kChannels];               // the last classified window, for the plot on the phone
bool     lastIsTest = false;                      // true: it came from send_test_windows.py
char     lastTrue[16] = "";                       // the true label of that test window
uint32_t version = 0;                             // goes up with every new result (the page redraws)
uint32_t testCount = 0;
volatile int  tbStatus = 0;                      // 0 off, 200 connected, -100 no Wi-Fi, else MQTT rc
volatile uint32_t tbSent = 0;

// The classifier keeps every trigger (no labels while driving).
int captureGate(bool trigger, uint32_t) { return trigger ? 0 : -1; }

// Run the CNN on one window (600 numbers). Returns the best class, or -1 if Invoke failed.
int runCnn(const float* v, uint32_t* us) {
  float* in = input->data.f;                     // same order and scaling as in training
  for (int t = 0; t < kWin; t++)
    for (int c = 0; c < kChannels; c++)
      in[t * kChannels + c] = (v[t * kChannels + c] - kMean[c]) / kStd[c];

  uint32_t t0 = micros();
  if (interpreter->Invoke() != kTfLiteOk) { Serial.println("Invoke failed"); return -1; }
  *us = micros() - t0;

  const float* p = output->data.f;
  int best = 0;
  for (int k = 1; k < kNumClasses; k++) if (p[k] > p[best]) best = k;
  for (int k = 0; k < kNumClasses; k++) lastProbs[k] = p[k];
  memcpy(lastWin, v, sizeof(lastWin));
  version++;
  return best;
}

// A real window from the sampler: count it, print it, maybe send it to ThingsBoard.
void classify(const Window& w) {
  uint32_t us;
  int best = runCnn(w.v, &us);
  if (best < 0) return;
  Event e = {w.seq, (int8_t)(lastProbs[best] >= kMinConfidence ? best : -1), lastProbs[best], w.peak, us};
  if (e.label >= 0) counts[e.label]++; else unsure++;
  last = e;
  lastIsTest = false;
  Serial.printf("E,%lu,%s,%.2f,%lu,%.2f\n", (unsigned long)e.seq, e.label >= 0 ? kLabels[e.label] : "unsure",
                e.conf, (unsigned long)e.us, e.peak);
  bool isEvent = e.label >= 0 && strcmp(kLabels[e.label], "normal") != 0;
  if (isEvent && USE_THINGSBOARD) xQueueSend(eventQueue, &e, 0);   // only real events go online
}

// "brake,0.012,-0.031,..." -> optional label + n numbers. False if the text does not fit.
bool parseWindowText(const char* s, float* out, int n, char* label, int labelLen) {
  label[0] = 0;
  const char* p = s;
  while (*p == ' ' || *p == '\r' || *p == '\n') p++;
  if (*p && !(isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.')) {   // a label comes first
    int i = 0;
    while (*p && *p != ',' && i < labelLen - 1) label[i++] = *p++;
    label[i] = 0;
    while (*p && *p != ',') p++;
    if (*p == ',') p++;
  }
  for (int i = 0; i < n; i++) {
    char* end;
    out[i] = strtof(p, &end);
    if (end == p) return false;                  // not a number
    p = end;
    while (*p == ' ') p++;
    if (i < n - 1) {
      if (*p != ',') return false;               // too few numbers
      p++;
    }
  }
  while (*p == ' ' || *p == '\r' || *p == '\n') p++;
  return *p == 0;                                // too many numbers -> false
}

// POST /test from send_test_windows.py: classify a window made on the laptop. Not counted, not uploaded.
void handleTest() {
  static float v[kWin * kChannels];
  char trueLabel[16];
  if (!parseWindowText(server.arg("plain").c_str(), v, kWin * kChannels, trueLabel, sizeof(trueLabel))) {
    server.send(400, "text/plain", "expected: label,600 numbers (ax ay az gx gy gz for 100 samples)");
    return;
  }
  uint32_t us;
  int best = runCnn(v, &us);
  if (best < 0) { server.send(500, "text/plain", "Invoke failed"); return; }
  float peak = 0;
  for (int t = 0; t < kWin; t++) {
    const float* s = &v[t * kChannels];
    float q = sqrtf(s[0] * s[0] + s[1] * s[1] + (s[2] - 1.0f) * (s[2] - 1.0f));
    if (q > peak) peak = q;
  }
  testCount++;
  last = {testCount, (int8_t)(lastProbs[best] >= kMinConfidence ? best : -1), lastProbs[best], peak, us};
  lastIsTest = true;
  strncpy(lastTrue, trueLabel, sizeof(lastTrue) - 1);
  lastTrue[sizeof(lastTrue) - 1] = 0;
  const char* name = last.label >= 0 ? kLabels[last.label] : "unsure";
  Serial.printf("T,%lu,%s,%s,%.2f,%lu\n", (unsigned long)testCount, lastTrue, name, last.conf, (unsigned long)us);
  String j = String("{\"true\":\"") + lastTrue + "\",\"label\":\"" + name + "\",\"conf\":" + String(last.conf, 3) +
             ",\"us\":" + String(us) + ",\"probs\":[";
  for (int k = 0; k < kNumClasses; k++) j += String(k ? "," : "") + String(lastProbs[k], 3);
  j += "]}";
  server.send(200, "application/json", j);
}

// GET /window: the last classified window as 600 numbers, for the plot on the phone.
void handleWindow() {
  static char buf[kWin * kChannels * 11 + 8];   // up to 10 characters + comma each
  int n = 0;
  for (int i = 0; i < kWin * kChannels && n < (int)sizeof(buf) - 1; i++) {
    float v = constrain(lastWin[i], -9999.0f, 9999.0f);          // keeps every number short
    n += snprintf(buf + n, sizeof(buf) - n, i ? ",%.3f" : "%.3f", v);
  }
  server.send(200, "text/plain", buf);
}

// ------------------------------- ThingsBoard (core 0) ----------------------
// The MQTT client lives only in this task, so nothing else touches it.
void uploaderTask(void*) {
  WiFiClient net;
  PubSubClient mqtt(net);
  mqtt.setServer(TB_HOST, TB_PORT);
  mqtt.setKeepAlive(15);
  mqtt.setSocketTimeout(2);
  char clientId[24];
  snprintf(clientId, sizeof(clientId), "car-cnn-%06lx", (unsigned long)(ESP.getEfuseMac() & 0xFFFFFF));
  uint32_t lastTryMs = 0;
  Event e;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      tbStatus = -100;
    } else if (!mqtt.connected() && (lastTryMs == 0 || millis() - lastTryMs > 3000)) {
      lastTryMs = millis();
      if (mqtt.connect(clientId, TB_TOKEN, nullptr)) {      // username = device token, no password
        tbStatus = 200;
        Serial.println("ThingsBoard connected");
      } else {
        tbStatus = mqtt.state();                            // 5 = wrong token, -2 = Pi not reachable
        Serial.printf("ThingsBoard connect failed, rc=%d\n", mqtt.state());
      }
    }
    mqtt.loop();
    if (xQueueReceive(eventQueue, &e, pdMS_TO_TICKS(100)) != pdTRUE) continue;
    if (!mqtt.connected()) continue;                        // offline: this event is not sent
    char body[160];
    snprintf(body, sizeof(body), "{\"event\":\"%s\",\"confidence\":%.2f,\"peak_g\":%.2f,\"%s_count\":%d}",
             kLabels[e.label], e.conf, e.peak, kLabels[e.label], counts[e.label]);
    if (mqtt.publish("v1/devices/me/telemetry", body)) tbSent = tbSent + 1;
  }
}

// ------------------------------- web page ----------------------------------
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Smart car: live events</title>
<style>
body{font-family:system-ui,sans-serif;margin:12px;background:#f4f7fa;color:#1f2a36}
h1{font-size:20px;margin:4px 0 8px}.card{background:#fff;border-radius:12px;padding:12px;margin:10px 0;box-shadow:0 1px 3px #0002}
#ev{font-size:34px;font-weight:700;text-align:center;padding:10px}#det{text-align:center;color:#5b6b7c;font-size:14px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}.c{background:#eaf3f8;border-radius:10px;padding:10px;text-align:center}
.c b{display:block;font-size:30px;color:#122c4d}
#tst{text-align:center;font-size:14px;font-weight:600}.c span{font-size:13px;color:#46556a}
.p{display:grid;grid-template-columns:70px 1fr 44px;gap:6px;align-items:center;font-size:13px;margin:4px 0}
.pb{height:14px;background:#e3e9ef;border-radius:7px;overflow:hidden}.pb i{display:block;height:100%;background:#1487b1}
button{font-size:15px;padding:10px;border:0;border-radius:10px;background:#5b6b7c;color:#fff}.n{font-size:13px;color:#5b6b7c}
</style></head><body>
<h1>Smart car: live events</h1>
<div class="card"><div id="tst"></div><div id="ev">waiting for the first event</div><div id="det"></div></div>
<div class="card"><div class="grid" id="cnt"></div><p class="n" id="ign"></p><button onclick="fetch('/reset').then(upd)">Reset counts</button></div>
<div class="card"><b>CNN output for the last window</b><div id="pr"></div></div>
<div class="card"><b>The last window</b> (1 s)<canvas id="cv" style="width:100%;height:220px"></canvas>
<div class="n">blue x · orange y · green z · red dashes: trigger</div></div>
<div class="card n" id="tb"></div>
<script>
const NAME={brake:'Hard brake',accel:'Hard accel',turn:'Sharp turn',bump:'Bump',normal:'Normal'};
const COL={brake:'#d44024',accel:'#2e9e7f',turn:'#e07b24',bump:'#122c4d',normal:'#5b6b7c'};
let ver=-1;
function plot(v){const c=cv.getContext('2d'),W=cv.width=cv.clientWidth*2,H=cv.height=cv.clientHeight*2,cols=['#1487b1','#e07b24','#2e9e7f'];
 c.clearRect(0,0,W,H);[[0,'acceleration [g]'],[3,'rotation [°/s]']].forEach(([o,t],k)=>{const y0=k*H/2,h=H/2,top=30,mid=y0+top+(h-top)/2;
  let m=0;for(let i=0;i<100;i++)for(let a=0;a<3;a++)m=Math.max(m,Math.abs(v[i*6+o+a]));m=Math.max(m*1.1,o?50:0.5);
  c.fillStyle='#5b6b7c';c.font='22px system-ui';c.fillText(t+'   ±'+(o?m.toFixed(0):m.toFixed(1)),6,y0+24);
  c.strokeStyle='#d3dee7';c.lineWidth=1;c.beginPath();c.moveTo(0,mid);c.lineTo(W,mid);c.stroke();
  c.strokeStyle='#d44024';c.setLineDash([8,8]);c.beginPath();c.moveTo(29/99*W,y0+top);c.lineTo(29/99*W,y0+h-6);c.stroke();c.setLineDash([]);
  for(let a=0;a<3;a++){c.strokeStyle=cols[a];c.lineWidth=3;c.beginPath();
   for(let i=0;i<100;i++){const x=i/99*W,y=mid-v[i*6+o+a]/m*(h-top)/2*0.95;i?c.lineTo(x,y):c.moveTo(x,y);}c.stroke();}});}
function upd(){fetch('/status').then(r=>r.json()).then(s=>{
 if(s.ver!=ver){ver=s.ver;if(s.ver>0)fetch('/window').then(r=>r.text()).then(t=>plot(t.split(',').map(Number)));}
 tst.innerHTML=s.test?('TEST window from the laptop · true label <b>'+s.true+'</b> · '+(s.labels[s.label]==s.true?'<span style="color:#2e9e7f">correct</span>':'<span style="color:#d44024">wrong</span>')):'';
 cnt.innerHTML=s.labels.map((l,i)=>l=='normal'?'':`<div class="c"><b>${s.counts[i]}</b><span>${NAME[l]||l}</span></div>`).join('');
 ign.textContent='not counted: normal '+s.counts[s.labels.indexOf('normal')]+' · unsure '+s.unsure;
 if(s.seq){const l=s.label>=0?s.labels[s.label]:'unsure';ev.textContent=(NAME[l]||l).toUpperCase();ev.style.color=COL[l]||'#5b6b7c';
  det.textContent=(s.test?'test ':'window ')+s.seq+' · confidence '+Math.round(100*s.conf)+' % · peak '+s.peak.toFixed(2)+' g'+(s.us>0?' · CNN '+(s.us/1000).toFixed(1)+' ms on the ESP32':'');}
 pr.innerHTML=s.labels.map((l,i)=>`<div class="p"><span>${l}</span><span class="pb"><i style="width:${100*s.probs[i]}%;background:${COL[l]}"></i></span><span>${Math.round(100*s.probs[i])} %</span></div>`).join('');
 tb.textContent=s.tb==0?'ThingsBoard: off (set USE_THINGSBOARD in the sketch)':
  s.tb==200?'ThingsBoard: connected · events sent '+s.sent:
  s.tb==-100?'ThingsBoard: no Wi-Fi (check WIFI_SSID and WIFI_PASS)':
  'ThingsBoard: not connected, rc='+s.tb+(s.tb==5?' (wrong token)':s.tb==-2?' (Pi not reachable: check TB_HOST)':'');})}
setInterval(upd,500);upd();
</script></body></html>)HTML";

void sendStatus() {
  String j = "{\"labels\":[";
  for (int k = 0; k < kNumClasses; k++) j += String(k ? "," : "") + "\"" + kLabels[k] + "\"";
  j += "],\"counts\":[";
  for (int k = 0; k < kNumClasses; k++) j += String(k ? "," : "") + counts[k];
  j += "],\"probs\":[";
  for (int k = 0; k < kNumClasses; k++) j += String(k ? "," : "") + String(lastProbs[k], 3);
  j += "],\"unsure\":" + String(unsure) + ",\"seq\":" + String(last.seq) + ",\"label\":" + String(last.label) +
       ",\"conf\":" + String(last.conf, 2) + ",\"peak\":" + String(last.peak, 2) + ",\"us\":" + String(last.us) +
       ",\"tb\":" + String(USE_THINGSBOARD ? tbStatus : 0) + ",\"sent\":" + String(tbSent) +
       ",\"ver\":" + String(version) + ",\"test\":" + (lastIsTest ? "true" : "false") +
       ",\"true\":\"" + lastTrue + "\"}";
  server.send(200, "application/json", j);
}

// ------------------------------- setup / loop -------------------------------
void fail(const char* msg) { while (true) { Serial.println(msg); delay(1000); } }

void setup() {
  Serial.begin(115200);
  if (!imuBegin()) fail("MPU-6050 not found: check wiring (SDA 21, SCL 22, 3V3, GND)");

  const tflite::Model* model = tflite::GetModel(g_model);
  if (model->version() != TFLITE_SCHEMA_VERSION) fail("car_model.h: schema version mismatch");
  resolver.AddConv2D();
  resolver.AddMaxPool2D();
  resolver.AddMean();                            // GlobalAveragePooling2D becomes MEAN
  resolver.AddFullyConnected();
  resolver.AddSoftmax();
  resolver.AddQuantize();                        // float input -> int8
  resolver.AddDequantize();                      // int8 output -> float
  static tflite::MicroInterpreter staticInterpreter(model, resolver, tensorArena, kArenaSize);
  interpreter = &staticInterpreter;
  if (interpreter->AllocateTensors() != kTfLiteOk) fail("AllocateTensors failed: enlarge kArenaSize");
  input = interpreter->input(0);
  output = interpreter->output(0);
  if (input->type != kTfLiteFloat32 || input->bytes != sizeof(float) * kWin * kChannels)
    fail("car_model.h: expected a float32 input of 100 x 1 x 6");
  Serial.printf("model %u bytes, arena used %u bytes\n", g_model_len, (unsigned)interpreter->arena_used_bytes());

  if (USE_THINGSBOARD) {                         // phone page AND the lab router for ThingsBoard
    WiFi.mode(WIFI_AP_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  } else {
    WiFi.mode(WIFI_AP);
  }
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("Join Wi-Fi '"); Serial.print(AP_SSID); Serial.print("' and open http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/status", sendStatus);
  server.on("/test", HTTP_POST, handleTest);
  server.on("/window", handleWindow);
  server.on("/reset", []() {
    for (int k = 0; k < kNumClasses; k++) counts[k] = 0;
    unsure = 0;
    sendStatus();
  });
  server.begin();

  eventQueue = xQueueCreate(8, sizeof(Event));
  if (USE_THINGSBOARD) xTaskCreatePinnedToCore(uploaderTask, "thingsboard", 8192, nullptr, 1, nullptr, 0);
  startSampler();
}

void loop() {
  server.handleClient();
  static Window w;
  if (xQueueReceive(winQueue, &w, 0) == pdTRUE) classify(w);   // the sampler keeps running meanwhile
  delay(1);
}
