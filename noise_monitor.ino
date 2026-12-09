#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

constexpr int MIC_PIN = 34;
constexpr int LED_GREEN = 25;
constexpr int LED_YELLOW = 26;
constexpr int LED_RED = 27;

int moderateThreshold = 45;
int noisyThreshold = 65;

LiquidCrystal_I2C lcd(0x27, 16, 2);
WebServer server(80);

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Noise Monitor</title><style>
*{box-sizing:border-box}body{margin:0;background:#eef2f7;font:15px Arial;color:#172033}.app{display:grid;grid-template-columns:220px 1fr;min-height:100vh}aside{background:#172b4d;color:white;padding:24px 16px}aside h2{font-size:18px;margin:0 8px 24px}nav button{display:block;width:100%;border:0;border-radius:8px;padding:12px;text-align:left;margin:4px 0;background:transparent;color:#cbd5e1;font:inherit;cursor:pointer}nav button.active{background:#3976e8;color:white}main{padding:24px}.top{display:flex;justify-content:space-between;align-items:center;gap:12px}.cards{display:grid;grid-template-columns:repeat(3,1fr);gap:16px;margin:20px 0}.card{background:white;border-radius:12px;padding:18px;box-shadow:0 3px 12px #172b4d12}.label{color:#69758a;font-size:13px}.value{font-size:30px;font-weight:bold;margin-top:8px}.grid{display:grid;grid-template-columns:1.7fr 1fr;gap:16px}.QUIET{color:#22a06b}.MODERATE{color:#e4a11b}.NOISY{color:#df4b4b}canvas{width:100%;height:220px}table{width:100%;border-collapse:collapse;font-size:13px}th,td{padding:9px 6px;border-bottom:1px solid #edf1f6;text-align:left}.section{display:none}.section.active{display:block}.settings input,.report-form input,.report-form select,.login-card input{width:100%;padding:10px;margin:8px 0;border:1px solid #ccd5e1;border-radius:7px;font:inherit}.settings button,.primary{border:0;padding:10px 14px;border-radius:7px;background:#3976e8;color:white;cursor:pointer;font:inherit}.login-screen{min-height:100vh;display:grid;place-items:center;padding:20px}.login-card{width:min(100%,420px);background:white;border-radius:12px;padding:24px;box-shadow:0 3px 12px #172b4d12}.login-card label,.report-form label{display:block;color:#69758a;font-size:13px}.login-card button{width:100%}.demo{color:#69758a;font-size:13px;line-height:1.6}.report-form{display:grid;grid-template-columns:repeat(4,1fr) auto;gap:12px;align-items:end}.notice{color:#69758a}.signout{background:transparent;color:#172033;border:1px solid #ccd5e1;border-radius:7px;padding:8px 10px;cursor:pointer}@media(max-width:800px){.app{grid-template-columns:1fr}.cards,.grid,.report-form{grid-template-columns:1fr}aside{min-height:auto}}
 </style></head><body>
<section class="login-screen" id="login"><form class="login-card" onsubmit="signIn(event)"><h2>Noise Monitor sign in</h2><p class="notice">Access the faculty dashboard or submit a class noise report.</p><label>Username<input id="username" required autocomplete="username"></label><label>Password<input id="password" type="password" required autocomplete="current-password"></label><button class="primary" type="submit">Sign in</button><p class="demo">Demo: faculty1 (Mathematics), faculty2 (Science), or president. Password: noise123.</p><p class="demo">Browser-only demo credentials are not secure authentication.</p><p id="loginError" class="NOISY"></p></form></section>
<div class="app" id="app" style="display:none"><aside><h2>Noise Monitor</h2><p id="account" class="demo"></p><button class="signout" onclick="signOut()">Sign out</button><nav><button class="active" onclick="tab('dashboard',this)">Dashboard</button><button onclick="tab('reports',this)">Class Reports</button><button onclick="tab('history',this)">History</button><button id="settingsTab" onclick="tab('settings',this)">Settings</button></nav></aside><main><div class="top"><h2>Classroom Noise Monitor</h2><span id="clock"></span></div>
<section id="dashboard" class="section active"><div id="facultyInfo" class="card notice" style="display:none"></div><div id="presidentReport" class="card" style="display:none"><h3>Record classroom noise</h3><p class="notice">Choose your section and the teacher who should receive the report.</p><form class="report-form" onsubmit="submitReport(event)"><label>Section<select id="reportSection"><option>1A</option><option>1B</option><option>2A</option><option>2B</option><option>3A</option><option>3B</option><option>4A</option><option>4B</option></select></label><label>Send report to<select id="reportTeacher" required><option value="">Select a teacher</option><option value="faculty1">faculty1 · Mathematics</option><option value="faculty2">faculty2 · Science</option></select></label><label>Noise level (0-100)<input id="reportLevel" type="number" min="0" max="100" required></label><label>Note (optional)<input id="reportNote" maxlength="120"></label><button class="primary" type="submit">Submit report</button></form><p id="reportMsg" class="notice"></p></div><div class="cards"><div class="card"><div class="label">Current Noise Level</div><div class="value" id="level">--</div></div><div class="card"><div class="label">Status</div><div class="value" id="status">--</div></div><div class="card"><div class="label">Last Updated</div><div class="value" style="font-size:20px">Just now</div></div></div><div class="grid"><div class="card"><h3>Noise Level History</h3><canvas id="chart" width="600" height="220"></canvas></div><div class="card"><h3>Recent Records</h3><table><thead><tr><th>Elapsed</th><th>Level</th><th>Status</th></tr></thead><tbody id="recent"></tbody></table></div></div></section>
<section id="reports" class="section"><div class="card"><h3>Class-president reports</h3><table><thead><tr><th>Time</th><th>Section</th><th>Teacher</th><th>Level</th><th>Status</th><th>Note</th></tr></thead><tbody id="reportRows"></tbody></table></div></section>
<section id="history" class="section"><div class="card"><h3>Logged Readings</h3><table><thead><tr><th>Elapsed (s)</th><th>Noise Level</th><th>Status</th></tr></thead><tbody id="all"></tbody></table></div></section>
<section id="settings" class="section"><div class="card settings"><h3>Threshold Settings</h3><label>Moderate Threshold<br><input id="mod" type="number" min="1" max="99"></label><br><label>Noisy Threshold<br><input id="noisy" type="number" min="2" max="100"></label><br><button onclick="saveSettings()">Save Thresholds</button><p id="msg"></p></div></section></main></div>
<script>
const demoAccounts={faculty1:{password:'noise123',role:'faculty',subject:'Mathematics'},faculty2:{password:'noise123',role:'faculty',subject:'Science'},president:{password:'noise123',role:'president'}};
let activeRole='',activeUser='',reportTimer=0;
function signIn(e){e.preventDefault();const u=document.getElementById('username').value.trim().toLowerCase(),a=demoAccounts[u];if(!a||a.password!==document.getElementById('password').value){document.getElementById('loginError').textContent='Username or password is incorrect.';return}sessionStorage.setItem('noiseMonitorUser',u);startSession(u)}
function startSession(u){const a=demoAccounts[u];if(!a)return;activeUser=u;activeRole=a.role;document.getElementById('login').style.display='none';document.getElementById('app').style.display='grid';document.getElementById('account').textContent=a.role==='faculty'?u+' · '+a.subject:u+' · Class president';document.getElementById('facultyInfo').style.display=a.role==='faculty'?'block':'none';document.getElementById('facultyInfo').textContent=a.role==='faculty'?'Faculty dashboard · Assigned subject: '+a.subject+'. Review reports sent to you below.':'';document.getElementById('presidentReport').style.display=a.role==='president'?'block':'none';document.getElementById('settingsTab').style.display=a.role==='faculty'?'block':'none';poll();loadReports()}
function signOut(){sessionStorage.removeItem('noiseMonitorUser');activeRole='';activeUser='';document.getElementById('app').style.display='none';document.getElementById('login').style.display='grid';document.getElementById('password').value=''}
function tab(id,b){if(id==='settings'&&activeRole!=='faculty')return;document.querySelectorAll('.section').forEach(s=>s.classList.remove('active'));document.querySelectorAll('nav button').forEach(n=>n.classList.remove('active'));document.getElementById(id).classList.add('active');b.classList.add('active')}
async function loadReports(){try{const r=await fetch('/api/reports');if(!r.ok)throw Error('Could not load reports');const data=await r.json(),visible=activeRole==='faculty'?data.filter(v=>v.teacher===activeUser):data,body=document.getElementById('reportRows');body.replaceChildren();if(!visible.length){const row=body.insertRow(),cell=row.insertCell();cell.colSpan=6;cell.textContent=activeRole==='faculty'?'No class reports have been sent to you yet.':'No class reports yet.';return}visible.slice().reverse().forEach(v=>{const row=body.insertRow(),teacher=demoAccounts[v.teacher];[new Date(v.time).toLocaleString(),v.section,teacher?v.teacher+' · '+teacher.subject:'Unknown teacher',String(v.level),v.status,v.note||'—'].forEach((value,i)=>{const cell=row.insertCell();cell.textContent=value;if(i===4)cell.className=v.status})})}catch(e){console.log(e)}}
async function submitReport(e){e.preventDefault();const section=document.getElementById('reportSection').value,teacher=document.getElementById('reportTeacher').value,level=Number(document.getElementById('reportLevel').value),note=document.getElementById('reportNote').value.trim(),time=new Date().toISOString();if(activeRole!=='president'||!['faculty1','faculty2'].includes(teacher)||!Number.isInteger(level)||level<0||level>100){document.getElementById('reportMsg').textContent='Choose a teacher and enter a valid noise level from 0 to 100.';return}try{const q=new URLSearchParams({section,teacher,level:String(level),note,time}),r=await fetch('/api/reports?'+q,{method:'POST'});if(!r.ok)throw Error('Report was rejected');document.getElementById('reportMsg').textContent='Report sent to '+teacher+' ('+demoAccounts[teacher].subject+').';document.getElementById('reportLevel').value='';document.getElementById('reportNote').value='';document.getElementById('reportTeacher').value='';loadReports()}catch(e){document.getElementById('reportMsg').textContent='Could not submit report to the classroom monitor.';console.error(e)}}
function draw(items){const c=document.getElementById('chart'),x=c.getContext('2d');x.clearRect(0,0,c.width,c.height);const p=28,w=c.width-p*2,h=c.height-p*2;if(items.length<2)return;x.strokeStyle='#3976e8';x.lineWidth=2.5;x.beginPath();items.forEach((r,i)=>{const px=p+i/(items.length-1)*w,py=p+h-r.level/100*h;i?x.lineTo(px,py):x.moveTo(px,py)});x.stroke()}
async function poll(){if(!activeRole)return;try{const d=await(await fetch('/api/data')).json();document.getElementById('clock').textContent=new Date().toLocaleTimeString();document.getElementById('level').textContent=d.level;if(activeRole==='president'&&document.activeElement.id!=='reportLevel')document.getElementById('reportLevel').value=d.level;const s=document.getElementById('status');s.textContent=d.status;s.className='value '+d.status;if(document.activeElement.id!='mod')document.getElementById('mod').value=d.moderateThreshold;if(document.activeElement.id!='noisy')document.getElementById('noisy').value=d.noisyThreshold;draw(d.history);const r=[...d.history].reverse(),row=v=>'<tr><td>'+v.t+'s</td><td>'+v.level+'</td><td class="'+v.status+'"><b>'+v.status+'</b></td></tr>';document.getElementById('recent').innerHTML=r.slice(0,6).map(row).join('');document.getElementById('all').innerHTML=r.map(row).join('');if(Date.now()-reportTimer>5000){reportTimer=Date.now();loadReports()}}catch(e){console.log(e)}}async function saveSettings(){const m=+document.getElementById('mod').value,n=+document.getElementById('noisy').value,r=await fetch('/api/settings?mod='+m+'&noisy='+n,{method:'POST'});document.getElementById('msg').textContent=r.ok?'Saved successfully.':'Invalid thresholds.'}setInterval(poll,1500);const savedUser=sessionStorage.getItem('noiseMonitorUser');if(savedUser)startSession(savedUser);
</script></body></html>
)rawliteral";

