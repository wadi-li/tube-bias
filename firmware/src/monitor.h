// Shared SPI with ST7735. Only the main loop accesses this bus.
namespace adc {
constexpr int cs=3, ready=4;
void select(){
  SPI.beginTransaction(SPISettings(2000000,MSBFIRST,SPI_MODE1));
  digitalWrite(cs,LOW);
  delayMicroseconds(2);
}
void release(){
  delayMicroseconds(4);
  digitalWrite(cs,HIGH);
  SPI.endTransaction();
  delayMicroseconds(4);
}
void command(uint8_t op){
  select(); SPI.transfer(op); release();
}
uint8_t reg(uint8_t index){
  select(); SPI.transfer(0x20|index); SPI.transfer(0);
  uint8_t x=SPI.transfer(0); release(); return x;
}
void writeReg(uint8_t index,uint8_t x){
  select(); SPI.transfer(0x40|index); SPI.transfer(0); SPI.transfer(x); release();
}
bool valid(){
  if(reg(1)!=0x96 || (reg(3)&0xfe)!=0xe0)return false;
  for(int j=0;j<8;j++)
    if(reg(5+j)!=(j<4?adx::currentSetting:adx::voltageSetting))return false;
  return true;
}
bool init(int &type,int &x,int &y){
  delay(300);
  command(0x06);delay(5);
  command(0x11);
  uint8_t id=reg(0)&0x3f;
  if(id!=0x0e && id!=0x2e)return false;
  writeReg(3,0xe0);delay(200);
  writeReg(1,0x96);
  for(int j=0;j<8;j++)writeReg(5+j,j<4?adx::currentSetting:adx::voltageSetting);
  // GPIO4 drives three separate 47k resistors to GPIO1..3.
  writeReg(0x14,0x07);delay(3);uint8_t low=reg(0x14);
  writeReg(0x14,0x87);delay(3);uint8_t high=reg(0x14);
  writeReg(0x14,0x07);
  if((low&0x8f)!=7 || (high&0x8f)!=0x87)return false;
  type=adx::strap(low,high,0);x=adx::strap(low,high,1);y=adx::strap(low,high,2);
  if(type<0 || x<0 || y<0 || !valid())return false;
  command(0x1a);delay(220);
  if(!valid())return false;
  command(0x08);delay(10);
  return true;
}
bool measure(){
  // SCLK resets DRDY even while CS is high. Require a fresh falling edge.
  if(!valid())return false;
  uint32_t start=micros();
  while(!digitalRead(ready))if(micros()-start>3000)return false;
  while(digitalRead(ready))if(micros()-start>5000)return false;
  uint8_t frame[27]={};
  select();SPI.transfer(0x12);delayMicroseconds(4);
  uint8_t zeros[27]={};
  SPI.transferBytes(zeros,frame,sizeof frame);
  release();
  return adx::decode(frame,a.n,amps,volts);
}
}
