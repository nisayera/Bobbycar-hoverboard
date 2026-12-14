// PC-Test fuer esp32-controller.ino (Gas-Logik, uartBus-Frames, Rueckmeldung, Einstellseite)
#include "Arduino.h"
#include "Wire.h"
uint32_t g_ms=0; int g_mv=418; int g_pins[64]; int g_wr[64]; int g_beepEdges=0; int g_lastHz=0; HWSerial Serial, Serial2; WiFiC WiFi; EspC ESP;
std::map<std::string,std::vector<uint8_t>> Preferences::store;
bool g_imu_present=true; float g_imu_pitch=0, g_imu_rate=0; TwoWire Wire;
// SWD: Platine #0 (GPIO18/19) ist der simulierte GD32, an #1 (GPIO21/22) haengt nichts
#include "../../swdflash/swd_sim.h"
static void pmode(int p,int m){ if(p==18) swdsim_dir(m==OUTPUT); }
static void pwrite(int p,int v){ if(p==19) swdsim_clk(v); else if(p==18) swdsim_out(v); }
static int  pread(int p){ if(p==18) return swdsim_in(); if(p==21) return 1; return -1; }
void (*g_pin_mode_hook)(int,int)=pmode; void (*g_pin_write_hook)(int,int)=pwrite; int (*g_pin_read_hook)(int)=pread;
#include "../esp32-controller.ino"
int lastSpeed[2]={0,0}; int lastState[2]={0,0}; int frames=0, bad=0;
void decode(){auto&v=Serial2.tx; for(size_t i=0;i+8<=v.size();i+=8){ if(v[i]!='/'||v[i+1]!=0){bad++;continue;}
  uint16_t c=v[i+6]|(v[i+7]<<8); if(c!=crc16(&v[i],6)){bad++;continue;} int sl=v[i+2]; int16_t s=v[i+3]|(v[i+4]<<8); lastSpeed[sl]=s; lastState[sl]=v[i+5]; frames++;} v.clear();}
