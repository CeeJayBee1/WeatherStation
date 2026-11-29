//Pressure library and other thing
#include <AHT20.h>
#include <Adafruit_BMP280.h>
//RESTful API library setup
#include <ArduinoJson.h>
#include <ArduinoJson.hpp>
#include <HTTPClient.h>
#include <HTTP_Method.h>
#include <Middlewares.h>
#include <Uri.h>
#include <WebServer.h>
//WIFI Libraries
#include <WiFi.h>
#include <WiFiAP.h>
#include <WiFiClient.h>
#include <WiFiGeneric.h>
#include <WiFiMulti.h>
#include <WiFiSTA.h>
#include <WiFiScan.h>
#include <WiFiServer.h>
#include <WiFiType.h>
#include <WiFiUdp.h>
#include <Keys.h>
//Temperature Sensor stuff
#include <OneWire.h>
#include <DallasTemperature.h>
//I2C Library
#include <Wire.h>
//SHTsomething Libnary
#include <Adafruit_BusIO_Register.h>
#include <Adafruit_I2CDevice.h>
#include <Adafruit_SHT4x.h>
#include <Adafruit_Sensor.h>
//As5600 library
#include <AS5600.h>

//Latest readings (NAN means "no sensor / no valid reading")
double TrueTemp = NAN;
double humid = NAN;
double bmppressure = NAN;
double rpm = NAN;
double winddir = NAN;
// Temperature Sensor Defining
#define onewirebus 23
OneWire oneWire(onewirebus);
DallasTemperature sensors(&oneWire);
WebServer server(80);
//Counting
unsigned long prevmillis = 0;
const long interval = 5000;
//Humidity Sensor Define
Adafruit_SHT4x sht4 = Adafruit_SHT4x();
//as5600 sdefine
AS5600 as5601;
AS5600 as5602(&Wire1);
//Bmp280
Adafruit_BMP280 bmp;
//Which sensors were found at startup
bool shtOk = false;
bool bmpOk = false;
bool windSpeedOk = false;
bool windDirOk = false;

//Turns NaN/inf into JSON null so the dashboard never breaks
String num(double v) {
  return (isnan(v) || isinf(v)) ? String("null") : String(v);
}

//website
const char dashboardHTML[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Live Sensor Dashboard</title>
<style>
  :root {
    --bg: #0f1c24;
    --surface: #172933;
    --line: #2a4350;
    --text: #e8f1f2;
    --muted: #8fa8b0;
    --needle: #f2b84b;
    --ok: #7fd1b9;
    --bad: #ef7b72;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0;
    min-height: 100vh;
    background: var(--bg);
    color: var(--text);
    font-family: "Trebuchet MS", "Segoe UI", system-ui, sans-serif;
    display: flex;
    justify-content: center;
    padding: 32px 16px;
  }
  main { width: 100%; max-width: 860px; }
  header {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    flex-wrap: wrap;
    gap: 8px;
    margin-bottom: 24px;
  }
  h1 { margin: 0; font-size: 24px; font-weight: 600; letter-spacing: 0.2px; }
  #status { font-size: 14px; color: var(--muted); display: flex; align-items: center; gap: 8px; }
  #status::before {
    content: "";
    width: 9px; height: 9px; border-radius: 50%;
    background: var(--dot, var(--muted));
  }
  #status.live { --dot: var(--ok); color: var(--ok); }
  #status.down { --dot: var(--bad); color: var(--bad); }

  .layout { display: grid; grid-template-columns: 340px 1fr; gap: 20px; }
  @media (max-width: 720px) { .layout { grid-template-columns: 1fr; } }

  .compass {
    background: var(--surface);
    border: 1px solid var(--line);
    border-radius: 20px;
    padding: 20px 20px 24px;
    text-align: center;
  }
  .compass h3, .tile h3 { margin: 0; font-size: 15px; font-weight: 500; color: var(--muted); }
  .compass svg { width: 100%; max-width: 280px; display: block; margin: 10px auto 4px; }
  .ring { fill: none; stroke: var(--line); stroke-width: 2; }
  .tick { stroke: var(--line); stroke-width: 1.5; }
  .tick.major { stroke: var(--muted); stroke-width: 2; }
  .cardinal { fill: var(--muted); font-size: 15px; font-weight: 600; text-anchor: middle; dominant-baseline: central; }
  .cardinal.n { fill: var(--needle); }
  #needle { transform-origin: 100px 100px; transition: transform 0.8s cubic-bezier(.3,1.3,.5,1); }
  .hub { fill: var(--bg); stroke: var(--needle); stroke-width: 2; }
  #winddir-val { font-size: 34px; font-weight: 700; margin-top: 2px; }
  #winddir-deg { font-size: 15px; color: var(--muted); margin-left: 8px; font-weight: 400; }

  .tiles { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; align-content: start; }
  @media (max-width: 420px) { .tiles { grid-template-columns: 1fr; } }
  .tile {
    background: var(--surface);
    border: 1px solid var(--line);
    border-radius: 14px;
    padding: 20px;
  }
  .tile.wide { grid-column: 1 / -1; }
  .value { margin-top: 10px; font-size: 38px; font-weight: 700; line-height: 1.1; }
  .unit { font-size: 16px; font-weight: 400; color: var(--muted); margin-left: 4px; }
