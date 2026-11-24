// car_logger.ino  ME 222 smart car, stage 1: record labelled training data from your phone.
//
// The sensing ESP32 makes its own Wi-Fi network. A phone opens http://192.168.4.1, picks one of
// the four tasks (hard brake, hard accel, sharp turn, bump) or normal driving, and presses Record.
// You drive the car with its own motor controller as usual; every detected 1 s window is saved
// on this ESP32 with the label you picked. After the session, download data.csv for training.
//
// Board:      ESP32 Dev Module (esp32 by Espressif Systems, Arduino IDE 2.x)
// Libraries:  Adafruit MPU6050 (+ Adafruit Unified Sensor, Adafruit BusIO)
// Files:      car_imu.h (sampling, trigger, window: the same file as in car_classifier/)

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include "car_imu.h"

// ------------------------------- settings ----------------------------------
const char* AP_SSID = "SmartCar-Logger";
const char* AP_PASS = "me222-lab";              // at least 8 characters
const int   kTarget = 25;                       // windows per task per session; recording stops there
const uint32_t kNormalEveryMs = 1500;           // "normal": also save a window every 1.5 s

const char* LABELS[] = {"brake", "accel", "turn", "bump", "normal"};   // same order as train_car_cnn.py
const int   NUM_LABELS = 5;
const int   NORMAL = 4;
const char* DATA_FILE = "/data.csv";

// ------------------------------- state -------------------------------------
WebServer server(80);
volatile int  currentLabel = -1;                // -1 = no task chosen
volatile bool armed = false;                    // true while recording
volatile uint32_t armedAtMs = 0;

char     sessionName[24] = "s1";
uint32_t nextId = 1;
int      counts[NUM_LABELS] = {0};
uint32_t lastId = 0;
int      lastLabel = -1;
float    lastPeak = 0;
bool     storageFull = false;
bool     targetReached = false;                 // tells the page why recording stopped
float    lastWin[kWin * kChannels];             // copy of the last saved window, for the plot on the phone

// Called by the sampler at 100 Hz (core 1): which samples start a window, and with which label.
int captureGate(bool trigger, uint32_t msSinceWindow) {
  int lab = currentLabel;
  if (!armed || lab < 0) return -1;
  uint32_t since = min(msSinceWindow, (uint32_t)(millis() - armedAtMs));
  if (trigger) return lab;
  if (lab == NORMAL && since > kNormalEveryMs) return lab;   // gentle driving rarely triggers
  return -1;
}

// ------------------------------- storage -----------------------------------
void writeHeaderIfNew() {
  if (LittleFS.exists(DATA_FILE)) return;
  File f = LittleFS.open(DATA_FILE, FILE_WRITE);
  f.print("id,session,label");
  const char* ch[] = {"ax", "ay", "az", "gx", "gy", "gz"};
  for (int t = 0; t < kWin; t++)
    for (int c = 0; c < kChannels; c++) f.printf(",%s_%d", ch[c], t);
  f.print("\n");
  f.close();
}

void scanFile() {                                  // rebuild the counts after a reboot
  for (int k = 0; k < NUM_LABELS; k++) counts[k] = 0;
  nextId = 1;
  File f = LittleFS.open(DATA_FILE, FILE_READ);
  if (!f) return;
  while (f.available()) {
    String head = f.readStringUntil(',');
    if (head == "DEL") {                           // DEL,<id>,<label>
      f.readStringUntil(',');
      String lab = f.readStringUntil('\n');
      lab.trim();
      for (int k = 0; k < NUM_LABELS; k++) if (lab == LABELS[k]) counts[k]--;
      continue;
    }
    if (head.length() > 0 && isDigit(head[0])) {
      uint32_t id = head.toInt();
      if (id >= nextId) nextId = id + 1;
      f.readStringUntil(',');                      // session
      String lab = f.readStringUntil(',');
      for (int k = 0; k < NUM_LABELS; k++) if (lab == LABELS[k]) counts[k]++;
    }
    f.readStringUntil('\n');                       // skip the rest of the line
  }
  f.close();
}