struct Reading {
  unsigned long timestampSec;
  int level;
  String status;
};

struct ClassReport {
  String time;
  String section;
  String teacher;
  int level;
  String status;
  String note;
};

constexpr int MAX_HISTORY = 30;
Reading historyBuf[MAX_HISTORY];
int historyCount = 0;
int historyIndex = 0;
constexpr int MAX_REPORTS = 30;
ClassReport reportsBuf[MAX_REPORTS];
int reportCount = 0;
int reportIndex = 0;
int currentLevel = 0;
String currentStatus = "QUIET";
unsigned long lastSampleMs = 0;
unsigned long lastLogMs = 0;

String classifyNoise(int level) {
  if (level >= noisyThreshold) return "NOISY";
  if (level >= moderateThreshold) return "MODERATE";
  return "QUIET";
}

void updateLEDs(const String& status) {
  digitalWrite(LED_GREEN, status == "QUIET" ? HIGH : LOW);
  digitalWrite(LED_YELLOW, status == "MODERATE" ? HIGH : LOW);
  digitalWrite(LED_RED, status == "NOISY" ? HIGH : LOW);
}

void updateLCD(int level, const String& status) {
  lcd.setCursor(0, 0);
  lcd.printf("Noise: %3d/100  ", level);
  lcd.setCursor(0, 1);
  lcd.printf("Status: %-9s", status.c_str());
}