</style>
</head>
<body>
<main>
  <header>
    <h1>Live Data Dashboard</h1>
    <div id="status">Connecting…</div>
  </header>

  <div class="layout">
    <section class="compass">
      <h3>Wind direction</h3>
      <svg viewBox="0 0 200 200" role="img" aria-label="Wind direction compass">
        <circle class="ring" cx="100" cy="100" r="92"/>
        <g id="ticks"></g>
        <text class="cardinal n" x="100" y="32">N</text>
        <text class="cardinal" x="168" y="100">E</text>
        <text class="cardinal" x="100" y="168">S</text>
        <text class="cardinal" x="32" y="100">W</text>
        <g id="needle">
          <polygon points="100,44 108,100 92,100" fill="#f2b84b"/>
          <polygon points="100,156 108,100 92,100" fill="#2a4350"/>
        </g>
        <circle class="hub" cx="100" cy="100" r="7"/>
      </svg>
      <div><span id="winddir-val">--</span><span id="winddir-deg"></span></div>
    </section>

    <section class="tiles">
      <div class="tile wide">
        <h3>Temperature</h3>
        <div class="value"><span id="temp-val">--</span><span class="unit">°C</span></div>
      </div>
      <div class="tile">
        <h3>Humidity</h3>
        <div class="value"><span id="humidity-val">--</span><span class="unit">%</span></div>
      </div>
      <div class="tile">
        <h3>Barometric pressure</h3>
        <div class="value"><span id="pressure-val">--</span><span class="unit">kPa</span></div>
      </div>
      <div class="tile wide">
        <h3>Wind speed</h3>
        <div class="value"><span id="rpm-val">--</span><span class="unit">RPM</span></div>
      </div>
    </section>
  </div>
</main>

<script>
  // Relative path: reads directly from the ESP32 serving this page
  const apiUrl = '/data';

  // Build the compass tick marks
  (function drawTicks() {
    const g = document.getElementById('ticks');
    let html = '';
    for (let a = 0; a < 360; a += 10) {
      const major = a % 90 === 0;
      const len = major ? 0 : (a % 30 === 0 ? 8 : 5);
      if (major) continue;
      const rad = a * Math.PI / 180;
      const r1 = 92, r2 = 92 - len;
      const x1 = 100 + r1 * Math.sin(rad), y1 = 100 - r1 * Math.cos(rad);
      const x2 = 100 + r2 * Math.sin(rad), y2 = 100 - r2 * Math.cos(rad);
      html += '<line class="tick' + (a % 30 === 0 ? ' major' : '') + '" x1="' + x1.toFixed(1) +
              '" y1="' + y1.toFixed(1) + '" x2="' + x2.toFixed(1) + '" y2="' + y2.toFixed(1) + '"/>';
    }
    g.innerHTML = html;
  })();

  function toCompass(deg) {
    const pts = ['N','NNE','NE','ENE','E','ESE','SE','SSE','S','SSW','SW','WSW','W','WNW','NW','NNW'];
    return pts[Math.round(deg / 22.5) % 16];
  }

  function setValue(id, v, digits) {
    const n = Number(v);
    document.getElementById(id).textContent = isFinite(n) && v !== null && v !== undefined ? n.toFixed(digits) : '--';
  }

  let needleAngle = 0;
  function setDirection(dir) {
    const label = document.getElementById('winddir-val');
    const degEl = document.getElementById('winddir-deg');
    if (typeof dir === 'number' && isFinite(dir)) {
      // Take the shortest path so the needle never spins the long way round
      const target = ((dir % 360) + 360) % 360;
      let diff = target - (needleAngle % 360);
      if (diff > 180) diff -= 360;
      if (diff < -180) diff += 360;
      needleAngle += diff;
      document.getElementById('needle').style.transform = 'rotate(' + needleAngle + 'deg)';
      label.textContent = toCompass(target);
      degEl.textContent = Math.round(target) + '°';
    } else if (typeof dir === 'string') {
      label.textContent = dir;
      degEl.textContent = '';
    } else {
      label.textContent = '--';
      degEl.textContent = '';
    }
  }

  async function updateDashboard() {
    const status = document.getElementById('status');
    try {
      const response = await fetch(apiUrl);
      if (!response.ok) throw new Error('Network response failed');
      const data = await response.json();

      setValue('temp-val', data.temperature, 2);
      setValue('humidity-val', data.humidity, 2);
      setValue('pressure-val', data.pressure, 2);
      setValue('rpm-val', data.rpm, 2);
      setDirection(data.wind_dir);

      status.textContent = 'Live, updated ' + new Date().toLocaleTimeString();
      status.className = 'live';
    } catch (error) {
      console.error('Fetch error:', error);
      status.textContent = 'Disconnected, waiting for device…';
      status.className = 'down';
    }
  }
  updateDashboard();
  setInterval(updateDashboard, 2000);
