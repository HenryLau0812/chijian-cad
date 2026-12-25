#pragma once
#include <stdint.h>
#include <math.h>
#include <stddef.h>
namespace L1 {
constexpr char SERVICE[]="4c310000-3e7d-4f85-9f58-63cb532a1c01";
constexpr char RECORD[] ="4c310001-3e7d-4f85-9f58-63cb532a1c01";
constexpr char CONTROL[]="4c310002-3e7d-4f85-9f58-63cb532a1c01";
constexpr uint8_t RECORD_MAGIC=0xC1, END_MAGIC=0xC2, SYNC=0x53;
constexpr uint8_t VALID_TILT=1, HISTORY=2, SIMULATED=4;
constexpr size_t FRAME_SIZE=20, DISK_SIZE=24;
constexpr uint32_t MAX_RECORDS=5000, MAX_MM=60000;
inline void put32(uint8_t* p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=uint8_t(x>>(8*i));}
inline uint32_t get32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void put16(uint8_t* p,int16_t x){uint16_t v=uint16_t(x);p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline int16_t get16(const uint8_t* p){return int16_t(uint16_t(p[0])|(uint16_t(p[1])<<8));}
inline uint32_t crc32(const uint8_t* p,size_t n){
  uint32_t c=~uint32_t(0);while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0);}return ~c;
}
inline double pitchDegrees(double x,double y,double z){return atan2(x,sqrt(y*y+z*z))*180.0/3.14159265358979323846;}
inline uint32_t horizontal(uint32_t d,int16_t a){return uint32_t(lround(d*cos((a/100.0)*3.14159265358979323846/180.0)));}
inline int32_t height(uint32_t d,int16_t a){return int32_t(lround(d*sin((a/100.0)*3.14159265358979323846/180.0)));}
inline bool encode(uint8_t* out,uint32_t unit,uint32_t seq,uint32_t mm,double tilt,bool valid,bool simulated){
  if(!unit||!seq||seq>MAX_RECORDS||!mm||mm>MAX_MM)return false;
  if(!isfinite(tilt)||fabs(tilt)>90)valid=false;
  out[0]=RECORD_MAGIC; out[1]=(valid?VALID_TILT:0)|(simulated?SIMULATED:0);
  put32(out+2,unit);put32(out+6,seq);put32(out+10,mm);
  int16_t a=valid?int16_t(lround(tilt*100)):-32768;
  put16(out+14,a);put32(out+16,valid?horizontal(mm,a):0);
  return true;
}
inline bool validate(const uint8_t* p,size_t n){
  if(n!=FRAME_SIZE||p[0]!=RECORD_MAGIC||(p[1]&~7)||!get32(p+2)||!get32(p+6)||get32(p+6)>MAX_RECORDS||!get32(p+10)||get32(p+10)>MAX_MM)return false;
  int16_t a=get16(p+14);uint32_t h=get32(p+16);
  return (p[1]&VALID_TILT)?(a>=-9000&&a<=9000&&h==horizontal(get32(p+10),a)):(a==-32768&&!h);
}
}
