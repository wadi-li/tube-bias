#pragma once
#include <math.h>
#include <stdint.h>

constexpr int levels[]={1,5,10,15,25,30,35,40,45,50,55,60,65,70,75,80,85,90,95,100};
constexpr int limits[]={55,60,65,70,75,80,85,90,100};
enum Phase {Warm,Scan,Position,Trim,Return,Run,Fault,Restore,Backoff};
struct Pass {
  float u[4][20],work[4],current[4];
  int count[4];
  float error(int c) const {
    int k=count[c]-1;
    if(k<1 || u[c][k]<=u[c][0]) return NAN;
    float e=0;
    for(int j=1;j<k;j++)
      e=fmaxf(e,fabsf((levels[j]-1.f)/(levels[k]-1)-
        (u[c][j]-u[c][0])/(u[c][k]-u[c][0])));
    return 100*e;
  }
};
struct Controller {
  int n=4,limit=55,pass=0;
  float target=30,v[4]={-70,-70,-70,-70},prev[4]={},lastV[4]={},dest[4]={},learn[4]={};
  Pass data{};
  Phase state=Warm;
  uint32_t settled=0,since=0,stable=0;
  bool resume=false;
  bool opened=false,slow=false;
  void fail(){
    state=Fault;
    for(auto &x:v)x=-70;
  }
  void enter(Phase s,uint32_t t){state=s;since=t;stable=0;}
  void tick(uint32_t t,float dt,const float *i){
    if(state==Fault)return;
    if(state!=Run && t>=600000)return fail();
    float lo=101,hi=0;
    for(int c=0;c<n;c++){
      if(!isfinite(i[c])||i[c]>100||i[c]<-0.5f)return fail();
      hi=fmaxf(hi,i[c]);lo=fminf(lo,i[c]);
    }
    if(state==Run)return;
    if(state==Warm){
      if(hi>=1)return fail();
      if(t>=60000)enter(resume?Restore:Scan,t);
    }else if(state==Restore||state==Backoff){
      bool arrived=true;
      for(int c=0;c<n;c++){
        float d=(state==Restore?dest[c]:-70)-v[c];
        v[c]+=fmaxf(-2*dt,fminf(2*dt,d));
        if(fabsf(d)>.0001f)arrived=false;
      }
      if(arrived && state==Backoff){
        if(hi>=1)return fail();
        resume=false;
        for(int c=0;c<n;c++)lastV[c]=-70;
        enter(Scan,t);
      }else if(arrived){
        if(!settled)settled=t;
        if(lo*40>=target*39 && hi*40<=target*41){
          if(!stable)stable=t;
          if(t-stable>=500)enter(Run,t);
        }else stable=0;
        if(state==Restore && t-settled>=2000)enter(Backoff,t);
      }
    }else if(state==Scan){
      bool done=true;
      for(int c=0;c<n;c++){
        int &k=data.count[c];
        while(k<20 && levels[k]<=limit && i[c]>=levels[k]){
          if(i[c]<=prev[c])return fail();
          data.u[c][k]=lastV[c]+(v[c]-lastV[c])*(levels[k]-prev[c])/(i[c]-prev[c]);
          ++k;opened=slow=true;
        }
        if(!k || levels[k-1]<limit){
          done=false;
          if(v[c]>=-5)return fail();
        }
      }
      for(int c=0;c<n;c++){
        int k=data.count[c];
        lastV[c]=v[c];
        if(!k || levels[k-1]<limit)
          v[c]=fminf(-5,v[c]+dt*(slow?1:2));
        else if(i[c]>limit)v[c]=fmaxf(-70,v[c]-dt);
      }
      if(done){
        for(int c=0;c<n;c++){
          int j=1;
          while(levels[j]<target)++j;
          float *u=data.u[c];
          dest[c]=pass?learn[c]:u[j-1]+(u[j]-u[j-1])*(target-levels[j-1])/(levels[j]-levels[j-1]);
        }
        enter(Position,t);
      }
    }else if(state==Return || state==Position){
      bool arrived=true;
      for(int c=0;c<n;c++){
        float d=dest[c]-v[c];
        v[c]+=fmaxf(-2*dt,fminf(2*dt,d));
        if(fabsf(d)>0.0001f)arrived=false;
      }
      if(arrived){
        if(state==Return){
          if(hi>=1){
            for(int c=0;c<n;c++)if(i[c]>=1)dest[c]=fmaxf(-70,dest[c]-0.2f);
          }else{
            ++pass;data=Pass{};slow=true;enter(Scan,t);
            for(int c=0;c<n;c++)lastV[c]=v[c];
          }
        }else{
          if(!balanced(lo,hi))enter(Trim,t);
          else {
            if(!stable)stable=t;
            if(t-stable>=500)enter(Run,t);
          }
        }
      }
    }else if(state==Trim){
      if(balanced(lo,hi)){
        if(!stable)stable=t;
        if(t-stable>=500){
          for(int c=0;c<n;c++){
            learn[c]=v[c];dest[c]=fmaxf(-70,data.u[c][0]-0.15f);
          }
          enter(Return,t);
        }
      }else{
        stable=0;
        for(int c=0;c<n;c++){
          float e=target-i[c];
          if(fabsf(e)>target*.003f)
            v[c]=fmaxf(-70,fminf(-5,v[c]+copysignf(.5f*dt,e)));
        }
      }
    }
    for(int c=0;c<n;c++){
      prev[c]=i[c];
      if(state==Warm)lastV[c]=v[c];
      if(state==Position||state==Trim||state==Run||(state==Return && !stable && since==t)){
        data.work[c]=v[c];data.current[c]=i[c];
      }
    }
  }
  bool balanced(float lo,float hi){
    return lo*100>=target*99 && hi*100<=target*101;
  }
};
