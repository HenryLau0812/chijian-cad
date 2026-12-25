#pragma once
#include <stdint.h>
#include <stddef.h>
namespace M8xx {
// Reference profile only: single auto measurement, address 0,
// register 0x0020; response register 0x0022, three data words.
constexpr uint8_t SINGLE[]={0xAA,0,0,0x20,0,1,0,0,0x21};
constexpr uint32_t MIN_MM=30,MAX_MM=40000;
enum Result { Pending, Distance, DeviceError, Invalid };
inline uint8_t checksum(const uint8_t* p,size_t n){
  uint8_t s=0;for(size_t i=1;i+1<n;i++)s+=p[i];return s;
}
struct Frame {
  uint8_t buf[13]={}; size_t n=0;
  uint32_t mm=0;uint16_t quality=0,error=0;
  Result push(uint8_t x){
    if(!n && x!=0xAA&&x!=0xEE)return Pending;
    if(n>=sizeof(buf))return Invalid;
    buf[n++]=x;size_t want=buf[0]==0xAA?13:9;
    if(n<want)return Pending;
    if(checksum(buf,n)!=buf[n-1]||buf[1]!=0||buf[2]!=0||buf[4]!=0)return Invalid;
    if(buf[0]==0xEE){
      if(buf[3]!=0||buf[5]!=1)return Invalid;
      error=(uint16_t(buf[6])<<8)|buf[7];return DeviceError;
    }
    if(buf[3]!=0x22||buf[5]!=3)return Invalid;
    mm=(uint32_t(buf[6])<<24)|(uint32_t(buf[7])<<16)|(uint32_t(buf[8])<<8)|buf[9];
    quality=(uint16_t(buf[10])<<8)|buf[11];
    return mm>=MIN_MM&&mm<=MAX_MM?Distance:Invalid;
  }
};
}
