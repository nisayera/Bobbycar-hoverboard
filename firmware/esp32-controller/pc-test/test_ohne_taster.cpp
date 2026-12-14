// PC-Test: esp32-controller.ino OHNE Taster (USE_ARM_BUTTON 0, Standard)
#define NO_BOOT_BEEP 1
#include "Arduino.h"
#include "Wire.h"
uint32_t g_ms=0; int g_mv=418; int g_pins[64]; int g_wr[64]; int g_beepEdges=0; HWSerial Serial, Serial2; WiFiC WiFi; EspC ESP;
std::map<std::string,std::vector<uint8_t>> Preferences::store;
bool g_imu_present=true; float g_imu_pitch=0, g_imu_rate=0; TwoWire Wire;
// SWD: Platine #0 (GPIO18/19) ist der simulierte GD32, an #1 (GPIO21/22) haengt nichts
#include "../../swdflash/swd_sim.h"
static void pmode(int p,int m){ if(p==18) swdsim_dir(m==OUTPUT); }
static void pwrite(int p,int v){ if(p==19) swdsim_clk(v); else if(p==18) swdsim_out(v); }
static int  pread(int p){ if(p==18) return swdsim_in(); if(p==21) return 1; return -1; }
void (*g_pin_mode_hook)(int,int)=pmode; void (*g_pin_write_hook)(int,int)=pwrite; int (*g_pin_read_hook)(int)=pread;
#include "../esp32-controller.ino"
int lastSpeed[2]={0,0}; int frames=0, bad=0;
void decode(){auto&v=Serial2.tx; for(size_t i=0;i+8<=v.size();i+=8){ if(v[i]!='/'||v[i+1]!=0){bad++;continue;}
  uint16_t c=v[i+6]|(v[i+7]<<8); if(c!=crc16(&v[i],6)){bad++;continue;} int sl=v[i+2]; int16_t s=v[i+3]|(v[i+4]<<8); lastSpeed[sl]=s; frames++;} v.clear();}
void run(int ms){for(int t=0;t<ms;t++){g_ms++; loop(); decode();}}
void press(){g_pins[PIN_BUTTON]=LOW; run(100); g_pins[PIN_BUTTON]=HIGH; run(100);}
void reply(int16_t spd){uint8_t f[15]={0xCD,0xAB,0,(uint8_t)spd,(uint8_t)(spd>>8),0x1C,0x0C,10,0,1,0,0,0};uint16_t c=crc16(f,13);f[13]=c;f[14]=c>>8;for(auto b:f)Serial2.rx.push_back(b);}
int fails=0; void chk(bool c,const char*m){printf("%s %s\n",c?"ok:  ":"FAIL:",m); if(!c)fails++;}
int main(){ for(int i=0;i<64;i++)g_pins[i]=HIGH;
 Serial.quiet=true; setup();
 chk(armed,"ohne Taster: Fahrfreigabe immer an");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0&&lastSpeed[1]==0,"Start mit Vollgas: Motoren 0");
 g_mv=418; run(1500); g_mv=2100; run(3000); chk(lastSpeed[0]==750&&lastSpeed[1]==-750,"Gas im Leerlauf gewesen, dann Gas: faehrt ohne Taster (#0=+750, #1=-750)");
 g_mv=0; run(40); chk(lastSpeed[0]==0,"Gaskabel ab: sofort 0");
 g_mv=418; run(1500); g_mv=2100; run(3000); chk(lastSpeed[0]==750,"Gaskabel wieder dran, Leerlauf, Gas: faehrt wieder von allein");
 server.call(HTTP_POST,"/api/calib",{{"what","on"}}); run(200); g_mv=2300; run(500); chk(lastSpeed[0]==0,"Kalibrieren: Motoren 0");
 server.call(HTTP_POST,"/api/calib",{{"what","off"}}); g_mv=418; run(1500); g_mv=2100; run(3000); chk(lastSpeed[0]>0,"nach Kalibrieren Leerlauf, Gas: faehrt wieder");
 printf(fails?"%d FEHLER\n":"ALLE TESTS BESTANDEN (0 Fehler)\n",fails); return fails?1:0; }
