// End-to-end host model. Inputs come from a direction-sensitive pair of tabs.
// Check levels at the adapter outputs, including between foreground passes.
#include "TEAC6251_v13.ino"
#include "init.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>

constexpr int F=16,B=8,P=32,R=64,S=4;
bool a,b;
unsigned long samples;
uint32_t writes;
int msWriting;
bool rec(){return !(PORTF&32);}
bool back(){return !(PORTB&4);}
bool stopped(){return !(PORTF&64);}
bool playing(){return !(PORTF&128);}
bool paused(){return !(PORTB&64);}
bool mayRecord(){return back()?b:a;}
void verify(){
  samples++;
  assert(int(stopped())+playing()+paused()+!(PORTB&8)+!(PORTF&16)==1);
  if(rec()){
    ++writes;
    assert(jumper && mayRecord() && (PINB&32));
    assert((PORTB&8) && (PORTF&16) && (playing() || paused()) && !stopped());
  }
}
void tick(int key=0,bool foreground=true,int overridePermit=-1){
  const bool permit=overridePermit<0?mayRecord():overridePermit!=0;
  bool was=PINB&32;
  if((key&S)&&!(k&S))TIMER1_CAPT_vect();
  levels(key|(permit?0:128));
  if(was!=permit)PCINT0_vect();
  for(int i=0;i<4;i++){TIMER3_COMPB_vect();verify();}
  ++t;
  if(foreground)loop();
  verify();if(rec())msWriting++;
}
void run(int ms,int key=0){while(ms-->0)tick(key);}
void boot(bool sideA=true,bool sideB=true,bool runJumper=true,uint32_t start=0,int held=0){
  fresh();panel=Panel(); enabled=false;stopEdge=virtualKey=0;
  hardLock=false;stops=0;d4Active=false;t=start-5;PORTB=PORTF=DDRB=DDRF=0;
  a=sideA;b=sideB;PCIFR=0;jumper=runJumper;levels(held|(a?0:128));
  setup();TIFR1=0;msWriting=writes=0;
  assert((PORTF&0xf0)==0xb0 && PCMSK0==32 && PCICR==1);
  run(2700,held);
  assert(!writes && stopped());
}
void command(int key){
  if(key==(R|F) || key==(R|B) || key==(R|P)){
    run(320,key);
    assert(!rec());
    run(200,key&~R);
  }else run(65,key);
  run(550);
}
void lockTest(int key){
  run(1200,key);run(1200);assert(!rec() && stopped());
}
void verifyMode(int dir){assert(rec() && (dir==P?paused():playing()) && back()==(dir==B));}
int main(){
 for(int A:{0,1})for(int Btab:{0,1})for(int dir:{F,B,P}){
    boot(A,Btab);command(R|dir);
    bool allow=dir==B?Btab:A;
    if(allow)verifyMode(dir);
    else {
      assert(!writes && !rec());
      assert(dir==P ? paused() : (playing() && back()==(dir==B)));
      a=b=true;run(700);assert(!writes);
    }
    printf("Tab A %d B %d, %s -> %s\n",A,Btab,dir==B?"REV":dir==F?"FWD":"PAUSE",allow?"REC":"blocked");
 }
 for(int dir:{F,B,P}){
   for(int held:{R|dir,R,dir}){boot(true,true,true,0,held);run(800,held);run(300);assert(!writes&&stopped());}
   boot(true,true,false);command(R|dir);assert(!writes&&stopped());
   boot(true,true,true,0xfffff540UL);command(R|dir);verifyMode(dir);
   boot();run(249,R|dir);run(400,dir);assert(!writes);
   boot();run(250,R|dir);run(200,dir);run(500);verifyMode(dir);
   boot();run(700,R|dir);assert(!rec());run(180,dir);verifyMode(dir);
   boot();command(R|dir);verifyMode(dir);
   // A 0.25 ms or shorter inhibit edge between samples must drop REC.
   levels(128);PCINT0_vect();assert(stopped()&&!rec());
   levels(0);PCINT0_vect();lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);a=b=false;tick();assert(stopped()&&!rec());
   a=b=true;lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);levels(128);
   TIMER3_COMPB_vect();assert(!rec()&&stopped());lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);TIMER1_CAPT_vect();assert(!rec()&&stopped());
   lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);jumper=false;tick(0,false);assert(!rec()&&stopped());
   jumper=true;lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);for(int j=0;j<500;j++)TIMER3_COMPB_vect();
   assert(!rec()&&stopped());lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);PCIFR=1;tick();assert(!rec()&&stopped());PCIFR=0;
   lockTest(R|dir);
   boot();command(R|dir);verifyMode(dir);incoming='f';run(500);assert(!rec()&&stopped());
   boot();command(R|dir);verifyMode(dir);command(2);assert(!rec()&&!(PORTF&16));
 }
 puts("PASS record hold time, rollover, resets/held keys, protection IRQ, sampled inhibit, STOP, JP1, stall, pending PCIF, USB cancel and wind");
 for(int dir:{F,B}){
   boot();command(dir);assert(!rec()&&playing());command(R|dir);verifyMode(dir);
   int count=msWriting;command(P);assert(paused() && rec());
   command(dir);verifyMode(dir);assert(msWriting==count+1230);
   command(S);assert(!rec()&&stopped());
   boot();command(R|dir);command(P);a=b=false;run(1);assert(!rec()&&stopped());a=b=true;command(dir);assert(!rec());
   boot();run(320,R|dir);run(280,dir);verifyMode(dir);
   boot();run(300,R|dir);run(75,dir);tick(S);run(500);assert(!writes);
   boot();run(300,R|dir);run(80,dir);a=b=false;tick();a=b=true;run(500);assert(!writes);
   boot();run(300,R|dir);run(80,dir);PCINT0_vect();run(500);assert(!writes);
   boot();run(300,R|dir);run(80,dir);run(50,dir==F?B:F);run(500);assert(!writes);
 }
 boot();command(R|P);assert(paused()&&rec());command(F);verifyMode(F);
 boot();command(R|P);command(B);verifyMode(B);
 boot(true,false);command(R|P);command(B);assert(stopped()&&!rec());
 puts("PASS flying start, REC pause/resume without a REC gap, cross-side selection and abort during verification");
 for(int allow:{0,1})for(int duration:{1,3,60,200}){
    boot(true,allow);command(R|F);verifyMode(F);
    tick(B);assert(!rec()&&stopped()&&!back());
    run(duration-1,B);run(335-duration);assert(!back()&&!rec()&&stopped());
    run(50);assert(back()&&!rec());run(150);
    if(allow){verifyMode(B);command(F);assert(stopped()&&!rec());}
    else assert(stopped()&&!rec());
 }
 // Stop at every offset in a forward->reverse recording transition.
 for(int ms=0;ms<500;++ms){
   boot();command(R|F);tick(B);run(ms);TIMER1_CAPT_vect();
   assert(!rec()&&stopped());run(600);assert(stopped()&&!rec());
 }
 // HIGH left over from previous direction cannot enable the new side.
 for(int lag=0;lag<130;lag++){
   boot(true,false);run(320,R|B);tick(B);
   for(int j=0;j<lag;j++)tick(B,true,1);
   run(500,B);assert(!writes && (stopped() || (back() && playing())));
 }
 puts("PASS 1–200 ms reversal requests, end of B, 500 STOP offsets and 130 delayed inhibit timings");
 // Mechanical-contact timing is unknown. These checks use electrical input
 // changes at the U608 socket, independent of the deck's external delay.
 for(int from:{1,2})for(int direction:{F,B})for(uint32_t origin:{0u,0xfffff205u}){
   boot(true,true,true,origin);command(from);
   run(13,direction);assert(stopped()&&!playing());  // request accepted
   run(241);assert(stopped()&&!playing());
   tick();assert(playing() && (back()==(direction==B)));
 }
 puts("PASS CR2 242 ms from accepted wind-to-play request in both directions, including clock rollover");
 for(int key=0;key<128;key++){
    boot(false,false);command(key);assert(!writes);
    boot();command(key);
    if(key!=(R|F) && key!=(R|B) && key!=(R|P))assert(!writes);
 }
 for(int key:{R,R|F,R|B,R|P}){
    boot(false,false);run(500,key);a=b=true;run(500,key);run(500);assert(!writes);
    boot();run(500,key|S);run(500,key);run(500);assert(!writes);
 }
 // Regression. A 250 us D8 bounce during a rejected chord and a
 // subsequent return of permit must not start REC without a full release.
 for(int toward:{F,B,P})for(int gap:{0,1,3,8,47}){
   boot();
   if(toward==B){command(B);command(S);}
   a=b=false;run(38,R|toward);levels(toward|128);
   for(int j=0;j<gap;++j)TIMER3_COMPB_vect();
   a=b=true;run(700,R|toward);run(250,toward);run(500);assert(!writes);
   command(R|toward);verifyMode(toward);
 }
 puts("PASS rejected chord cannot retry on D8 bounce or rising permit. Fresh release works.");
 boot();run(300,R);incoming='f';run(120,R);run(500);assert(!writes);
 boot();command(1);command(R|F);assert(!writes);
 boot();command(2);command(R|B);assert(!writes);
 puts("PASS 256 key/tab combinations, held protection return, USB injection, wind and startup lockouts");
 // Independently compare settled active-LOW socket pins to AN6251 p.215.
 // Bit 0=12, 1=14, 2=15, 3=17, 4=19, 6=22, 7=23.
 auto pins=[]()->int{return (paused()?1:0)|(rec()?2:0)|(back()?4:0)|
    (playing()?8:0)|(stopped()?16:0)|(!(PORTF&16)?64:0)|(!(PORTB&8)?128:0);};
 for(int dir:{F,B}){
   int cap=(dir==B?4:0);
   boot();command(dir);assert(pins()==(8|cap));command(P);assert(pins()==(1|cap));
   command(S);assert(pins()==(16|cap));command(R|P);assert(pins()==(3|cap));
   command(dir);assert(pins()==(10|cap));command(S);assert(pins()==(16|cap));
   command(1);assert(pins()==(128|cap));command(2);assert(pins()==(64|cap));
 }
 puts("PASS AN6251 p.215 steady levels at 12,14,15,17,19,22,23 in both directions for STOP, PLAY, PAUSE, REC PAUSE, REC PLAY, FF, REW");
 printf("PASS %lu record-output snapshots, native GPIO and interrupt model only.\n",samples);
}
