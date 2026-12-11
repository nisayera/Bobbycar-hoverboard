#pragma once
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <vector>
#include <deque>
#define LOW 0
#define HIGH 1
#define INPUT_PULLUP 2
#define SERIAL_8N1 0
#define ADC_11db 3
extern uint32_t g_ms; extern int g_mv; extern int g_pins[64];
inline uint32_t millis(){return g_ms;}
inline void pinMode(int,int){}
inline int digitalRead(int p){return g_pins[p];}
inline uint32_t analogReadMilliVolts(int){return g_mv;}
inline void analogReadResolution(int){}
inline void analogSetPinAttenuation(int,int){}
struct HWSerial{ std::vector<uint8_t> tx; std::deque<uint8_t> rx; bool quiet=false;
 void begin(long,int=0,int=0,int=0){} void println(const char*s){if(!quiet)puts(s);}
 template<class...A> void printf(const char*f,A...a){if(!quiet)::printf(f,a...);}
 size_t write(const uint8_t*b,size_t n){tx.insert(tx.end(),b,b+n);return n;}
 int available(){return rx.size();} int read(){int b=rx.front();rx.pop_front();return b;} };
extern HWSerial Serial, Serial2;
