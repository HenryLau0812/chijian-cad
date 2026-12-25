// Reference firmware: ESP32-C3 + LIS3DH, Arduino-ESP32 3.x.
// No laser activation commands. Serial MM <integer> is explicitly simulated.
// Real measurement driver must call recordMeasurement(mm, false) after verified vendor decoding.
#include <Arduino.h>
#include <Wire.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include "l1_protocol.h"
using namespace L1;
constexpr int SDA_PIN=4,SCL_PIN=5;
constexpr uint8_t ACCEL=0x18; // verify SA0 strap (0x19 alternate).
constexpr char LOG_PATH[]="/l1.bin";
BLECharacteristic *recordChar=nullptr;
Preferences prefs;
uint32_t unitId=0,recordCount=0;
bool flashOK=false,appendOK=false,sensorOK=false,calibrated=false;
float zeroDeg=0;
volatile bool connected=false,syncRequested=false,restartAdvertising=false;
bool syncActive=false;
uint32_t syncIndex=0,syncEnd=0,nextSend=0;

bool regWrite(uint8_t reg,uint8_t v){Wire.beginTransmission(ACCEL);Wire.write(reg);Wire.write(v);return Wire.endTransmission()==0;}
bool regRead(uint8_t reg,uint8_t* b,size_t n){Wire.beginTransmission(ACCEL);Wire.write(reg);if(Wire.endTransmission(false)!=0)return false;if(Wire.requestFrom(ACCEL,n)!=n)return false;while(n--)*b++=Wire.read();return true;}
bool accelBegin(){uint8_t who=0;return regRead(0x0f,&who,1)&&who==0x33&&regWrite(0x20,0x47)&&regWrite(0x23,0x88);}// 50 Hz XYZ, BDU, high-res ±2g
bool readAngles(double &pitch){
  if(!sensorOK)return false;
  double sx=0,sy=0,sz=0,minP=100,maxP=-100;
  for(int i=0;i<12;i++){
    uint8_t b[6];if(!regRead(0x28|0x80,b,6))return false;
    double x=get16(b)/16.0/1000,y=get16(b+2)/16.0/1000,z=get16(b+4)/16.0/1000;
    double g=sqrt(x*x+y*y+z*z);if(g<0.94||g>1.06)return false;
    double p=pitchDegrees(x,y,z);if(p<minP)minP=p;if(p>maxP)maxP=p;
    sx+=x;sy+=y;sz+=z;delay(22);
  }
  if(maxP-minP>0.8)return false;
  pitch=pitchDegrees(sx,sy,sz);return true;
}
bool readDisk(File &f,uint8_t* b){
  return f.read(b,DISK_SIZE)==DISK_SIZE && get32(b+FRAME_SIZE)==crc32(b,FRAME_SIZE)&&validate(b,FRAME_SIZE);
}
void recoverJournal(){
  flashOK=LittleFS.begin(false); // NEVER silently format a damaged filesystem
  if(!flashOK){Serial.println("ERROR: LittleFS mount failed; backup/initialize manually.");return;}
  if(!LittleFS.exists(LOG_PATH)){File f=LittleFS.open(LOG_PATH,FILE_WRITE);if(!f)return;f.close();}
  File f=LittleFS.open(LOG_PATH,FILE_READ);if(!f)return;
  uint8_t b[DISK_SIZE];auto size=f.size();
  while(f.available()&&recordCount<MAX_RECORDS){
    if(!readDisk(f,b)||get32(b+2)!=unitId||get32(b+6)!=recordCount+1||(b[1]&HISTORY))break;
    recordCount++;
  }
  appendOK=(size==recordCount*DISK_SIZE && recordCount<MAX_RECORDS);
  f.close();
  if(!appendOK)Serial.println("WARNING: Journal full or damaged tail. Valid prefix remains available; append disabled.");
}
bool appendRecord(uint8_t* b){
  if(!flashOK||!appendOK||recordCount>=MAX_RECORDS)return false;
  put32(b+FRAME_SIZE,crc32(b,FRAME_SIZE));
  File f=LittleFS.open(LOG_PATH,FILE_APPEND);if(!f){appendOK=false;return false;}
  bool ok=f.write(b,DISK_SIZE)==DISK_SIZE;f.flush();f.close();
  File verify=LittleFS.open(LOG_PATH,FILE_READ);uint8_t check[DISK_SIZE];
  ok=ok&&verify&&verify.size()==(recordCount+1)*DISK_SIZE&&verify.seek(recordCount*DISK_SIZE)&&readDisk(verify,check)&&memcmp(b,check,DISK_SIZE)==0;
  if(verify)verify.close();
  if(!ok){appendOK=false;return false;}
  ++recordCount;if(recordCount>=MAX_RECORDS)appendOK=false;return true;
}
void notifyRecord(uint8_t* b){if(connected&&recordChar){recordChar->setValue(b,FRAME_SIZE);recordChar->notify();}}
void recordMeasurement(uint32_t mm,bool simulated){
  double a=0;bool good=calibrated&&readAngles(a);a-=zeroDeg;
  uint8_t b[DISK_SIZE];
  if(!encode(b,unitId,recordCount+1,mm,a,good,simulated)){Serial.println("ERROR: invalid distance or journal full");return;}
  if(!appendRecord(b)){Serial.println("ERROR: data NOT saved; export/repair storage before further measurements");return;}
  Serial.printf("%s id=%lu slope=%lu mm tilt=",simulated?"SIM":"REAL",(unsigned long)recordCount,(unsigned long)mm);
  if(b[1]&VALID_TILT)Serial.printf("%.2f horizontal=%lu mm height=%ld mm\n",get16(b+14)/100.0,(unsigned long)get32(b+16),(long)height(mm,get16(b+14)));
  else Serial.println("INVALID (motion/sensor/not calibrated)");
  notifyRecord(b); // only after persistent write has been checked
}
class ServerEvents:public BLEServerCallbacks{
  void onConnect(BLEServer*)override{connected=true;}
  void onDisconnect(BLEServer*)override{connected=false;restartAdvertising=true;}
};
class ControlEvents:public BLECharacteristicCallbacks{
  void onWrite(BLECharacteristic* c)override{auto value=c->getValue();if(value.length()==1&&uint8_t(value[0])==SYNC)syncRequested=true;}
};
void setupBLE(){
  char name[32];snprintf(name,sizeof(name),"ChiJian-L1-%08lX",(unsigned long)unitId);
  BLEDevice::init(name);auto server=BLEDevice::createServer();server->setCallbacks(new ServerEvents());
  auto service=server->createService(SERVICE);
  recordChar=service->createCharacteristic(RECORD,BLECharacteristic::PROPERTY_NOTIFY);recordChar->addDescriptor(new BLE2902());
  auto cmd=service->createCharacteristic(CONTROL,BLECharacteristic::PROPERTY_WRITE);cmd->setCallbacks(new ControlEvents());
  service->start();auto adv=BLEDevice::getAdvertising();adv->addServiceUUID(SERVICE);adv->setScanResponse(true);adv->start();
}
void serviceHistory(){
  if(!connected){syncActive=false;syncRequested=false;return;}
  if(syncRequested){syncRequested=false;syncIndex=0;syncEnd=recordCount;nextSend=0;syncActive=true;}
  if(!syncActive || (int32_t)(millis()-nextSend)<0)return;
  nextSend=millis()+45; // paced best-effort notify; CAD detects gaps, retry does not erase
  if(syncIndex>=syncEnd){uint8_t end[10]={END_MAGIC,0};put32(end+2,unitId);put32(end+6,syncEnd);recordChar->setValue(end,sizeof(end));recordChar->notify();syncActive=false;return;}
  File f=LittleFS.open(LOG_PATH,FILE_READ);uint8_t b[DISK_SIZE];
  if(!f||!f.seek(syncIndex*DISK_SIZE)||!readDisk(f,b)||get32(b+2)!=unitId||get32(b+6)!=syncIndex+1){syncActive=false;Serial.println("ERROR: history read failed");return;}
  f.close();b[1]|=HISTORY;notifyRecord(b);syncIndex++;
}
void setup(){
  Serial.begin(115200);Wire.begin(SDA_PIN,SCL_PIN,100000);
  sensorOK=accelBegin();
  uint64_t mac=ESP.getEfuseMac();unitId=crc32(reinterpret_cast<const uint8_t*>(&mac),sizeof(mac));if(!unitId)unitId=1;
  prefs.begin("l1-cal",false);zeroDeg=prefs.getFloat("zero",0);calibrated=prefs.getBool("valid",false)&&isfinite(zeroDeg)&&fabs(zeroDeg)<=15;
  recoverJournal();setupBLE();
  Serial.printf("L1 prototype: %lu saved; sensor=%d. CAL on level reference; ANGLE; MM 3350 (simulation only); COUNT.\n",(unsigned long)recordCount,sensorOK);
}
String line;
void loop(){
  if(restartAdvertising){restartAdvertising=false;syncActive=false;BLEDevice::startAdvertising();}
  while(Serial.available()){
    char ch=Serial.read();if(ch=='\r')continue;
    if(ch=='\n'){
      line.trim();
      if(line=="CAL"){double angle;if(readAngles(angle)&&fabs(angle)<=15){bool ok=prefs.putBool("valid",false)==1&&prefs.putFloat("zero",angle)==4&&prefs.putBool("valid",true)==1;zeroDeg=angle;calibrated=ok;Serial.println(ok?"CAL OK":"CAL SAVE FAILED");}else Serial.println("CAL FAILED: level, stationary reference required");}
      else if(line=="ANGLE"){double a;if(readAngles(a))Serial.printf("Angle %.2f degrees (%s)\n",a-zeroDeg,calibrated?"one-point calibrated":"uncalibrated");else Serial.println("Angle unavailable: sensor or motion");}
      else if(line=="INIT FACTORY EMPTY"){if(flashOK)Serial.println("Refused: filesystem is mounted.");else{Serial.println("Factory initialization: erasing unmounted LittleFS partition.");if(LittleFS.format()){recordCount=0;recoverJournal();}else Serial.println("Format failed.");}}
      else if(line=="COUNT")Serial.printf("%lu records\n",(unsigned long)recordCount);
      else if(line.startsWith("MM ")){const char* s=line.c_str()+3;char* end=nullptr;unsigned long mm=strtoul(s,&end,10);if(*s&&*end==0&&mm>0&&mm<=MAX_MM)recordMeasurement(mm,true);else Serial.println("ERROR: enter MM <1..60000>");}
      else if(line.length())Serial.println("Unknown command; laser commands are disabled.");
      line="";
    }else if(line.length()<63)line+=ch;
    else line="INVALID";
  }
  serviceHistory();delay(3);
}
