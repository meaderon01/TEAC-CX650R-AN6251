// TEAC CX-650R / v1.3. Desktop verification only. No USB or deck access.
// Keep the sketch unmodified. Time, inputs and port registers are mocked.
#ifdef NDEBUG
#error Leave assertions enabled
#endif
#include "TEAC6251_v13.ino"
#include "init.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <string>

const int TAP=60;
const int REVKEY=8, FWDKEY=16, HALTKEY=4, WINDKEY=2, BACKKEY=1;
const int drives[]={FWDKEY,REVKEY,WINDKEY,BACKKEY};
const char* label(int key){
  switch(key){case FWDKEY:return "FWD";case REVKEY:return "REV";case BACKKEY:return "REW";
    case WINDKEY:return "FF";case HALTKEY:return "STOP";case 0:return "idle";default:return "other";}
}
void resetBoard(){
  k=0;jumper=true;incoming=-1;panel=Panel();enabled=false;stopEdge=virtualKey=0;
  pressAt=stops=0;d4Active=false;t=0;PORTB=PORTF=DDRB=DDRF=0;PIND=0xff;
  fresh();setup();TIFR1=0; // actual ICF1 clears with W1C
  assert(DDRF==0xf0&&DDRB==0x4c&&TCCR1B==129&&TIMSK1==32);
}
int motion(){
  // Read mock GPIO levels directly. Arduino output numbers are independent of mode enum.
  bool stop=!(PORTF&64), play=!(PORTF&128), ff=!(PORTF&16), rw=!(PORTB&8), pause=!(PORTB&64);
  assert(int(stop)+play+ff+rw+pause==1);
  if(stop)return HALTKEY;
  if(ff)return WINDKEY;
  if(rw)return BACKKEY;
  if(pause)return 32;
  return (PORTB&4)?FWDKEY:REVKEY;
}
void tick(int key){
  ++t;
  if((key&4)&&!(k&4)) TIMER1_CAPT_vect(); // model a recognized edge, not electrical capture timing
  levels(key);for(int n=0;n<4;++n)TIMER3_COMPB_vect();loop();(void)motion();
}
void run(int duration,int key=0){
  for(int i=0;i<duration;i++)tick(key);
}
void begin(int key){
  resetBoard();run(3000);run(TAP,key);run(250);
  assert(motion()==key);
}
enum Selector{ONE,ROUND,LOOP};
const char* selector[]={"One-way","Round-trip","Continuous"};
// TEAC service PDF 36-37. Static settled states, timer and counter memory off,
// no REC, S904 follows the initial direction. No model of relay or reed timing.
// Input qHigh == 0 represents detector output LOW at Q609, not the reed contacts.
// U613.8 is assumed low for qualified playback and high for winding.
// The downstream selection here is reduced to the relevant NAND and NOR paths.
int command(Selector sel,int dir,bool qHigh,bool holderOpen=false){
  const bool term13=sel!=ONE,term11=sel!=LOOP;
  const bool winding=dir==WINDKEY||dir==BACKKEY;
  const bool fwdN=dir!=FWDKEY,revN=dir!=REVKEY;
  const bool u614_6=!((dir!=WINDKEY)&&(dir!=BACKKEY));
  const bool u617_3=!u614_6,u603_3=!(u617_3&&term13);
  const bool u602_4=!(term11||false); // REC inactive
  const bool u601_1=!(u602_4||revN);
  const bool u601_4=!(u603_3||u601_1);
  const bool u601_10=!(u601_4||qHigh);
  const bool stopLow=u601_10||holderOpen;
  const bool u613_8=winding;
  const bool u602_10=!(u613_8||qHigh);
  const bool u603_8=!(term13&&u602_10),u603_6=!(u602_4&&u602_10);
  const bool revRequest=!(u603_8||fwdN),fwdRequest=!(u603_6||revN);
  return (stopLow?4:0)|(revRequest?8:0)|(fwdRequest?16:0);
}
int main(){
  puts("StockStop v1.3 | 1 ms host loop | simulated I/O only");
  for(int dir:drives) {
    begin(dir);run(60000);assert(motion()==dir);
    TIMER1_CAPT_vect();assert(motion()==HALTKEY);run(500);assert(motion()==HALTKEY);
  }
  puts("Both play modes and both winds maintained for 60 seconds; modeled STOP ISR stopped all four.");
  puts("Mode           Start   U608(6 7 8)   Observed after 60 ms request and 600 ms settle");
  int truth[3][4]={{4,4,4,4},{8,4,4,4},{8,16,4,4}};
  for(auto s:{ONE,ROUND,LOOP})for(int j=0;j<4;j++){
    auto dir=drives[j];begin(dir);
    assert(command(s,dir,true)==0);
    int cmd=command(s,dir,false);
    assert(cmd==truth[s][j]);
    run(TAP,cmd);run(600);
    assert(motion()==truth[s][j]);
    printf("%-14s %-7s %d %d %d         %s\n",selector[s],label(dir),!(cmd&4),!(cmd&8),!(cmd&16),label(motion()));
  }
  // Repeated tape ends. Direction is read after each reversal has settled.
  begin(FWDKEY);
  for(int i=0;i<20;i++){
    int cmd=command(LOOP,motion(),false);
    run(TAP,cmd);run(700);
    assert(motion()==(i%2?FWDKEY:REVKEY));
  }
  begin(FWDKEY);run(TAP,command(ROUND,motion(),false));run(700);
  assert(motion()==REVKEY);run(TAP,command(ROUND,motion(),false));run(700);assert(motion()==HALTKEY);
  puts("One round trip and 20 continuous direction changes passed with distinct 60 ms requests.");
  // Determine actual acceptance width for the tested loop schedule.
  for(int dir:{8,16}){
    int req=24-dir,first=1000,firstGap=1000;
    for(int w=1;w<=100;w++){
      begin(dir);run(w,req);run(700);
      if(motion()==req && w<first)first=w;
      assert(motion()==(w>=1?req:dir));
    }
    for(int gap=-20;gap<=50;gap++){
      begin(dir);
      for(int i=0;i<800;i++)tick((i<20?4:0)|((i>=20+gap&&i<120+gap)?req:0));
      if(motion()==req && gap<firstGap)firstGap=gap;
      assert(motion()==(gap>=13?req:4));
    }
    printf("%s to %s | shortest accepted pulse %d ms | shortest idle gap after STOP %d ms\n",label(dir),label(req),first,firstGap);
    begin(dir);run(TAP,req);run(65);tick(4);run(600);assert(motion()==HALTKEY);
  }
  puts("STOP after a direct play reversal ended playback in both directions.");
  for(int dir:drives){
    begin(dir);run(60000,0);assert(motion()==dir);
    run(1,4);run(1000);assert(motion()==HALTKEY);
    begin(dir);run(60,command(LOOP,dir,false));run(700);
    assert(motion()==(dir<4?HALTKEY:24-dir));
  }
  puts("JAM LIMIT: no detector input left all four modes running; same detector event as tape end can request reversal in play.");
  for(int dir:drives)for(int req:drives){
    begin(dir);tick(4);assert(motion()==HALTKEY);
    run(100,4|req);run(1000,req);assert(motion()==HALTKEY);
    run(500);assert(motion()==HALTKEY);
  }
  puts("Holder input simulated by a held STOP: 16 sequences passed, including held commands at release.");
  for(int dir:{8,16})for(int a:{0,1})for(int b:{0,1}){
    begin(dir);bool cap=PORTB&4;
    bool u617_8=!(a&&cap),u617_11=!(b&&!cap);
    bool inhibitN=!(u617_8&&u617_11);
    assert(inhibitN==(dir==16?a:b));
    int inhibit=inhibitN?0:128; run(100,inhibit);assert(motion()==dir);
    run(60,inhibit|64);run(500,inhibit);assert(motion()==HALTKEY);
    printf("REC A=%d B=%d %s, modeled pin 11=%d; REC request yielded STOP\n",a,b,label(dir),inhibitN);
  }
  puts("Standalone D8 alone cannot authorize REC. See record.cpp for tab and chord tests.");
  for(int dir:{8,16})for(int held:{0,1,2,8,16}){
    begin(dir);resetBoard();assert(motion()==4&&(PORTF&32));
    for(int i=1;i<=4000;i++){tick(held);assert(motion()==4);assert(PORTF&32);}
    run(500);assert(motion()==4);
    run(60,dir);assert(motion()==dir);
  }
  puts("Clean setup after FWD and REV x five held/released states passed. No simulation of rail fall, bootloader, coils or brownout.");
  puts("All logical expectations met. Hardware acceptance pending.");
}
