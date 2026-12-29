#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_ST7735.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <NimBLEDevice.h>
#include "control.h"
#include "climate_bus.h"
#include "adx.h"
#include "message.h"

Controller a;
climate::Monitor environment;
NimBLECharacteristic *climateValue;
Adafruit_ST7735 lcd(2,8,-1);
constexpr int mutePin=9,servicePin=20,failurePin=21;
uint32_t startTime,lastTick,shown;
float amps[4],volts[4];
int mode;
WiFiUDP udp;
NimBLECharacteristic *value,*voltageValue;
File logFile;
Preferences nv;
struct History {
  uint64_t seconds[4]={},cycles=0,starts=0;
  int type=-1,limit=0;
  float target=0,v[4]={};
} history;
uint32_t counted,checkpoint;
bool persist(){
  return nv.putBytes("history",&history,sizeof history)==sizeof history;
}
void account(){
  uint32_t now=millis();
  uint32_t seconds=(now-counted)/1000;
  counted+=seconds*1000;
  for(int c=0;c<a.n;c++)history.seconds[c]+=seconds;
}
void maintenance(){
  static char line[32];
  static unsigned len=0;
  if(!Serial.available())return;
  int ch=Serial.read();
  if(ch=='\r')return;
  if(ch!='\n'){
    if(len<31)line[len++]=ch;
    return;
  }
  line[len]=0;len=0;
  if(!strcmp(line,"STATUS")){
    Serial.printf("cycles=%llu starts=%llu hours=",history.cycles,history.starts);
    for(auto x:history.seconds)Serial.printf(" %.4f",x/3600.);
    Serial.println();
  }else if(!strcmp(line,"CLIMATE")){
    Serial.print("CLIMATE=");
    for (auto reading : environment.readings.data) Serial.printf(" %d", reading);
    Serial.println();
  }else if(!strcmp(line,"VOLTS")){
    Serial.printf("ADC_V=%.6f %.6f %.6f %.6f\n",volts[0],volts[1],volts[2],volts[3]);
  }else if(!strcmp(line,"CAL NEXT") ||
           (strlen(line)==7 && !strncmp(line,"RESET ",6) && line[6]>='1' && line[6]<='4')){
    if(line[0]=='R')history.seconds[line[6]-'1']=0;
    history.type=-1;
    Serial.println(persist()?"OK":"ERROR");
  }else Serial.println("ERROR");
}
void signals(){
  digitalWrite(mutePin,a.state!=Run);
  digitalWrite(servicePin,a.opened && a.state!=Fault && a.state!=Run);
  digitalWrite(failurePin,a.state==Fault);
}
bool sendWord(int addr,int reg,uint16_t x){
  Wire.beginTransmission(addr);
  Wire.write(reg);Wire.write(x>>8);Wire.write(x&255);
  return Wire.endTransmission()==0;
}
bool output(){
  for(int c=0;c<4;c++){
    int code=lroundf((70+a.v[c])*4095/65);
    if(!sendWord(0x4c,(c==3?32:0)+2*c,code<<4))return false;
  }
  return true;
}
#include "monitor.h"
bool savePass();
void stopNow(){
  bool running=counted!=0;
  a.fail();signals();output();
  if(running){account();persist();}
  if(logFile){savePass();logFile.close();}
  lcd.fillScreen(ST77XX_RED);
  lcd.drawBitmap(0,30,message,128,100,ST77XX_WHITE);
}
void setup(){
  pinMode(mutePin,OUTPUT);pinMode(servicePin,OUTPUT);pinMode(failurePin,OUTPUT);
  signals();Serial.begin(115200);
  Wire.begin(5,6,400000);Wire.setTimeOut(6);
  bool ok=output();
  pinMode(adc::cs,OUTPUT);digitalWrite(adc::cs,HIGH);pinMode(adc::ready,INPUT);
  SPI.begin(7,1,10,2);lcd.initR(INITR_BLACKTAB);
  lcd.fillScreen(0);lcd.setTextWrap(false);
  int x,y;
  if(!ok||!adc::init(mode,x,y)||!LittleFS.begin(false))return stopNow();
  a.n=mode==1?2:4;a.limit=limits[3*x+y];

  int mv=0;for(int j=0;j<32;j++)mv+=analogReadMilliVolts(0);
  a.target=5+(a.limit-5)*fminf(1,mv/(32.f*2200));
  if(!nv.begin("tube",false))return stopNow();
  if(nv.isKey("history") && nv.getBytes("history",&history,sizeof history)!=sizeof history)return stopNow();
  if(!nv.getBool("adx3228",false)){
    // Keep lifetime counters but never reuse biases from a different sensor.
    history.type=-1;
    if(!persist() || !nv.putBool("adx3228",true))return stopNow();
  }
  a.resume=history.type==mode && history.limit==a.limit && fabsf(history.target-a.target)<=.2f;
  for(int c=0;c<a.n;c++){
    float u=history.v[c];
    if(!(u>=-70 && u<=-5))a.resume=false;
    a.dest[c]=u;
  }
  char key[20];snprintf(key,sizeof key,"%08lx%08lx",(long)esp_random(),(long)esp_random());
  WiFi.softAP("TubeBias",key);
  Serial.printf("AP TubeBias %s\n",key);
  udp.begin(4210);
  NimBLEDevice::init("TubeBias");
  auto server=NimBLEDevice::createServer();
  auto svc=server->createService("ac474800-6852-4171-8b9c-0872f90b0001");
  value=svc->createCharacteristic("ac474800-6852-4171-8b9c-0872f90b0002",NIMBLE_PROPERTY::READ|NIMBLE_PROPERTY::NOTIFY);
  voltageValue=svc->createCharacteristic("ac474800-6852-4171-8b9c-0872f90b0003",NIMBLE_PROPERTY::READ|NIMBLE_PROPERTY::NOTIFY);
  climateValue = svc->createCharacteristic("ac474800-6852-4171-8b9c-0872f90b0004",
                                            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  svc->start();server->advertiseOnDisconnect(true);NimBLEDevice::startAdvertising();
  startTime=millis();
}


bool savePass(){
  uint32_t meta[]={2,(uint32_t)mode,(uint32_t)a.limit,(uint32_t)a.pass,(uint32_t)a.state};
  bool ok=logFile.write((uint8_t*)meta,sizeof meta)==sizeof meta &&
    logFile.write((uint8_t*)&a.target,4)==4 &&
    logFile.write((uint8_t*)&a.data,sizeof a.data)==sizeof a.data &&
    logFile.write((uint8_t*)environment.readings.data, sizeof environment.readings.data)
      == sizeof environment.readings.data;
  logFile.flush();
  return ok&&!logFile.getWriteError();
}
int px(float u){return 2+roundf((70+u)*123/65);}
int py(int j){return 81-levels[j]*.78f;}
void graph(){
  lcd.drawFastVLine(1,1,81,0x8410);
  lcd.drawFastHLine(1,82,126,0x8410);
  for(int c=0;c<a.n;c++){
    int k=a.data.count[c]-1;
    auto u=a.data.u[c];
    int x=px(u[0]),y=py(0);
    for(int s=0;s<=60;s+=3)
      lcd.drawPixel(x+(px(u[k])-x)*s/60,y+(py(k)-y)*s/60,ST77XX_WHITE);
    uint16_t colors[]={0x07ff,0xffe0,0xf81f,0x07e0};
    for(int j=1;j<=k;j++)
      lcd.drawLine(px(u[j-1]),py(j-1),px(u[j]),py(j),colors[c]);
  }
}
void reportClimate(uint32_t t) {
  const char *labels[] = {"AIR", "RH", "DEW", "TR", "L", "R"};
  int field = (t / 2000) % 6;
  auto &values = environment.readings.data;
  lcd.setCursor(31,84);
  lcd.setTextColor(0xA69F,0);
  if (values[field] == climate::missing) {
    lcd.printf("%-3s   --  ", labels[field]);
  } else {
    lcd.printf("%-3s %5.1f%c", labels[field], values[field] / 100.f,
               field == climate::Humidity ? '%' : 'C');
  }

  auto bytes = reinterpret_cast<uint8_t*>(values);
  climateValue->setValue(bytes, sizeof values);
  climateValue->notify();
  udp.beginPacket(IPAddress(192,168,4,255),4212);
  udp.write(bytes, sizeof values);
  udp.endPacket();
}

void report(uint32_t t){
  const char *names[]={"WARM","SCAN","SET","TRIM","BACK","RUN","FAULT","LOAD","SAFE"};
  lcd.setTextSize(1);lcd.setTextColor(0xffff,0);
  lcd.setCursor(0,84);lcd.printf("-70V              -5V");
  reportClimate(t);
  lcd.setTextColor(0xffff,0);
  lcd.setCursor(0,95);lcd.printf("%-5s %3lus %5.1fmA  ",names[a.state],(unsigned long)(t/1000),a.target);
  lcd.setCursor(0,105);lcd.print("N  U1V   UwV  NL%  mA");
  uint16_t colors[]={0x07ff,0xffe0,0xf81f,0x07e0};
  int16_t packet[10]={(int16_t)a.state,(int16_t)roundf(a.target*100)};
  for(int c=0;c<a.n;c++){
    lcd.setTextColor(colors[c],0);lcd.setCursor(0,116+c*11);
    lcd.printf("%d%5.1f%6.1f%4.1f%5.1f",c+1,a.data.count[c]?a.data.u[c][0]:NAN,
      a.data.work[c]?a.data.work[c]:NAN,a.data.error(c),amps[c]);
    packet[2+c]=roundf(amps[c]*100);packet[6+c]=roundf(a.v[c]*100);
  }
  voltageValue->setValue((uint8_t*)volts,sizeof volts);voltageValue->notify();
  udp.beginPacket(IPAddress(192,168,4,255),4211);
  udp.write((uint8_t*)volts,sizeof volts);udp.endPacket();
  value->setValue((uint8_t*)packet,sizeof packet);value->notify();
  udp.beginPacket(IPAddress(192,168,4,255),4210);
  udp.write((uint8_t*)packet,sizeof packet);udp.endPacket();
}
void loop(){
  if(a.state==Run){account();maintenance();}
  if(a.state==Fault){delay(100);return;}
  uint32_t t=millis()-startTime;
  if(t-lastTick<20){delay(1);return;}
  if(!adc::measure())return stopNow();
  if(t-lastTick>1000)return stopNow();
  Phase old=a.state;
  a.tick(t,fminf(.025,(t-lastTick)*.001f),amps);
  lastTick=t;
  if(a.state==Fault||!output())return stopNow();
  if(a.state!=Run)signals();
  if(old!=Scan && a.state==Scan){
    if(!logFile){
      if(LittleFS.exists("/passes.bin") && !LittleFS.rename("/passes.bin","/previous.bin"))return stopNow();
      logFile=LittleFS.open("/passes.bin","w");
      if(!logFile)return stopNow();
    }
    history.cycles++;history.type=-1;
    if(!persist())return stopNow();
  }
  if(old==Scan && a.state==Position)graph();
  if(old!=a.state && (a.state==Return||a.state==Run)){
    if(!a.resume && !savePass())return stopNow();
    if(a.state==Run){
      if(!a.resume){
        history.type=mode;history.limit=a.limit;history.target=a.target;
        for(int c=0;c<4;c++)history.v[c]=a.v[c];
      }
      history.starts++;
      if(!persist())return stopNow();
      counted=checkpoint=millis();
    }
  }
  if(a.state==Run && millis()-checkpoint>=60000){
    if(!persist())return stopNow();
    checkpoint=millis();
  }
  signals();
  environment.poll(millis());
  if(t-shown>=500){report(t);shown=t;}
}
