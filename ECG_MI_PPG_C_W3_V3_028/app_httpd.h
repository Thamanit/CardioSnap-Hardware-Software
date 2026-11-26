#pragma once
#include <WebServer.h>


// ===== Shared sensor data =====

constexpr uint16_t PCG_SAMPLE_RATE_HZ = 500; //การตั้งค่าเสียง ⚡
constexpr unsigned long PCG_INTERVAL_MS = 2;   // 500Hz => 2 ms

extern volatile uint32_t sampleTS;
extern volatile int ecgValue;
extern volatile int ecgBpmValue;
extern volatile int pcgValue;
extern volatile bool leadOff;
extern volatile long irValue;
extern volatile long redValue;
extern volatile float spo2Value;
extern volatile float bodyTempValue;
extern volatile int bpmValue;

// ตัวแปรเหล่านี้ใช้รับข้อมูล input จากเซนเซอร์และเก็บค่าที่คำนวณแล้วเพื่อใช้ร่วมกันระหว่างไฟล์
// สำหรับแสดงผลและส่งข้อมูลสัญญาณไปยังเว็บในรูปแบบเรียลไทม์

// ===== Web =====

void setupWebServer(WebServer &server);