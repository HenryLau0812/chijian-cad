#include "../hardware/chijian-l1/m8xx_driver.h"
#include <cassert>
#include <iostream>
using namespace M8xx;
int main(){
  assert(checksum(SINGLE,sizeof(SINGLE))==SINGLE[8]);
  uint8_t sample[]={0xAA,0,0,0x22,0,3,0,0,0x13,0x88,0,0x14,0};
  sample[12]=checksum(sample,13);
  auto parse=[](Frame& f,const uint8_t* p,size_t n){Result r=Pending;for(size_t i=0;i<n;i++){r=f.push(p[i]);if(r!=Pending)break;}return r;};
  Frame good;good.push(0x12);assert(parse(good,sample,13)==Distance&&good.mm==5000&&good.quality==20);
  Frame shortF;assert(parse(shortF,sample,12)==Pending);
  sample[12]++;Frame bad;assert(parse(bad,sample,13)==Invalid);
  sample[12]--;sample[3]=0x21;sample[12]=checksum(sample,13);Frame reg;assert(parse(reg,sample,13)==Invalid);
  sample[3]=0x22;sample[8]=0xff;sample[12]=checksum(sample,13);Frame range;assert(parse(range,sample,13)==Invalid);
  uint8_t err[]={0xEE,0,0,0,0,1,0,4,0};err[8]=checksum(err,9);Frame e;assert(parse(e,err,9)==DeviceError&&e.error==4);
  std::cout<<"PASS: M8xx checksum, exact single response, noise, truncation, checksum/register/range rejection, error reply\n";
}
