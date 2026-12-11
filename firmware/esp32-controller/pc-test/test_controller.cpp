// PC-Test fuer esp32-controller.ino (Gas-Logik, uartBus-Frames, Rueckmeldung, Einstellseite)
#include "Arduino.h"
uint32_t g_ms=0; int g_mv=418; int g_pins[64]; HWSerial Serial, Serial2; WiFiC WiFi; EspC ESP;
std::map<std::string,std::vector<uint8_t>> Preferences::store;
#include "../esp32-controller.ino"
int lastSpeed[2]={0,0}; int frames=0, bad=0;
void decode(){auto&v=Serial2.tx; for(size_t i=0;i+8<=v.size();i+=8){ if(v[i]!='/'||v[i+1]!=0){bad++;continue;}
  uint16_t c=v[i+6]|(v[i+7]<<8); if(c!=crc16(&v[i],6)){bad++;continue;} int sl=v[i+2]; int16_t s=v[i+3]|(v[i+4]<<8); lastSpeed[sl]=s; frames++;} v.clear();}
void run(int ms){for(int t=0;t<ms;t++){g_ms++; loop(); decode();}}
void reply(int16_t spd){uint8_t f[15]={0xCD,0xAB,0,(uint8_t)spd,(uint8_t)(spd>>8),0x1C,0x0C,10,0,1,0,0,0};uint16_t c=crc16(f,13);f[13]=c;f[14]=c>>8;for(auto b:f)Serial2.rx.push_back(b);}
int fails=0; void chk(bool c,const char*m){printf("%s %s\n",c?"ok:  ":"FAIL:",m); if(!c)fails++;}
int main(){ for(int i=0;i<64;i++)g_pins[i]=HIGH; Serial.quiet=true; setup();
 chk(WiFi.ssid=="Bobbycar" && WiFi.pass=="bobby-A1B2C3","WLAN Bobbycar mit Start-Passwort aus Chip-Nummer");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0&&lastSpeed[1]==0,"Start mit Vollgas: gesperrt");
 g_mv=418; run(1000); g_mv=2100; run(3000); chk(lastSpeed[0]==750&&lastSpeed[1]==-750,"Stufe 2: #0=+750, #1=-750 (umgekehrt)");
 g_pins[PIN_GEAR_HIGH]=LOW; run(2000); chk(lastSpeed[0]==1000,"Stufe 3: 1000");
 g_mv=0; run(40); chk(lastSpeed[0]==0,"Gaskabel ab: sofort 0");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0,"Kabel wieder dran, Gas gedrueckt: bleibt 0");
 g_mv=418; run(1500); g_pins[PIN_REVERSE]=LOW; reply(250); run(100); g_mv=2100; for(int i=0;i<40;i++){reply(250);run(25);}
 chk(lastSpeed[0]>=0,"Rueckwaerts bei Fahrt + Gas: keine Umkehr");
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);} g_mv=2100; for(int i=0;i<160;i++){reply(0);run(25);}
 chk(lastSpeed[0]==-500&&lastSpeed[1]==500,"Stillstand + Rueckwaerts: max 50 %");
 g_pins[PIN_REVERSE]=HIGH; g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);}
 // Einstellseite
 std::string st=server.call(HTTP_GET,"/api/status"); chk(st.find("\"t0\":{\"volt\":31.00")!=std::string::npos,"Status-JSON mit Spannung 31,00 V");
 FILE*f=fopen("/tmp/status.json","w");fputs(st.c_str(),f);fclose(f);
 // Stufe 3 auf 400 setzen, waehrend gefahren wird -> erst im Stillstand
 g_mv=2100; for(int i=0;i<120;i++){reply(300);run(25);} int before=lastSpeed[0];
 server.call(HTTP_POST,"/api/settings",{{"gear3","400"},{"rampDown","100"}}); for(int i=0;i<40;i++){reply(300);run(25);}
 chk(before==1000 && lastSpeed[0]==1000 && pendingApply,"Einstellung waehrend der Fahrt: noch nicht uebernommen");
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);} chk(!pendingApply && cfg.gear_permille[2]==400,"im Stillstand uebernommen");
 g_mv=2100; for(int i=0;i<160;i++){reply(0);run(25);} chk(lastSpeed[0]==400,"Stufe 3 jetzt 400");
 server.call(HTTP_POST,"/api/settings",{{"gear3","99999"},{"deadzone","-5"}}); chk(S.gear[2]==1000 && S.deadzone==0,"unsinnige Werte werden begrenzt");
 // Kalibrieren
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);}
 std::string r=server.call(HTTP_POST,"/api/calib",{{"what","idle"}}); chk(r.find("false")!=std::string::npos,"Kalibrieren ohne Kalibriermodus abgelehnt");
 server.call(HTTP_POST,"/api/calib",{{"what","on"}}); g_mv=2100; run(200); chk(lastSpeed[0]==0,"Kalibriermodus: Motoren 0 trotz Vollgas");
 g_mv=450; run(100); server.call(HTTP_POST,"/api/calib",{{"what","idle"}}); g_mv=2300; run(100); r=server.call(HTTP_POST,"/api/calib",{{"what","full"}});
 chk(S.idleRaw>=550&&S.idleRaw<=565 && S.fullRaw>=2850&&S.fullRaw<=2860,"Leerlauf/Vollgas uebernommen");
 g_mv=50; run(100); r=server.call(HTTP_POST,"/api/calib",{{"what","idle"}}); chk(r.find("unplausibel")!=std::string::npos,"unplausibler Leerlauf abgelehnt");
 server.call(HTTP_POST,"/api/calib",{{"what","off"}}); g_mv=2300; run(1000); chk(lastSpeed[0]==0,"nach Kalibrieren mit Gas: gesperrt bis Leerlauf");
 // Passwort
 r=server.call(HTTP_POST,"/api/password",{{"pass","kurz"}}); chk(r.find("false")!=std::string::npos,"zu kurzes Passwort abgelehnt");
 server.call(HTTP_POST,"/api/password",{{"pass","DUMMY-testwert"}}); chk(strcmp(S.wifiPass,"DUMMY-testwert")==0,"Passwort gespeichert");
 // Neustart: Einstellungen bleiben
 Settings old=S; loadSettings(); chk(memcmp(&old,&S,sizeof S)==0,"Einstellungen ueberleben Neustart");
 server.call(HTTP_POST,"/api/defaults"); chk(S.gear[2]==1000 && strcmp(S.wifiPass,"DUMMY-testwert")==0,"Werkseinstellungen, Passwort bleibt");
 chk(bad==0&&frames>100,"alle Frames gueltig (CRC)");
 std::string page=server.call(HTTP_GET,"/"); f=fopen("/tmp/page.html","w");fputs(page.c_str(),f);fclose(f);
 printf("Frames %d, Fehler %d\n%s\n",frames,bad,fails?"FEHLGESCHLAGEN":"ALLE TESTS BESTANDEN"); return fails;}
