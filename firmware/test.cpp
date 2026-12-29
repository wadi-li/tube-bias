#include "src/control.h"
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
#include "src/adx.h"
int main(){
 uint8_t frame[27]={0xc0,0,0,0x18,0,0};
 float currents[4],rails[4];
 frame[15]=0x20;frame[18]=0xe0;frame[21]=0x80;frame[24]=0x10;
 assert(adx::decode(frame,4,currents,rails));
 assert(currents[0]==62.5f && rails[0]==1 && rails[1]==-1 && isnan(rails[2]) && rails[3]==.5f);
 frame[12]=0x30;
 assert(!adx::decode(frame,4,currents,rails));
 assert(adx::decode(frame,2,currents,rails));
 frame[0]=0;
 assert(!adx::decode(frame,2,currents,rails));
 assert(adx::strap(7,0x97,0)==2 && adx::strap(7,0x97,1)==0);
 assert(adx::strap(0x47,0xc7,2)==1 && adx::strap(0x47,0x87,2)==-1);
 Controller check;
 assert(check.balanced(29.7f,30.3f));
 assert(!check.balanced(29.69f,30.f));
 assert(!check.balanced(30.f,30.31f));
 for(float actual:{29.25f,30.75f,29.24f,30.76f}){
   Controller r;r.resume=true;
   for(auto &u:r.dest)u=-20;
   float sample[4]={};
   for(int t=0;t<120000;t+=20){
     for(auto &x:sample)x=actual*(r.v[0]+70)/50;
     float before=r.v[0];
     r.tick(t,.02f,sample);
     assert(!r.opened && fabsf(r.v[0]-before)<.041f);
     if(t<=60000)assert(r.v[0]==-70);
     if(r.state==Run||r.state==Scan)break;
   }
   assert(r.state==((actual>=29.25f && actual<=30.75f)?Run:Scan));
 }
 for(int n:{2,4})for(int l:limits){
  Controller a;a.n=n;a.limit=l;a.target=32;
  float i[4]={};
  for(int t=0;t<=600000;t+=20){
    float total=i[0]+i[1]+i[2]+i[3];
    for(int c=0;c<n;c++){
      float drift=(a.state>=Position||a.pass) && c==0?.35f:0; float x=fmaxf(0,a.v[c]+22+drift-c*.23f);
      i[c]=x*x*(.55f+c*.012f)/(1+total*.0008f);
    }
    a.tick(t,.02,i);
    if(a.state==Run||a.state==Fault)break;
  }
  printf("%d %d %d %d\n",n,l,a.state,a.pass);
  if(l<100)assert(a.state==Run && a.pass>=1 && a.data.count[0]>10);
  else assert(a.state==Fault);
 }
 Controller a;float i[4]={};a.tick(600000,.02,i);assert(a.state==Fault);
 Controller b;i[1]=101;b.tick(0,.02,i);assert(b.state==Fault);
}
