#include "../hardware/chijian-l1/l1_protocol.h"
#include <cassert>
#include <iostream>
using namespace L1;
int main(){
 uint8_t b[24]={};assert(encode(b,123,1,5000,30,true,false));assert(validate(b,20));assert(get32(b+16)==4330);assert(height(5000,3000)==2500);
 assert(encode(b,123,2,5000,-30,true,true));assert(get32(b+16)==4330&&height(5000,-3000)==-2500&&(b[1]&SIMULATED));
 assert(encode(b,123,3,5000,15,false,false));assert(validate(b,20)&&get16(b+14)==-32768&&!get32(b+16));
 assert(encode(b,123,4,5000,90,true,false));assert(validate(b,20)&&get32(b+16)==0);
 assert(!encode(b,123,0,5000,30,true,false));assert(!encode(b,123,1,100000,30,true,false));
 assert(encode(b,123,5,5000,30,true,false));put32(b+20,crc32(b,20));assert(get32(b+20)==crc32(b,20));b[10]^=1;assert(get32(b+20)!=crc32(b,20));
 assert(fabs(pitchDegrees(.5,0,sqrt(.75))-30)<1e-6);
 std::cout<<"PASS: L1 packet, tilt math, invalid state, sequence limits, CRC\n";
}