void saveWindow(const Window& w) {
  if (LittleFS.usedBytes() + 8192 > LittleFS.totalBytes()) {
    storageFull = true;
    armed = false;
    return;
  }
  File f = LittleFS.open(DATA_FILE, FILE_APPEND);
  if (!f) return;
  f.printf("%lu,%s,%s", (unsigned long)nextId, sessionName, LABELS[w.label]);
  for (int t = 0; t < kWin; t++) {
    const float* s = &w.v[t * kChannels];
    f.printf(",%.3f,%.3f,%.3f,%.1f,%.1f,%.1f", s[0], s[1], s[2], s[3], s[4], s[5]);
  }
  f.print("\n");
  f.close();
  counts[w.label]++;
  lastId = nextId++;
  lastLabel = w.label;
  lastPeak = w.peak;
  memcpy(lastWin, w.v, sizeof(lastWin));
  if (counts[w.label] == kTarget && currentLabel == w.label) {   // task done: stop by itself
    armed = false;
    targetReached = true;
  }
  Serial.printf("saved #%lu %s peak %.2f g\n", (unsigned long)lastId, LABELS[w.label], w.peak);
}

// ------------------------------- web page ----------------------------------
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Smart car logger</title>
<style>
body{font-family:system-ui,sans-serif;margin:12px;background:#f4f7fa;color:#1f2a36}
h1{font-size:20px;margin:4px 0 8px}.card{background:#fff;border-radius:12px;padding:12px;margin:10px 0;box-shadow:0 1px 3px #0002}
button{font-size:16px;padding:12px;border:0;border-radius:10px;background:#1487b1;color:#fff}
button.gray{background:#5b6b7c}button.stop{background:#d44024;width:100%;font-size:18px}
.task{display:grid;grid-template-columns:1fr auto;gap:4px 10px;align-items:center;border:2px solid #d3dee7}
.task.on{border-color:#e07b24;background:#fff6ee}.task.done{border-color:#2e9e7f}
.task b{font-size:17px}.how{grid-column:1/3;font-size:13px;color:#5b6b7c}
.bar{grid-column:1/3;height:8px;background:#e3e9ef;border-radius:4px;overflow:hidden}.bar i{display:block;height:100%;background:#1487b1}
.task.done .bar i{background:#2e9e7f}.n{font-size:14px;color:#46556a}
.meter{display:grid;grid-template-columns:118px 1fr 70px;gap:6px;align-items:center;font-size:13px;margin:4px 0}
.mb{position:relative;height:14px;background:#e3e9ef;border-radius:7px;overflow:hidden}.mb i{display:block;height:100%;background:#1487b1}
.mb i.hot{background:#e07b24}.mb s{position:absolute;top:0;bottom:0;width:2px;background:#d44024}
#st{font-size:15px}.warn{color:#d44024;font-weight:bold}input{font-size:16px;padding:10px;width:55%}a{color:#1487b1}
#flash{position:fixed;inset:0;background:#2e9e7f;opacity:0;pointer-events:none;transition:opacity .4s}
</style></head><body><div id="flash"></div>
<h1>Smart car logger</h1>
<div class="card" id="st">connecting...</div>
<div class="card"><b>1 · Session</b> (one driver, one day)<br><input id="sess" placeholder="s1_name">
<button class="gray" onclick="go('/session?name='+encodeURIComponent(sess.value))">Set</button></div>
<div class="card"><b>2 · Check the sensor</b>: drive, and watch each bar pass its red line
<div id="meters"></div><div class="n" id="raw"></div></div>
<div class="card"><b>3 · Choose a task, press it, then drive it again and again</b><div id="tasks"></div>
<button class="stop" onclick="go('/stop')">STOP recording</button></div>
<div class="card"><b>The last saved window</b> (1 s): does it look like the task?<canvas id="cv" style="width:100%;height:220px"></canvas>
<div class="n">blue x · orange y · green z · red dashes: trigger</div></div>
<div class="card"><b>4 · Fix mistakes and download</b><br>
<button class="gray" onclick="go('/undo')">Undo last window</button>
<button class="gray" onclick="location.href='/data.csv'">Download data.csv</button>
<p><a href="#" onclick="if(confirm('Delete ALL recorded data on the car?'))go('/clear?confirm=yes')">clear all data</a></p></div>
<script>
const T=[['brake','Hard brake','Drive straight at medium speed, then stop as hard as you can.'],
['accel','Hard accel','From standstill, full throttle for about 1 s, then let the car roll.'],
['turn','Sharp turn','Drive, then turn as sharply as you can. Do left and right.'],
['bump','Bump','Drive slowly over the bump strip (a book, a cable cover).'],
['normal','Normal driving','Drive gently: no hard starts, stops or turns. A window every 1.5 s.']];
const M=[['|a_xy| brake/accel',0.2,0.8,'g'],['|w_z| turn',120,400,'°/s'],['|a_z-1| bump',0.5,2,'g']];
tasks.innerHTML=T.map((t,i)=>`<div class="card task" id="t${i}" onclick="go('/set?label=${t[0]}')"><b>${t[1]}</b>`+
 `<span class="n" id="n${i}"></span><span class="how">${t[2]}</span><span class="bar"><i id="p${i}"></i></span></div>`).join('');
meters.innerHTML=M.map((m,i)=>`<div class="meter"><span>${m[0]}</span><span class="mb"><i id="m${i}"></i>`+
 `<s style="left:${100*m[1]/m[2]}%"></s></span><span id="v${i}"></span></div>`).join('');
let lastId=-1;
function plot(v){const c=cv.getContext('2d'),W=cv.width=cv.clientWidth*2,H=cv.height=cv.clientHeight*2,cols=['#1487b1','#e07b24','#2e9e7f'];
 c.clearRect(0,0,W,H);[[0,'acceleration [g]'],[3,'rotation [°/s]']].forEach(([o,t],k)=>{const y0=k*H/2,h=H/2,top=30,mid=y0+top+(h-top)/2;
  let m=0;for(let i=0;i<100;i++)for(let a=0;a<3;a++)m=Math.max(m,Math.abs(v[i*6+o+a]));m=Math.max(m*1.1,o?50:0.5);
  c.fillStyle='#5b6b7c';c.font='22px system-ui';c.fillText(t+'   ±'+(o?m.toFixed(0):m.toFixed(1)),6,y0+24);
  c.strokeStyle='#d3dee7';c.lineWidth=1;c.beginPath();c.moveTo(0,mid);c.lineTo(W,mid);c.stroke();
  c.strokeStyle='#d44024';c.setLineDash([8,8]);c.beginPath();c.moveTo(29/99*W,y0+top);c.lineTo(29/99*W,y0+h-6);c.stroke();c.setLineDash([]);
  for(let a=0;a<3;a++){c.strokeStyle=cols[a];c.lineWidth=3;c.beginPath();
   for(let i=0;i<100;i++){const x=i/99*W,y=mid-v[i*6+o+a]/m*(h-top)/2*0.95;i?c.lineTo(x,y):c.moveTo(x,y);}c.stroke();}});}
function go(u){fetch(u).then(upd)}
function upd(){fetch('/status').then(r=>r.json()).then(s=>{
 T.forEach((t,i)=>{const c=s.counts[i];document.getElementById('n'+i).textContent=c+' / '+s.target;
  document.getElementById('p'+i).style.width=Math.min(100,100*c/s.target)+'%';
  document.getElementById('t'+i).className='card task'+(s.armed&&s.label==i?' on':'')+(c>=s.target?' done':'');});
 [s.p_axy,s.p_wz,s.p_az].forEach((v,i)=>{const e=document.getElementById('m'+i);
  e.style.width=Math.min(100,100*v/M[i][2])+'%';e.className=v>M[i][1]?'hot':'';
  document.getElementById('v'+i).textContent=v.toFixed(i==1?0:2)+' '+M[i][3];});
 raw.textContent='now: ax '+s.ax.toFixed(2)+' g · ay '+s.ay.toFixed(2)+' g · az '+s.az.toFixed(2)+' g · gz '+s.gz.toFixed(0)+' °/s';
 st.innerHTML=(s.armed?'<b style="color:#e07b24">RECORDING: '+T[s.label][1]+'</b>':(s.target_hit?'<b style="color:#2e9e7f">Task done: choose the next one</b>':'stopped'))+
  ' · session <b>'+s.session+'</b><br>'+(s.last_id?('last: #'+s.last_id+' '+T[s.last_label][1]+', peak '+s.last_peak.toFixed(2)+' g'):'no windows yet')+
  '<br>storage '+Math.round(100*s.used/s.total)+' % used'+(s.dropped?' · dropped '+s.dropped:'')+
  (s.full?'<br><span class="warn">Storage full: download, then clear.</span>':'');
 if(lastId>=0&&s.last_id&&s.last_id!=lastId){if(navigator.vibrate)navigator.vibrate(80);
  flash.style.opacity=.35;setTimeout(()=>flash.style.opacity=0,150);}
 if(s.last_id&&s.last_id!=lastId)fetch('/window').then(r=>r.text()).then(t=>plot(t.split(',').map(Number)));
 lastId=s.last_id;if(!sess.value)sess.placeholder=s.session;})}
setInterval(upd,500);upd();
</script></body></html>)HTML";

void sendStatus() {
  float axy, wz, az;
  takePeaks(&axy, &wz, &az);
  char buf[512];
  snprintf(buf, sizeof(buf),
           "{\"armed\":%s,\"label\":%d,\"session\":\"%s\",\"counts\":[%d,%d,%d,%d,%d],\"target\":%d,"
           "\"target_hit\":%s,\"last_id\":%lu,\"last_label\":%d,\"last_peak\":%.3f,\"used\":%u,\"total\":%u,"
           "\"dropped\":%lu,\"full\":%s,\"p_axy\":%.3f,\"p_wz\":%.1f,\"p_az\":%.3f,"
           "\"ax\":%.3f,\"ay\":%.3f,\"az\":%.3f,\"gz\":%.1f}",
           armed ? "true" : "false", currentLabel, sessionName,
           counts[0], counts[1], counts[2], counts[3], counts[4], kTarget,
           targetReached ? "true" : "false",
           (unsigned long)lastId, lastLabel < 0 ? 0 : lastLabel, lastPeak,
           (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes(),
           (unsigned long)dropped, storageFull ? "true" : "false",
           axy, wz, az, (float)liveAx, (float)liveAy, (float)liveAz, (float)liveGz);
  server.send(200, "application/json", buf);
}

// GET /window: the last saved window as 600 numbers (ax ay az gx gy gz per sample), for the plot.
void handleWindow() {
  static char buf[kWin * kChannels * 11 + 8];   // up to 10 characters + comma each
  int n = 0;
  for (int i = 0; i < kWin * kChannels && n < (int)sizeof(buf) - 1; i++) {
    float v = constrain(lastWin[i], -9999.0f, 9999.0f);          // keeps every number short
    n += snprintf(buf + n, sizeof(buf) - n, i ? ",%.3f" : "%.3f", v);
  }
  server.send(200, "text/plain", buf);
}

void setupWeb() {
  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/status", sendStatus);
  server.on("/window", handleWindow);
  server.on("/set", []() {                         // choose a task and start recording it
    String l = server.arg("label");
    for (int k = 0; k < NUM_LABELS; k++)
      if (l == LABELS[k]) {
        currentLabel = k;
        armedAtMs = millis();
        armed = !storageFull;
        targetReached = false;
      }
    sendStatus();
  });
  server.on("/stop", []() { armed = false; sendStatus(); });
  server.on("/session", []() {
    String n = server.arg("name");
    int j = 0;
    for (unsigned i = 0; i < n.length() && j < (int)sizeof(sessionName) - 1; i++) {
      char c = n[i];
      if (isAlphaNumeric(c) || c == '_' || c == '-') sessionName[j++] = c;   // keep the CSV clean
    }
    if (j > 0) sessionName[j] = 0;
    sendStatus();
  });
  server.on("/undo", []() {
    if (lastId > 0 && lastLabel >= 0) {
      File f = LittleFS.open(DATA_FILE, FILE_APPEND);
      f.printf("DEL,%lu,%s\n", (unsigned long)lastId, LABELS[lastLabel]);
      f.close();
      counts[lastLabel]--;
      lastId = 0;                                  // only the most recent window can be undone
    }
    sendStatus();
  });
  server.on("/data.csv", []() {
    File f = LittleFS.open(DATA_FILE, FILE_READ);
    if (!f) { server.send(404, "text/plain", "no data yet"); return; }
    server.sendHeader("Content-Disposition", String("attachment; filename=car_") + sessionName + ".csv");
    server.streamFile(f, "text/csv");
    f.close();
  });
  server.on("/clear", []() {
    if (server.arg("confirm") == "yes") {
      armed = false;
      LittleFS.remove(DATA_FILE);
      writeHeaderIfNew();
      scanFile();
      lastId = 0; lastLabel = -1; storageFull = false; targetReached = false;
    }
    sendStatus();
  });
  server.begin();
}

// ------------------------------- setup / loop -------------------------------
void setup() {
  Serial.begin(115200);
  if (!imuBegin()) {
    Serial.println("MPU-6050 not found: check wiring (SDA 21, SCL 22, 3V3, GND)");
    while (true) delay(1000);
  }
  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");
  writeHeaderIfNew();
  scanFile();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("Join Wi-Fi '"); Serial.print(AP_SSID); Serial.print("' and open http://");
  Serial.println(WiFi.softAPIP());

  setupWeb();
  startSampler();
}

void loop() {
  server.handleClient();                           // web page (runs between samples)
  static Window w;
  if (xQueueReceive(winQueue, &w, 0) == pdTRUE) saveWindow(w);   // flash writes stay out of the sampler
  delay(1);
}
