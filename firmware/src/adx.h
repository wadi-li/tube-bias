#pragma once
#include <stdint.h>
#include <math.h>
namespace adx {
constexpr float reference=4.0f;
constexpr int gain=12;
constexpr uint8_t currentSetting=0x60, voltageSetting=0x10;
inline int32_t signed24(const uint8_t *p){
  int32_t x=(int32_t(p[0])<<16)|(p[1]<<8)|p[2];
  return (x&0x800000)?x-0x1000000:x;
}
inline int strap(uint8_t low,uint8_t high,int bit){
  int mask=0x10<<bit;
  if(low&mask)return (high&mask)?1:-1;
  return (high&mask)?2:0;
}
inline bool decode(const uint8_t *frame,int n,float *amps,float *volts){
  if((frame[0]&0xf0)!=0xc0)return false;
  for(int j=0;j<8;j++){
    int32_t code=signed24(frame+3+3*j);
    float v=code*(reference/8388608.f);
    if(j<4){
      amps[j]=j<n?v*1000/gain:0;
      if(amps[j]>100 || amps[j]<-.5f)return false;
    }else{
      volts[j-4]=(code==-8388608 || code==8388607)?NAN:v;
    }
  }
  return true;
}
}