int readSoundLevel() {
  constexpr unsigned long windowMs = 50;
  constexpr int calibratedPeakToPeak = 1800;
  unsigned long startMs = millis();
  int signalMax = 0;
  int signalMin = 4095;

  while (millis() - startMs < windowMs) {
    int sample = analogRead(MIC_PIN);
    if (sample > signalMax) signalMax = sample;
    if (sample < signalMin) signalMin = sample;
  }

  int peakToPeak = signalMax - signalMin;
  return constrain(map(peakToPeak, 0, calibratedPeakToPeak, 0, 100), 0, 100);
}

void recordHistory(int level, const String& status) {
  historyBuf[historyIndex] = { millis() / 1000UL, level, status };
  historyIndex = (historyIndex + 1) % MAX_HISTORY;
  if (historyCount < MAX_HISTORY) historyCount++;
}

void handleApiData() {
  JsonDocument doc;
  doc["level"] = currentLevel;
  doc["status"] = currentStatus;
  doc["moderateThreshold"] = moderateThreshold;
  doc["noisyThreshold"] = noisyThreshold;
  JsonArray arr = doc["history"].to<JsonArray>();

  for (int i = 0; i < historyCount; i++) {
    int idx = (historyCount < MAX_HISTORY) ? i : (historyIndex + i) % MAX_HISTORY;
    JsonObject item = arr.add<JsonObject>();
    item["t"] = historyBuf[idx].timestampSec;
    item["level"] = historyBuf[idx].level;
    item["status"] = historyBuf[idx].status;
  }

  String output;
  serializeJson(doc, output);
  server.send(200, "application/json", output);
}

