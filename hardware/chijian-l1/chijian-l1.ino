// L1 Rev A reference firmware; laser driver guarded by L1_ENABLE_M8XX.
// Default: simulation only, no laser command. Physical arm + key required.
#include <Arduino.h>
#include <Wire.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "l1_config.h"
#include "l1_protocol.h"
#include "m8xx_driver.h"
using namespace L1;
constexpr uint8_t ACCEL=L1_ACCEL_ADDR;
Adafruit_SSD1306 oled(128,64,&Wire,-1);
HardwareSerial rangeSerial(1);
bool oledOK=false,armBlocked=false;
uint32_t armedSince=0;bool armWasOn=false;
uint32_t lastMM=0,lastH=0;int16_t lastAngle=-32768;bool lastSim=false;
const char* message="BOOT";
struct Button {int pin;bool stable=false,raw=false,ready=false;uint32_t changed=0,pressed=0;bool fired=false;
  void begin(){pinMode(pin,INPUT_PULLUP);raw=stable=digitalRead(pin)==LOW;ready=!stable;changed=millis();}
  bool poll(uint32_t hold=0){bool r=digitalRead(pin)==LOW;uint32_t now=millis();if(r!=raw){raw=r;changed=now;}if(raw!=stable&&now-changed>=35){stable=raw;if(!stable){ready=true;fired=false;}else pressed=now;}if(ready&&stable&&!fired&&now-pressed>=hold){fired=true;return true;}return false;}
};
Button measure{L1_MEASURE},cal{L1_CAL};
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
bool recordMeasurement(uint32_t mm,bool simulated,double a,bool good){
  uint8_t b[DISK_SIZE];
  if(!encode(b,unitId,recordCount+1,mm,a,good,simulated)){Serial.println("ERROR: invalid distance or journal full");message="INVALID / FULL";return false;}
  if(!appendRecord(b)){Serial.println("ERROR: data NOT saved; export/repair storage before further measurements");message="NOT SAVED";return false;}
  Serial.printf("%s id=%lu slope=%lu mm tilt=",simulated?"SIM":"REAL",(unsigned long)recordCount,(unsigned long)mm);
  if(b[1]&VALID_TILT)Serial.printf("%.2f horizontal=%lu mm height=%ld mm\n",get16(b+14)/100.0,(unsigned long)get32(b+16),(long)height(mm,get16(b+14)));
  else Serial.println("INVALID (motion/sensor/not calibrated)");
  lastMM=mm;lastH=get32(b+16);lastAngle=get16(b+14);lastSim=simulated;message="SAVED";
  notifyRecord(b); // only after persistent write has been checked
  return true;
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
void calibrate(){
  if(digitalRead(L1_ARM)==LOW){message="DISARM TO CAL";return;}
  double angle;
  if(readAngles(angle)&&fabs(angle)<=15){
    bool ok=prefs.putBool("valid",false)==1&&prefs.putFloat("zero",angle)==4&&prefs.putBool("valid",true)==1;
    zeroDeg=angle;calibrated=ok;message=ok?"CAL OK":"CAL SAVE FAILED";
  }else message="CAL FAILED";
  Serial.println(message);
}
bool armed(){return digitalRead(L1_ARM)==LOW;}
void tickArm(){
  bool now=armed();
  if(now&&!armWasOn)armedSince=millis();
  if(!now)armBlocked=false;
  armWasOn=now;
}
void screen(){
  if(!oledOK)return;
  oled.clearDisplay();oled.setTextColor(SSD1306_WHITE);oled.setTextSize(1);oled.setCursor(0,0);
  oled.printf("L1 %s %s\n",connected?"BLE":"OFF",L1_ENABLE_M8XX?"REAL*":"SIM");
  oled.printf("%lu/5000 %s\n",(unsigned long)recordCount,calibrated?"CAL":"UNCAL");
  oled.printf("ARM %s%s\n",armed()?"ON":"OFF",armBlocked?" BLOCK":"");
  if(lastMM){oled.printf("%s D %lu mm\n",lastSim?"SIM":"REAL",(unsigned long)lastMM);
    if(lastAngle!=-32768){oled.printf("A %.2f H %lu\n",lastAngle/100.0,(unsigned long)lastH);oled.printf("dZ %ld mm\n",(long)height(lastMM,lastAngle));}
    else oled.println("A/H: INVALID");
  }else oled.println("No saved reading");
  oled.println(message);oled.display();
}
void measureOne(){
#if L1_ENABLE_M8XX
  if(!armed()||!armWasOn||armBlocked||millis()-armedSince<3000){message="ARM WAIT / RESET";return;}
  if(!appendOK){message="STORAGE BLOCKED";return;}
  double before=0,after=0;bool pre=calibrated&&readAngles(before);
  if(!armed()){armBlocked=true;message="DISARMED";return;}
  // Exclusive physical trigger; no BLE, USB, boot or automatic repeat trigger.
  while(rangeSerial.available())rangeSerial.read();
  message="MEASURING";screen();
  if(!armed()){armBlocked=true;message="DISARMED";return;}
  rangeSerial.write(M8xx::SINGLE,sizeof(M8xx::SINGLE));rangeSerial.flush();
  M8xx::Frame frame;M8xx::Result result=M8xx::Pending;uint32_t started=millis();
  while(millis()-started<5500&&armed()&&result==M8xx::Pending){
    if(rangeSerial.available())result=frame.push(rangeSerial.read());else delay(2);
  }
  if(result!=M8xx::Distance||!armed()){
    armBlocked=true;message="RANGE ERR/REARM";
    Serial.printf("Range failed status=%d error=%u; disarm/rearm before retry\n",int(result),frame.error);return;
  }
  bool post=calibrated&&readAngles(after);
  bool good=pre&&post&&fabs(before-after)<=0.4&&armed();
  recordMeasurement(frame.mm,false,(before+after)*0.5-zeroDeg,good);
#else
  message="SIM ONLY: USB MM";Serial.println(message);
#endif
}
void setup(){
  Serial.begin(115200);pinMode(L1_ARM,INPUT_PULLUP);measure.begin();cal.begin();
  Wire.begin(L1_SDA,L1_SCL,100000);sensorOK=accelBegin();
  Wire.beginTransmission(L1_OLED_ADDR);oledOK=Wire.endTransmission()==0&&oled.begin(SSD1306_SWITCHCAPVCC,L1_OLED_ADDR,false,false);
#if L1_ENABLE_M8XX
  rangeSerial.begin(19200,SERIAL_8N1,L1_RX,L1_TX);
#endif
  uint64_t mac=ESP.getEfuseMac();unitId=crc32(reinterpret_cast<const uint8_t*>(&mac),sizeof(mac));if(!unitId)unitId=1;
  prefs.begin("l1-cal",false);zeroDeg=prefs.getFloat("zero",0);calibrated=prefs.getBool("valid",false)&&isfinite(zeroDeg)&&fabs(zeroDeg)<=15;
  recoverJournal();setupBLE();tickArm();message=appendOK?"READY":"CHECK STORAGE";screen();
  Serial.printf("L1 Rev A: %lu saved; sensor=%d; real driver=%d. CAL, ANGLE, MM <mm> (simulation), COUNT.\n",(unsigned long)recordCount,sensorOK,L1_ENABLE_M8XX);
}
String line;
void loop(){
  tickArm();
  if(restartAdvertising){restartAdvertising=false;syncActive=false;BLEDevice::startAdvertising();}
  if(measure.poll())measureOne();
  if(cal.poll(2000))calibrate();
  while(Serial.available()){
    char ch=Serial.read();if(ch=='\r')continue;
    if(ch=='\n'){
      line.trim();
      if(line=="CAL")calibrate();
      else if(line=="ANGLE"){double a;if(readAngles(a))Serial.printf("Angle %.2f degrees (%s)\n",a-zeroDeg,calibrated?"one-point calibrated":"uncalibrated");else Serial.println("Angle unavailable");}
      else if(line=="INIT FACTORY EMPTY"){if(flashOK)Serial.println("Refused: filesystem is mounted.");else if(armed())Serial.println("Disarm first.");else if(LittleFS.format()){recordCount=0;recoverJournal();}else Serial.println("Format failed.");}
      else if(line=="COUNT")Serial.printf("%lu records\n",(unsigned long)recordCount);
      else if(line.startsWith("MM ")){const char* s=line.c_str()+3;char* end=nullptr;unsigned long mm=strtoul(s,&end,10);
        if(!armed()&&*s&&*end==0&&mm>0&&mm<=MAX_MM){double a=0;bool good=calibrated&&readAngles(a);recordMeasurement(mm,true,a-zeroDeg,good);}else Serial.println("Disarm; enter MM <1..60000>");}
      else if(line.length())Serial.println("Unknown command; remote laser triggers disabled.");
      line="";
    }else if(line.length()<63)line+=ch;else line="INVALID";
  }
  serviceHistory();static uint32_t nextScreen=0;if((int32_t)(millis()-nextScreen)>=0){screen();nextScreen=millis()+400;}delay(3);
}
