// ======================================================
// ECG_MI_PPG_C_W3_V3_014.ino
// CardioSnap AI Prototype
// ESP32-C3 Super Mini
// ECG + PCG + MAX30102 + MLX90614
// OLED + Web Server
// Sampling:
// ECG  : 250Hz
// PCG  : 500Hz
// PPG  : 100Hz
// TEMP : 2Hz
// ======================================================

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include "MAX30105.h"
#include <Adafruit_MLX90614.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "app_httpd.h"

// OLED
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_ADDR 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// PIN MAP
constexpr uint8_t SDA_PIN = 8;
constexpr uint8_t SCL_PIN = 9;
constexpr uint8_t LO_PLUS = 4;
constexpr uint8_t LO_MINUS = 3;
constexpr uint8_t PCG_PIN = 1;
constexpr uint8_t ECG_PIN = 0;

// WIFI
const char* ap_ssid = "CardioSnap-W03";
const char* ap_pass = "12345678";
WebServer server(80);

// SENSOR OBJECTS
MAX30105 max30102;
Adafruit_MLX90614 mlx;

// SHARED DATA
volatile uint32_t sampleTS = 0;
volatile int ecgValue = 0;
volatile int ecgBpmValue = 0;
volatile int pcgValue = 0;
volatile bool leadOff = false;
volatile long irValue = 0;
volatile long redValue = 0;
volatile int bpmValue = 0;
volatile float spo2Value = 0.0f;
volatile float bodyTempValue = 0.0f;

// TIME CONTROL
unsigned long lastECG = 0;
unsigned long lastPCG = 0;
unsigned long lastPPG = 0;
unsigned long lastTEMP = 0;
unsigned long lastOLED = 0;
unsigned long lastWiFiCheck = 0;

// SAMPLING INTERVALS
constexpr unsigned long ECG_INTERVAL = 4;    // 250Hz
constexpr unsigned long PCG_INTERVAL = 1000 / PCG_SAMPLE_RATE_HZ; // 500Hz
constexpr unsigned long PPG_INTERVAL = 10;   // 100Hz
constexpr unsigned long TEMP_INTERVAL = 500; // 2Hz

// PPG BUFFER FOR SpO2
constexpr int BUFFER_SIZE = 100;
long irBuf[BUFFER_SIZE];
long redBuf[BUFFER_SIZE];
int bufIndex = 0;

// ECG DATA BUFFER
constexpr int ECG_BUFFER_SIZE = 500; ////เดิมเป็น 500
int ecgBuffer[ECG_BUFFER_SIZE];
int ecgIndex = 0;

// ===== FILTER =====⚡
float ecgFiltered = 0;   ////เดิมเป็น 0
float pcgFiltered = 0;

// ECG R-PEAK DETECTION
float SPKI = 0;
float NPKI = 0;
float THRESHOLD1 = 0;
float THRESHOLD2 = 0;
unsigned long lastRPeak = 0;
bool ptInitialized = false;

// PPG BPM VARIABLES=====================================================
long lastBeat = 0;

int readADC_Avg(uint8_t pin, int samples = 4) {
    long sum = 0;
    for (int i = 0; i < samples; i++) {
        sum += analogRead(pin);
    }
    return sum / samples;
}

void showSplash() {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(0, 0);
    display.println("CARDIO");
    display.setCursor(16, 20);
    display.println("SNAP AI");
    display.display();
    delay(1500);
}

void updateOLED() {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    display.setCursor(0, 0);
    display.print("ECG:");
    display.print(ecgValue);
    display.print(" HR:");
    display.println(ecgBpmValue);

    display.setCursor(0, 10);
    display.print("PPG HR:");
    display.println(bpmValue);

    display.setCursor(0, 20);
    display.print("SpO2:");
    display.print(spo2Value, 1);
    display.print("%");
    display.print(" T:");
    display.print(bodyTempValue, 1);
    display.print("C");

    display.setCursor(80, 10);
    display.print("Lead:");
    display.print(leadOff ? "OFF" : "OK");

    display.display();
}



void setup() {
    Serial.begin(115200);
    delay(300);

    pinMode(LO_PLUS, INPUT);
    pinMode(LO_MINUS, INPUT);

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(400000);

    if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        Serial.println("OLED OK");
        display.setRotation(2);
        showSplash();
    } else {
        Serial.println("OLED FAIL");
    }

    if (mlx.begin()) {
        Serial.println("MLX OK");
    }

    if (max30102.begin(Wire)) {
        Serial.println("MAX30102 OK");
        max30102.setup();
    } else {
        Serial.println("MAX30102 FAIL");
    }

    WiFi.disconnect(true);
    delay(100);
    WiFi.mode(WIFI_AP);
    WiFi.setSleep(false);
    WiFi.softAPdisconnect(false);

    IPAddress apIP(192, 168, 4, 1);
    if (!WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0))) {
        Serial.println("AP config failed");
    }

    if (!WiFi.softAP(ap_ssid, ap_pass, 1, 0, 4)) {
        Serial.println("AP start failed");
    }

    delay(200);

    Serial.print("IP : ");
    Serial.println(WiFi.softAPIP());

    setupWebServer(server);
    server.begin();
    // ESP32 WebServer does not provide setTimeout(), so we omit it here.
    Serial.println("SYSTEM READY");
}

// Input สัญญาณ ECG จาก ADC และคำนวณค่า BPM โดยตรวจหา R-peak เพื่อหาช่วง RR และแปลงเป็นอัตราการเต้นของหัวใจ