void handleApiSettings() {
  if (server.hasArg("mod") && server.hasArg("noisy")) {
    int moderate = server.arg("mod").toInt();
    int noisy = server.arg("noisy").toInt();
    if (moderate > 0 && noisy > moderate && noisy <= 100) {
      moderateThreshold = moderate;
      noisyThreshold = noisy;
      currentStatus = classifyNoise(currentLevel);
      updateLEDs(currentStatus);
      updateLCD(currentLevel, currentStatus);
      server.send(200, "text/plain", "OK");
      return;
    }
  }
  server.send(400, "text/plain", "Bad Request");
}

bool validSection(const String& section) {
  return section == "1A" || section == "1B" || section == "2A" || section == "2B" ||
         section == "3A" || section == "3B" || section == "4A" || section == "4B";
}

void handleApiReports() {
  if (server.method() == HTTP_GET) {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (int i = 0; i < reportCount; i++) {
      int idx = (reportCount < MAX_REPORTS) ? i : (reportIndex + i) % MAX_REPORTS;
      JsonObject item = arr.add<JsonObject>();
      item["time"] = reportsBuf[idx].time;
      item["section"] = reportsBuf[idx].section;
      item["teacher"] = reportsBuf[idx].teacher;
      item["level"] = reportsBuf[idx].level;
      item["status"] = reportsBuf[idx].status;
      item["note"] = reportsBuf[idx].note;
    }
    String output;
    serializeJson(doc, output);
    server.send(200, "application/json", output);
    return;
  }

  String section = server.arg("section");
  String teacher = server.arg("teacher");
  String rawLevel = server.arg("level");
  String note = server.arg("note");
  String time = server.arg("time");
  bool numericLevel = rawLevel.length() > 0;
  for (unsigned int i = 0; i < rawLevel.length(); i++) {
    if (!isDigit(rawLevel[i])) numericLevel = false;
  }
  int level = numericLevel ? rawLevel.toInt() : -1;
  if (!validSection(section) || (teacher != "faculty1" && teacher != "faculty2") ||
      level < 0 || level > 100 || note.length() > 120 ||
      time.length() == 0 || time.length() > 32) {
    server.send(400, "text/plain", "Invalid class report");
    return;
  }

  String status = classifyNoise(level);
  reportsBuf[reportIndex] = { time, section, teacher, level, status, note };
  reportIndex = (reportIndex + 1) % MAX_REPORTS;
  if (reportCount < MAX_REPORTS) reportCount++;
  server.send(201, "text/plain", "Report saved");
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  analogReadResolution(12);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Noise Monitor");
  lcd.setCursor(0, 1);
  lcd.print("Connecting...");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 20000) {
    delay(400);
    lcd.setCursor(11, 1);
    lcd.print(millis() / 400 % 2 ? "." : " ");
  }

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("Dashboard: http://%s/\n", WiFi.localIP().toString().c().str());
    lcd.print("WiFi Connected");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP());
  } else {
    lcd.print("WiFi unavailable");
  }
  delay(1200);

  server.on("/", []() {
    server.send(200, "text/html", DASHBOARD_HTML);
  });
  server.on("/api/data", handleApiData);
  server.on("/api/settings", HTTP_POST, handleApiSettings);
  server.on("/api/reports", HTTP_GET, handleApiReports);
  server.on("/api/reports", HTTP_POST, handleApiReports);
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  if (now - lastSampleMs >= 250) {
    lastSampleMs = now;
    currentLevel = readSoundLevel();
    currentStatus = classifyNoise(currentLevel);
    updateLEDs(currentStatus);
    updateLCD(currentLevel, currentStatus);
  }
  if (now - lastLogMs >= 2000) {
    lastLogMs = now;
    recordHistory(currentLevel, currentStatus);
  }
}
