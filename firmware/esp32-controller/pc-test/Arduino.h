#pragma once
// Minimaler Ersatz der Arduino/ESP32-Umgebung fuer den PC-Test
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <functional>
#include <algorithm>
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define OUTPUT 1
#define SERIAL_8N1 0
#define ADC_11db 3
#define PROGMEM
#define WIFI_AP 2
#define HTTP_GET 1
#define HTTP_POST 2
using std::max; using std::min;
extern uint32_t g_ms; extern int g_mv; extern int g_pins[64];
inline uint32_t millis(){return g_ms;}
// Pins koennen an eine Simulation gehaengt werden (SWD-Ziel im Test)
extern void (*g_pin_mode_hook)(int,int); extern void (*g_pin_write_hook)(int,int); extern int (*g_pin_read_hook)(int);
#define ESP_ARDUINO_VERSION_MAJOR 3
extern int g_wr[64]; extern int g_beepEdges;
extern int g_lastHz;
inline void ledcAttach(int,int,int){}
inline void ledcWriteTone(int p,int hz){ int h=hz?HIGH:LOW; if(h==HIGH && g_wr[p]==LOW) g_beepEdges++; g_wr[p]=h; if(hz) g_lastHz=hz; }
inline void ledcWrite(int p,int v){ int h=v?HIGH:LOW; if(h==HIGH && g_wr[p]==LOW) g_beepEdges++; g_wr[p]=h; }
inline void pinMode(int p,int m){ if(g_pin_mode_hook) g_pin_mode_hook(p,m); }
inline void digitalWrite(int p,int v){ g_wr[p]=v; if(g_pin_write_hook) g_pin_write_hook(p,v); }
inline int digitalRead(int p){ if(g_pin_read_hook){ int r=g_pin_read_hook(p); if(r>=0) return r; } return g_pins[p];}
inline void delayMicroseconds(int){}
inline uint32_t analogReadMilliVolts(int){return g_mv;}
inline void analogReadResolution(int){}
inline void analogSetPinAttenuation(int,int){}
struct String : std::string { String(){} String(const char*s):std::string(s){} String(const std::string&s):std::string(s){}
  long toInt() const { return atol(c_str()); } String operator+(const String&o) const { return String(std::string(*this)+std::string(o)); }
  String operator+(const char*o) const { return String(std::string(*this)+o); } };
struct HWSerial{ std::vector<uint8_t> tx; std::deque<uint8_t> rx; bool quiet=false;
 void begin(long,int=0,int=0,int=0){} void println(const char*s){if(!quiet)puts(s);}
 template<class...A> void printf(const char*f,A...a){if(!quiet)::printf(f,a...);}
 size_t write(const uint8_t*b,size_t n){tx.insert(tx.end(),b,b+n);return n;}
 int available(){return rx.size();} int read(){int b=rx.front();rx.pop_front();return b;} };
extern HWSerial Serial, Serial2;
struct IP{ String toString() const { return "192.168.4.1"; } };
struct WiFiC{ String ssid, pass; void mode(int){} bool softAP(const char*s,const char*p){ssid=s;pass=p;return true;} IP softAPIP(){return IP();} };
extern WiFiC WiFi;
struct EspC{ uint64_t getEfuseMac(){ return 0xA1B2C3D4E5F6ULL; } };
extern EspC ESP;
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload{ int status=0; size_t currentSize=0; uint8_t buf[1436]; };
struct WebServer{ std::map<std::string,std::function<void()>> h, hu; HTTPUpload up; std::map<std::string,std::string> args; int code=0; std::string body;
 WebServer(int){} void on(const char*p,int m,std::function<void()> f){h[std::to_string(m)+p]=f;}
 void on(const char*p,int m,std::function<void()> f,std::function<void()> u){h[std::to_string(m)+p]=f;hu[std::to_string(m)+p]=u;}
 HTTPUpload& upload(){return up;}
 // Datei-Upload wie der echte Server: START, WRITE in Stuecken, END, dann der Abschluss-Handler
 std::string callUpload(const char*p,std::map<std::string,std::string> a,const std::vector<uint8_t>&data){
  std::string k=std::to_string(HTTP_POST)+p; args=a; up.status=UPLOAD_FILE_START; up.currentSize=0; hu[k]();
  for(size_t o=0;o<data.size();o+=sizeof up.buf){ size_t n=std::min(sizeof up.buf,data.size()-o); memcpy(up.buf,&data[o],n);
   up.currentSize=n; up.status=UPLOAD_FILE_WRITE; hu[k](); }
  up.status=UPLOAD_FILE_END; up.currentSize=0; hu[k](); h[k](); return body; } void onNotFound(std::function<void()>){}
 void begin(){} void handleClient(){} void sendHeader(const char*,const char*){}
 void send(int c,const char*,const String&b){code=c;body=b;} void send_P(int c,const char*,const char*b){code=c;body=b;}
 bool hasArg(const char*n){return args.count(n);} String arg(const char*n){return args.count(n)?String(args[n]):String("");}
 std::string call(int m,const char*p,std::map<std::string,std::string> a={}){args=a;h[std::to_string(m)+p]();return body;} };
struct Preferences{ static std::map<std::string,std::vector<uint8_t>> store;
 bool begin(const char*,bool){return true;} size_t getBytesLength(const char*k){return store.count(k)?store[k].size():0;}
 size_t getBytes(const char*k,void*b,size_t n){memcpy(b,store[k].data(),n);return n;}
 size_t putBytes(const char*k,const void*b,size_t n){store[k].assign((const uint8_t*)b,(const uint8_t*)b+n);return n;} };