void processECGHeartRate(int ecgSample) {
    static int previousECG = 0;
    static float integration = 0;
    static float prev1 = 0;
    static float prev2 = 0;

    int derivative = ecgSample - previousECG;
    previousECG = ecgSample;
    float squared = derivative * derivative;

    integration = integration * 0.90f + squared * 0.10f;

    if (!ptInitialized) {
        SPKI = integration;
        NPKI = integration * 0.5f;
        THRESHOLD1 = NPKI + 0.25f * (SPKI - NPKI);
        THRESHOLD2 = THRESHOLD1 * 0.5f;
        prev1 = integration;
        prev2 = integration;
        ptInitialized = true;
    }

    if (prev1 > prev2 && prev1 > integration && prev1 > THRESHOLD1) {
        unsigned long now = millis();

        // Refractory 200 ms
        if (now - lastRPeak >= 200) {
            SPKI = 0.125f * prev1 + 0.875f * SPKI;
            unsigned long RR = now - lastRPeak;

            if (RR > 300 && RR < 2000) {
                ecgBpmValue = 60000 / RR;
            }

            lastRPeak = now;
        }
    } else {
        NPKI = 0.125f * integration + 0.875f * NPKI;
    }

    prev2 = prev1;
    prev1 = integration;

    THRESHOLD1 = NPKI + 0.25f * (SPKI - NPKI);
    THRESHOLD2 = THRESHOLD1 * 0.5f;
}

// ===== SIGNAL PROCESS =====⚡

void processECGSignal() {
    
    ecgFiltered = 0.8f * ecgFiltered + 0.2f * (float)ecgValue;
    ecgValue = (int)ecgFiltered;
}

void processPCGSignal() {
    static float baseline = 0.0f;
    float centered = (float)pcgValue - baseline;
    baseline = baseline * 0.92f + (float)pcgValue * 0.08f;
    float detrended = centered;
    pcgFiltered = pcgFiltered * 0.7f + detrended * 0.3f;
    pcgValue = (int)constrain(pcgFiltered * 1.5f, -2048, 2048);
}

// ===== LOOP =====✅
void loop() {
    unsigned long now = millis();
    sampleTS = now;
        // ECG✅
    if (now - lastECG >= ECG_INTERVAL) {
        lastECG = now;
        leadOff = digitalRead(LO_PLUS) || digitalRead(LO_MINUS);
        int raw = readADC_Avg(ECG_PIN, 4);//ค่าเดิม 8 --การทดลองที่ 1 ค่า 4  ⚡
        ecgValue = raw;
        processECGSignal();

        if (!leadOff) {
            processECGHeartRate(ecgValue);
        } else {
            ecgBpmValue = 0;
        }

        ecgBuffer[ecgIndex++] = ecgValue;

        if (ecgIndex >= ECG_BUFFER_SIZE) {
            ecgIndex = 0;
        }
    }
        // PCG✅
    if (now - lastPCG >= PCG_INTERVAL) {
        lastPCG = now;
        pcgValue = analogRead(PCG_PIN);
        processPCGSignal();
    }
        // SpO2✅
    if (now - lastPPG >= PPG_INTERVAL) {
        lastPPG = now;
        irValue = max30102.getIR();
        redValue = max30102.getRed();

        static long irAvg = 0;
        static bool pulseDetected = false;

        irAvg = (irAvg * 7 + irValue) / 8;
        long threshold = irAvg + 1000;

        if (irValue > threshold && !pulseDetected) {
            pulseDetected = true;
            long delta = now - lastBeat;
            if (delta > 400 && delta < 1500) {
                bpmValue = 60000 / delta;
            }
            lastBeat = now;
        }

        if(irValue < 5000){
            pulseDetected = false;
            bpmValue = 0;
        }
        else if(irValue < threshold){
            pulseDetected = false;
        }

        if (bufIndex < BUFFER_SIZE) {
            irBuf[bufIndex] = irValue;
            redBuf[bufIndex] = redValue;
            bufIndex++;
        }
    }
        // MLX✅===== Temp =====
    if (now - lastTEMP >= TEMP_INTERVAL) {
        lastTEMP = now;
        float t = mlx.readObjectTempC();
        if (!isnan(t)) {
            bodyTempValue = t + 2.0f;
        }
    }

        // Buffer SpO2✅

    if (bufIndex >= BUFFER_SIZE) {
        long irMax = irBuf[0];
        long irMin = irBuf[0];
        long redMax = redBuf[0];
        long redMin = redBuf[0];
        long irSum = 0;
        long redSum = 0;

        for (int i = 0; i < BUFFER_SIZE; i++) {
            irSum += irBuf[i];
            redSum += redBuf[i];
            irMax = max(irMax, irBuf[i]);
            irMin = min(irMin, irBuf[i]);
            redMax = max(redMax, redBuf[i]);
            redMin = min(redMin, redBuf[i]);
        }

        float dcIR = irSum / float(BUFFER_SIZE);
        float dcRED = redSum / float(BUFFER_SIZE);
        float acIR = irMax - irMin;
        float acRED = redMax - redMin;

        if (dcIR > 5000 && dcRED > 5000 && acIR > 0 && acRED > 0) {
            float R = (acRED / dcRED) / (acIR / dcIR);
            spo2Value = -45.06f * R * R + 30.354f * R + 94.845f;
            spo2Value = constrain(spo2Value, 70, 100);
        } else {
            spo2Value = 0;
        }

        bufIndex = 0;
    }


    if (now - lastOLED >= 2000) {
        lastOLED = now;
        updateOLED();
    }

    if (now - lastWiFiCheck >= 10000) {
        lastWiFiCheck = now;
        Serial.print("WiFi AP clients: ");
        Serial.println(WiFi.softAPgetStationNum());
    }

    server.handleClient();
    yield();
}