</script>
</body>
</html>
)=====";
// Wind speed RPM tracking
float previousAngle = 0;
float totalDegrees = 0;

unsigned long lastAngleRead = 0;
unsigned long rpmStartTime = 0;

const unsigned long angleReadInterval = 50;  // Read every 50ms
const unsigned long rpmInterval = 5000;      // Calculate every 5 seconds

void setup() {
  Serial.begin(9600);
  //Temperature Sensor Initialise
  sensors.begin();
  //I2C Initialise
  Wire.begin(21, 22);
  Wire1.begin(4, 16);
  Wire.setClock(400000);
  Wire1.setClock(400000);
  //Humidity Initialise
  shtOk = sht4.begin(&Wire);
  //bmp
  bmpOk = bmp.begin();
  //as5600
  as5601.begin();
  as5602.begin();
  windSpeedOk = as5601.isConnected();
  windDirOk = as5602.isConnected();

  Serial.println();
  Serial.print("SHT4x: ");
  Serial.println(shtOk ? "found" : "NOT found");
  Serial.print("BMP280: ");
  Serial.println(bmpOk ? "found" : "NOT found");
  Serial.print("AS5600 #1 (speed): ");
  Serial.println(windSpeedOk ? "found" : "NOT found");
  Serial.print("AS5600 #2 (direction): ");
  Serial.println(windDirOk ? "found" : "NOT found");

  //WIFI Connection
  WiFi.mode(WIFI_STA);
  WiFi.begin(SSIDS, PASSWORDS);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
  }
  Serial.println("\nConnected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  //Server setup
  server.on("/", []() {
    server.send(200, "text/html", dashboardHTML);
  });
  server.on("/data", []() {
    String jsonResponse = "{\"temperature\":" + num(TrueTemp) + ",\"humidity\":" + num(humid) + ",\"pressure\":" + num(bmppressure) + ",\"rpm\":" + num(rpm) + ",\"wind_dir\":" + num(winddir) + "}";
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "application/json", jsonResponse);
  });
  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();

  // Read angle every 50ms
  if (now - lastAngleRead >= angleReadInterval) {
    lastAngleRead = now;

    float currentAngle = as5601.readAngle() * 360.0 / 4096.0;

    if (rpmStartTime == 0) {
      previousAngle = currentAngle;
      rpmStartTime = now;
    } else {
      float delta = currentAngle - previousAngle;

      // Correct angle rollover
      if (delta > 180.0) delta -= 360.0;
      if (delta < -180.0) delta += 360.0;

      totalDegrees += fabs(delta);
      previousAngle = currentAngle;
    }
  }

  // Calculate RPM every 5 seconds
  if (rpmStartTime != 0 && now - rpmStartTime >= rpmInterval) {

    float elapsedMinutes = (now - rpmStartTime) / 60000.0;

    rpm = (totalDegrees / 360.0) / elapsedMinutes;

    totalDegrees = 0;
    rpmStartTime = now;
  }
  unsigned long currentmillis = millis();



  if (currentmillis - prevmillis >= interval) {
    prevmillis = currentmillis;

    //Temperature: average whichever sensors are actually working
    sensors.requestTemperatures();
    float tempC = sensors.getTempCByIndex(0);
    bool dsOk = (tempC != DEVICE_DISCONNECTED_C);

    sensors_event_t humidity, temp;
    bool shtRead = shtOk && sht4.getEvent(&humidity, &temp);

    if (dsOk && shtRead) TrueTemp = (tempC + temp.temperature) / 2;
    else if (dsOk) TrueTemp = tempC;
    else if (shtRead) TrueTemp = temp.temperature;
    else TrueTemp = NAN;

    humid = shtRead ? humidity.relative_humidity : NAN;
    bmppressure = bmpOk ? bmp.readPressure() / 1000.0 : NAN;
    const double NORTH_OFFSET = 0;
    if (windDirOk) {
      winddir = fmod((as5602.readAngle() * 360.0 / 4096.0) + NORTH_OFFSET, 360.0);
    } else {
      winddir = NAN;
    }

    Serial.print("Temperature is ");
    Serial.print(TrueTemp);
    Serial.print(" *C Humidity is ");
    Serial.print(humid);
    Serial.print(" % Barometric Pressure is ");
    Serial.print(bmppressure);
    Serial.print(" kPa Wind speed thingy rpm is ");
    Serial.print(rpm);
    Serial.print(" RPM Angle is ");
    Serial.print(winddir);
    Serial.println(" Degrees");
  }
}
