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

//stuff to set up idk what to call it
double TrueTemp = 0;
double humid = 0;
double bmppressure = 0;
//RESTful Api endpoint
const char* serverName = "http://10.1.3.47";
// Temperature Sensor Defining
#define onewirebus 15
OneWire oneWire(onewirebus);
DallasTemperature sensors(&oneWire);
WebServer server(80);
//Counting
unsigned long prevmillis = 0;
const long interval = 5000;
//LEDs
int LEDG = 23;
int LEDR  = 19;
//Humidity Sensor Define
Adafruit_SHT4x sht4 = Adafruit_SHT4x();
//website
const char dashboardHTML[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Live Sensor Dashboard</title>
    <style>
        body { font-family: Arial, sans-serif; background-color: #121212; color: #ffffff; text-align: center; padding-top: 50px; }
        .gauge-container { display: flex; justify-content: center; gap: 20px; margin-top: 30px; }
        .card { background: #1e1e1e; border: 1px solid #333; padding: 25px; border-radius: 12px; width: 160px; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        .card h3 { margin: 0 0 10px 0; color: #90caf9; font-size: 16px; }
        .value { font-size: 30px; font-weight: bold; color: #66bb6a; }
        #status { font-style: italic; color: #ffa726; margin-top: 15px; }
    </style>
</head>
<body>
    <h2>Live Data Dashboard</h2>
    <div id="status">Connecting...</div>
    <div class="gauge-container">
        <div class="card">
            <h3>Temperature</h3>
            <div id="temp-val" class="value">--°C</div>
        </div>
        <div class="card">
            <h3>Humidity</h3>
            <div id="humidity-val" class="value">--%</div>
        </div>
        <div class="card">
            <h3>Barometric Pressure</h3>
            <div id="pressure-val" class="value">--kPa</div>
        </div>
        <div class="card">
            <h3>Wind Speed</h3>
            <div id="humidity-val" class="value">--k/h</div>
        </div>
        <div class="card">
            <h3>Wind Direction</h3>
            <div id="humidity-val" class="value">--</div>
        </div>
    </div>
    <script>
        // CRITICAL: Changing this to a relative path allows the dashboard to 
        // read directly from the ESP32 automatically without hardcoding IPs
        const apiUrl = '/data'; 

        async function updateDashboard() {
            try {
                const response = await fetch(apiUrl);
                if (!response.ok) throw new Error('Network response failed');
                const data = await response.json();

                document.getElementById('temp-val').textContent = data.temperature.toFixed(2) + '°C';
                document.getElementById('humidity-val').textContent = data.humidity.toFixed(2) + '%';
                document.getElementById('pressure-val').textContent = data.pressure.toFixed(2) + 'kPa';
                document.getElementById('status').textContent = 'Live (Updated: ' + new Date().toLocaleTimeString() + ')';
                document.getElementById('status').style.color = '#66bb6a';
            } catch (error) {
                console.error('Fetch error:', error);
                document.getElementById('status').textContent = 'Disconnected / Waiting for device...';
                document.getElementById('status').style.color = '#ef5350';
            }
        }
        updateDashboard();
        setInterval(updateDashboard, 2000);
    </script>
</body>
</html>
)=====";
//Bmp280
Adafruit_BMP280 bmp;

void setup() {
  pinMode(LEDG, OUTPUT);
  pinMode(LEDR, OUTPUT);
  Serial.begin(9600);
  //Temperature Sensor Initialise
  sensors.begin();
  //I2C Initialise
  Wire.begin(21, 22);
  Wire.setClock(100000);
  //Humidity Initialise
  sht4.begin(&Wire);
  //bmp
  bmp.begin();

  //WIFI Connection
  WiFi.mode(WIFI_STA);
  WiFi.begin(SSIDS, PASSWORDS);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    digitalWrite(LEDR, HIGH);
    delay(250);
    digitalWrite(LEDR, LOW);
    delay(250);
    
  }
  digitalWrite(LEDG, HIGH);

  Serial.println("\nConnected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  //Server setup
  server.on("/", []() {
    server.send(200, "text/html", dashboardHTML);
  });
  server.on("/data", []() {
    String jsonResponse = "{\"temperature\":" + String(TrueTemp) + ",\"humidity\":" + String(humid) + ",\"pressure\":" + String(bmppressure) + "}";
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "application/json", jsonResponse);
  });

  server.begin();
}







void loop() {
  server.handleClient();
  unsigned long currentmillis = millis();
  if (currentmillis - prevmillis >= interval){
    prevmillis = currentmillis;
    sensors.requestTemperatures();
    float tempC = sensors.getTempCByIndex(0);
    sensors_event_t humidity, temp;
    sht4.getEvent(&humidity, &temp);
    humid = humidity.relative_humidity;
    float shtTemp = temp.temperature; 
    bmppressure = bmp.readPressure()/1000;
    TrueTemp = (tempC + shtTemp) / 2;
    Serial.print("Temperature is ");
    Serial.print(TrueTemp);
    Serial.print(" *C Humidity is ");
    Serial.print(humid);
    Serial.print(" % Barometric Pressure is ");
    Serial.print(bmppressure);
    Serial.println(" kPa");

  }
  
}
