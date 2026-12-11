#include "Arduino.h"
uint32_t g_ms=0; int g_mv=418; int g_pins[64]; HWSerial Serial, Serial2;
#include "../esp32-controller.ino"
static uint16_t crcx(const uint8_t*p,int n){return crc16(p,n);}
int lastSpeed[2]={0,0}; int frames=0, bad=0;
void decode(){auto&v=Serial2.tx; for(size_t i=0;i+8<=v.size();i+=8){ if(v[i]!='/'||v[i+1]!=0){bad++;continue;}
  uint16_t c=v[i+6]|(v[i+7]<<8); if(c!=crcx(&v[i],6)){bad++;continue;} int sl=v[i+2]; int16_t s=v[i+3]|(v[i+4]<<8); lastSpeed[sl]=s; frames++;} v.clear();}
void run(int ms){for(int t=0;t<ms;t++){g_ms++; loop(); decode();}}
void reply(int16_t spd){uint8_t f[15]={0xCD,0xAB,0,(uint8_t)spd,(uint8_t)(spd>>8),0x1C,0x0C,10,0,1,0,0,0};uint16_t c=crcx(f,13);f[13]=c;f[14]=c>>8;for(auto b:f)Serial2.rx.push_back(b);}
int main(){ for(int i=0;i<64;i++)g_pins[i]=HIGH; Serial.quiet=true; setup();
 int fails=0; auto chk=[&](bool c,const char*m){printf("%s %s\n",c?"ok:  ":"FAIL:",m); if(!c)fails++;};
 g_mv=2100; run(2000); chk(lastSpeed[0]==0&&lastSpeed[1]==0,"Start mit Vollgas: gesperrt");
 g_mv=418; run(1000); g_mv=2100; run(3000); chk(lastSpeed[0]==750&&lastSpeed[1]==-750,"Stufe 2 (Schalter offen): #0=+750, #1=-750 (umgekehrt)");
 g_pins[PIN_GEAR_HIGH]=LOW; run(2000); chk(lastSpeed[0]==1000,"Stufe 3: 1000");
 g_mv=0; run(40); chk(lastSpeed[0]==0,"Gaskabel ab: sofort 0");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0,"Kabel wieder dran, Gas gedrueckt: bleibt 0");
 g_mv=418; run(1500); g_pins[PIN_REVERSE]=LOW; reply(250); run(100); g_mv=2100; for(int i=0;i<40;i++){reply(250);run(25);} 
 chk(lastSpeed[0]>=0,"Rueckwaerts geschaltet, aber Gas gedrueckt -> keine Richtungsumkehr ueber Gas");
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);} g_mv=2100; for(int i=0;i<160;i++){reply(0);run(25);}
 chk(lastSpeed[0]==-500&&lastSpeed[1]==500,"Stillstand + Rueckwaerts: #0=-500, #1=+500 (Rueckwaerts max 50%)");
 chk(tele[0].volt>30.0&&tele[0].volt<31.01,"Rueckmeldung der Platine gelesen (31,00 V)");
 chk(bad==0&&frames>100,"alle gesendeten Frames gueltig (CRC)");
 printf("Frames %d, Fehler %d\n%s\n",frames,bad,fails?"FEHLGESCHLAGEN":"ALLE TESTS BESTANDEN"); return fails;}