void run(int ms){for(int t=0;t<ms;t++){g_ms++; loop(); decode();}}
void press(){server.call(HTTP_POST,"/api/arm"); run(200);}   // Fahrfreigabe umschalten (Handy-Seite)
void reply(int16_t spd){uint8_t f[15]={0xCD,0xAB,0,(uint8_t)spd,(uint8_t)(spd>>8),0x1C,0x0C,10,0,1,0,0,0};uint16_t c=crc16(f,13);f[13]=c;f[14]=c>>8;for(auto b:f)Serial2.rx.push_back(b);}
int fails=0; void chk(bool c,const char*m){printf("%s %s\n",c?"ok:  ":"FAIL:",m); if(!c)fails++;}
int main(){ for(int i=0;i<64;i++)g_pins[i]=HIGH; g_imu_pitch=3.0f;  // Sensor 3 Grad schief eingebaut
 Serial.quiet=true; setup();
 chk(WiFi.ssid=="Bobbycar" && WiFi.pass=="bobby-A1B2C3","WLAN Bobbycar mit Start-Passwort aus Chip-Nummer");
 run(400); chk(g_lastHz==3136 && g_beepEdges==3 && g_wr[PIN_BUZZER]==LOW,"Start: aufsteigende Melodie (3 Toene), danach ruhig");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0&&lastSpeed[1]==0,"Start mit Vollgas: gesperrt");
 g_mv=418; run(1000); g_mv=2100; run(3000); chk(lastSpeed[0]==0&&!armed,"ohne Freigabe: Motoren 0 trotz Gas, Zustand GESPERRT");
 g_mv=418; run(1500); int e0=g_beepEdges; press(); run(400); chk(armed && g_beepEdges-e0==2,"Freigabe im Leerlauf: scharf, Doppelton");
 run(1000); chk(g_beepEdges-e0==2 && g_wr[PIN_BUZZER]==LOW,"danach Summer wieder ruhig");
 g_mv=2100; run(3000); chk(lastSpeed[0]==750&&lastSpeed[1]==-750,"Stufe 2: #0=+750, #1=-750 (umgekehrt)");
 g_pins[PIN_GEAR_HIGH]=LOW; run(2000); chk(lastSpeed[0]==1000,"Stufe 3: 1000");
 g_mv=0; run(40); chk(lastSpeed[0]==0,"Gaskabel ab: sofort 0");
 g_mv=2100; run(2000); chk(lastSpeed[0]==0,"Kabel wieder dran, Gas gedrueckt: bleibt 0");
 g_mv=418; run(1500); chk(!armed,"Gaskabel ab: Freigabe-Freigabe zurueckgenommen"); press(); chk(armed,"nach Fehler mit Freigabe wieder scharf"); g_pins[PIN_REVERSE]=LOW; reply(250); run(100); g_mv=2100; for(int i=0;i<40;i++){reply(250);run(25);}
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
 server.call(HTTP_POST,"/api/settings",{{"gear3","99999"},{"deadzone","-5"},{"whTarget","900"},{"whKp","5000"},{"rampUp","0"}});
 chk(S.gear[2]==65535 && S.deadzone==0 && S.whTarget==900 && S.whKp==5000 && S.rampUp==0,"keine Wertegrenzen: nur der Typbereich (uint16) gilt");
 server.call(HTTP_POST,"/api/settings",{{"deadzone","5000"}}); chk(S.deadzone==999,"Totzone nur gegen Division durch null begrenzt");
 server.call(HTTP_POST,"/api/settings",{{"gear3","1000"},{"deadzone","0"},{"whTarget","150"},{"whKp","60"},{"rampUp","1500"}}); chk(S.gear[2]==1000 && S.deadzone==0,"Werte wieder zurueck (fuer die weiteren Tests)");
 // Freigabe aus waehrend der Fahrt: weich auslaufen, danach Einrasten verhindern
 g_mv=2100; for(int i=0;i<120;i++){reply(300);run(25);} chk(lastSpeed[0]>0,"Fahrt vor Freigabe-Aus");
 e0=g_beepEdges; server.call(HTTP_POST,"/api/arm",{{"on","0"}}); run(162); chk(!armed && lastSpeed[0]>=0 && lastSpeed[0]<400,"Freigabe aus: Motoren laufen aus");
 run(1500); chk(lastSpeed[0]==0 && lastSpeed[1]==0,"danach 0 trotz Gas"); chk(g_beepEdges-e0==1,"Freigabe aus: ein Ton");
 e0=g_beepEdges; press(); run(400); chk(!armed && g_beepEdges-e0==3,"Freigabe mit Gas gedrueckt: abgelehnt, 3 Toene");
 { std::string ra=server.call(HTTP_POST,"/api/arm",{{"on","1"}}); chk(ra.find("\"ok\":false")!=std::string::npos && ra.find("abgelehnt")!=std::string::npos && !armed,"Scharf schalten mit Gas: API meldet abgelehnt"); }
 g_mv=418; run(1500); press(); chk(armed,"im Leerlauf wieder scharf");
 // Freilauf statt Bremsen (keine Rueckspeisung): Gas los oder gesperrt -> sofort 0 + Disable-Bit
 g_mv=2100; run(3000); chk(lastSpeed[0]>0 && !(lastState[0]&64) && !(lastState[1]&64),"Fahrt: Platinen freigegeben (Disable-Bit aus)");
 g_mv=418; run(1500); chk(lastSpeed[0]==0 && lastSpeed[1]==0 && (lastState[0]&64) && (lastState[1]&64),"Gas losgelassen: Sollwert 0 und Freilauf (Disable-Bit), kein Nullsollwert-Bremsen");
 g_mv=2100; run(100); chk(lastSpeed[0]>0 && lastSpeed[0]<300 && !(lastState[0]&64),"Gas wieder gedrueckt: Disable-Bit weg, Anfahren beginnt bei 0 mit Rampe");
 server.call(HTTP_POST,"/api/arm",{{"on","0"}}); run(60); chk(!armed && lastSpeed[0]==0 && (lastState[0]&64),"Sperren waehrend der Fahrt: sofort 0 und Freilauf");
 g_mv=418; run(1500); press(); chk(armed,"wieder scharf");
 run(100); chk((lastState[0]&64)!=0 && lastSpeed[0]==0,"scharf im Leerlauf: Freilauf bis Gas kommt");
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
 // Wheelie-Kontrolle
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);}
 if(!armed) press();   // Fahrfreigabe per Freigabe (nach Kalibrieren gesperrt)
 chk(!S.whOn && wst.status==WH_OFF,"Wheelie-Kontrolle ab Werk aus");
 st=server.call(HTTP_GET,"/api/status"); chk(st.find("\"wh\":{\"st\":\"AUS\",\"imu\":true")!=std::string::npos,"Status zeigt Wheelie AUS, Sensor ok");
 g_imu_pitch=3.0f; for(int i=0;i<200;i++){reply(0);run(25);}
 r=server.call(HTTP_POST,"/api/level"); chk(r.find("true")!=std::string::npos && S.whOffset>=280 && S.whOffset<=320,"Waagerecht gespeichert (Sensor 3 Grad schief)");
 server.call(HTTP_POST,"/api/settings",{{"whOn","1"},{"whStart","50"},{"whFull","150"}}); for(int i=0;i<40;i++){reply(0);run(25);}
 chk(S.whOn && !pendingApply && wst.status==WH_READY,"eingeschaltet und im Stillstand uebernommen");
 g_mv=2100; for(int i=0;i<160;i++){reply(300);run(25);} chk(lastSpeed[0]==1000,"eben: volle Leistung");
 g_imu_rate=40; for(int i=0;i<10;i++){g_imu_pitch+=1.0f;reply(300);run(25);}   // Front hebt auf 13 Grad (10 Grad ueber Nullpunkt)
 chk(lastSpeed[0]<300 && lastSpeed[1]==-lastSpeed[0],"Front hoch: Leistung auf beiden Motoren reduziert");
 st=server.call(HTTP_GET,"/api/status"); chk(st.find("GREIFT")!=std::string::npos,"Status zeigt GREIFT");
 g_imu_rate=-40; for(int i=0;i<10;i++){g_imu_pitch-=1.0f;reply(300);run(25);} g_imu_rate=0; for(int i=0;i<60;i++){reply(300);run(25);}
 chk(lastSpeed[0]==1000,"Front unten: wieder volle Leistung");
 r=server.call(HTTP_POST,"/api/level"); chk(r.find("Stillstand")!=std::string::npos,"Waagerecht setzen waehrend der Fahrt abgelehnt");
 g_imu_present=false; for(int i=0;i<80;i++){reply(300);run(25);} chk(lastSpeed[0]==400,"Sensor abgezogen: auf 40 % begrenzt");
 g_imu_present=true; for(int i=0;i<120;i++){reply(300);run(25);} chk(lastSpeed[0]==1000,"Sensor wieder dran: automatisch gefunden");
 g_imu_pitch=80; for(int i=0;i<200;i++){reply(300);run(25);} chk(lastSpeed[0]==0,"umgekippt: 0");
 g_imu_pitch=3; g_mv=418; for(int i=0;i<400;i++){reply(0);run(25);}
 server.call(HTTP_POST,"/api/settings",{{"whOn","0"}}); for(int i=0;i<40;i++){reply(0);run(25);}
 chk(wst.status==WH_OFF,"wieder ausgeschaltet");
 // Update von Version 1: alte Einstellungen bleiben
 { SettingsV1 o; memset(&o,0,sizeof o); o.version=1; o.gear[0]=111; o.gear[1]=222; o.gear[2]=333; o.reverse=444; o.rampUp=1500; o.rampDown=800;
   o.deadzone=60; o.idleRaw=520; o.fullRaw=2600; o.invRight=1; strcpy(o.wifiPass,"DUMMY-testwert");
   Preferences::store["cfg"].assign((uint8_t*)&o,(uint8_t*)&o+sizeof o); loadSettings();
   chk(S.version==3 && S.gear[2]==333 && S.deadzone==60 && strcmp(S.wifiPass,"DUMMY-testwert")==0 && S.whOn==0 && S.whFull==120,"Einstellungen von Version 1 uebernommen"); }
 // Update von Version 2: Wheelie-Einstellungen bleiben, Halten ab Werk aus
 { SettingsV2 o; memset(&o,0,sizeof o); o.version=2; o.gear[0]=500; o.gear[1]=750; o.gear[2]=900; o.reverse=500; o.rampUp=1500; o.rampDown=800;
   o.deadzone=50; o.idleRaw=520; o.fullRaw=2600; o.invRight=1; o.whOn=1; o.whAxis=2; o.whStart=50; o.whFull=140; o.whRecover=900; o.whOffset=-250;
   Preferences::store["cfg"].assign((uint8_t*)&o,(uint8_t*)&o+sizeof o); loadSettings();
   chk(S.version==3 && S.gear[2]==900 && S.whOn==1 && S.whAxis==2 && S.whFull==140 && S.whOffset==-250 && S.whMode==0 && S.whTarget==150 && S.whKp==60,
       "Einstellungen von Version 2 uebernommen, Halten ab Werk aus"); }
 // Modus Halten
 server.call(HTTP_POST,"/api/defaults"); g_imu_pitch=3; g_imu_rate=0; g_mv=418; for(int i=0;i<200;i++){reply(0);run(25);}
 server.call(HTTP_POST,"/api/settings",{{"whAxis","0"}}); for(int i=0;i<200;i++){reply(0);run(25);} server.call(HTTP_POST,"/api/level");
 server.call(HTTP_POST,"/api/settings",{{"whOn","1"},{"whAxis","0"},{"whMode","1"},{"whTarget","200"},{"whKp","9999"}}); for(int i=0;i<40;i++){reply(0);run(25);}
 chk(S.whMode==1 && S.whTarget==200 && S.whKp==9999 && wcfg.mode==WH_MODE_HOLD && wcfg.target_deg==20.0f,"Modus Halten eingestellt (P 9999 unveraendert uebernommen)");
 server.call(HTTP_POST,"/api/settings",{{"whKp","60"}}); for(int i=0;i<40;i++){reply(0);run(25);}
 g_mv=2100; for(int i=0;i<160;i++){reply(300);run(25);} chk(lastSpeed[0]==1000,"Halten, Front unten: volle Leistung (Fahrer zieht hoch)");
 g_imu_rate=60; for(int i=0;i<10;i++){g_imu_pitch+=1.5f;reply(300);run(25);} g_imu_rate=0; for(int i=0;i<4;i++){reply(300);run(25);}
 int low=lastSpeed[0]; st=server.call(HTTP_GET,"/api/status");
 chk(st.find("HAELT")!=std::string::npos && low>0 && low<=1000,"Front bei 15 Grad (5 unter Ziel): Status HAELT, regelt");
 g_imu_rate=60; for(int i=0;i<4;i++){g_imu_pitch+=2.5f;reply(300);run(25);} g_imu_rate=0; for(int i=0;i<4;i++){reply(300);run(25);}
 chk(lastSpeed[0]<low,"Front ueber Ziel (25 Grad): weniger Leistung");
 g_mv=1260; for(int i=0;i<40;i++){reply(300);run(25);} chk(lastSpeed[0]<=550,"halbes Gas: nie mehr als das Gas");
 g_mv=418; g_imu_rate=-40; for(int i=0;i<24;i++){g_imu_pitch-=1.0f;reply(300);run(25);} g_imu_rate=0; for(int i=0;i<200;i++){reply(0);run(25);}
 chk(lastSpeed[0]==0,"Gas los: 0");
 server.call(HTTP_POST,"/api/defaults"); for(int i=0;i<40;i++){reply(0);run(25);} chk(S.whMode==0 && S.whOn==0,"Werkseinstellungen: Halten aus");
 // Platinen flashen
 tgt_init(); g_mv=418; g_imu_present=true; for(int i=0;i<200;i++){reply(0);run(25);}
 r=server.call(HTTP_POST,"/api/flashprobe",{{"board","0"}}); chk(r.find("\"ok\":true")!=std::string::npos && r.find("410")!=std::string::npos,"Verbindung testen #0: Chip erkannt");
 chk(T.dhcsr==0 && T.resets==0,"Verbindung testen: Platine laeuft weiter");
 r=server.call(HTTP_POST,"/api/flashprobe",{{"board","1"}}); chk(r.find("keine Antwort")!=std::string::npos,"Verbindung testen #1 ohne Kabel: keine Antwort");
 std::vector<uint8_t> fw(20000); for(size_t i=0;i<fw.size();i++) fw[i]=(uint8_t)(i*7+3);
 fw[0]=0;fw[1]=0x10;fw[2]=0;fw[3]=0x20; fw[4]=0xC1;fw[5]=0;fw[6]=0;fw[7]=0x08;
 g_mv=2100; for(int i=0;i<160;i++){reply(300);run(25);}
 r=server.callUpload("/api/flash",{{"board","0"}},fw); chk(r.find("Stillstand")!=std::string::npos && !flashActive && !flashBuf,"Flashen waehrend der Fahrt abgelehnt");
 g_mv=418; for(int i=0;i<200;i++){reply(0);run(25);}
 std::vector<uint8_t> junk(5000,'x'); r=server.callUpload("/api/flash",{{"board","0"}},junk);
 chk(r.find("keine gueltige")!=std::string::npos && !flashBuf,"falsche Datei abgelehnt, Speicher frei");
 std::vector<uint8_t> big(70000,0); memcpy(big.data(),fw.data(),8); r=server.callUpload("/api/flash",{{"board","0"}},big);
 chk(r.find("zu gross")!=std::string::npos && !flashBuf,"Datei > 64 KB abgelehnt");
 r=server.callUpload("/api/flash",{{"board","0"}},fw); chk(r.find("gestartet")!=std::string::npos && flashActive,"Flashen #0 gestartet");
 st=server.call(HTTP_GET,"/api/status"); chk(st.find("\"mode\":\"FLASHEN\"")!=std::string::npos && st.find("\"fl\":{\"st\":")!=std::string::npos,"Status zeigt FLASHEN");
 g_mv=2100; int maxOut=0, loops=0; while(flashActive && loops<20000){reply(0);run(5);loops++; maxOut=std::max(maxOut,(int)std::abs(lastSpeed[0]));}
 chk(!flashActive && fjob.state==FJ_DONE,"Flashen fertig");
 chk(g_lastHz==2093 || g_lastHz==2637 || g_lastHz==3136 || g_lastHz==4186,"Fertig-Fanfare laeuft"); run(800); chk(g_lastHz==4186 && g_wr[PIN_BUZZER]==LOW,"Fertig-Fanfare zu Ende (hoechster Ton), danach ruhig");
 chk(maxOut==0,"waehrend des Flashens: Motoren 0 trotz Vollgas");
 chk(memcmp(T.flash,fw.data(),fw.size())==0 && T.resets==1,"Firmware Byte fuer Byte auf der Platine, Platine neu gestartet");
 st=server.call(HTTP_GET,"/api/status"); chk(st.find("\"st\":\"FERTIG\",\"active\":false,\"pct\":100")!=std::string::npos,"Status: FERTIG 100 %");
 chk(!flashBuf,"Upload-Speicher freigegeben");
 for(int i=0;i<100;i++){reply(0);run(25);} chk(lastSpeed[0]==0,"nach dem Flashen mit gedruecktem Gas: gesperrt bis Gas los");
 g_mv=418; for(int i=0;i<80;i++){reply(0);run(25);} chk(!armed,"nach dem Flashen: gesperrt bis Freigabe"); press(); g_mv=2100; for(int i=0;i<200;i++){reply(0);run(25);} chk(lastSpeed[0]>0,"Gas los, Freigabe, wieder Gas: faehrt wieder");
 g_mv=418; for(int i=0;i<200;i++){reply(0);run(25);}
 r=server.callUpload("/api/flash",{{"board","1"}},fw); for(int i=0;i<200 && flashActive;i++){reply(0);run(25);}
 st=server.call(HTTP_GET,"/api/status"); chk(st.find("\"st\":\"FEHLER\"")!=std::string::npos && st.find("keine Antwort")!=std::string::npos,"Flashen #1 ohne Kabel: FEHLER keine Antwort");
 run(1000); chk(g_lastHz==1047 && g_wr[PIN_BUZZER]==LOW,"Fehlschlag: tiefer abwaerts-Ton");
 chk(bad==0&&frames>100,"alle Frames gueltig (CRC)");
 std::string page=server.call(HTTP_GET,"/"); f=fopen("/tmp/page.html","w");fputs(page.c_str(),f);fclose(f);
 printf("Frames %d, Fehler %d\n%s\n",frames,bad,fails?"FEHLGESCHLAGEN":"ALLE TESTS BESTANDEN"); return fails;}
