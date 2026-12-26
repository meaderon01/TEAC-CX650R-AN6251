// Native 32U4 register mock. Use matching mock and sketch directories on -I.
// Tests only electrical command outputs, never controller internals.
#include "TEAC6251_v13.ino"
#include <cstdio>
#include <cstdlib>
#include <cstdint>

namespace v7test {
constexpr uint8_t rev=8, fwd=16, halt=4, pauseKey=32;
const char* stepName="startup";
int sampleCount=0, foreground=0;
unsigned phase=0;
bool uninterrupted=false, winding=false;
uint8_t direction=0;
int width=0;
bool playOn(){return !(PORTF & 0x80);}
bool revOn(){return !(PORTB & 0x04);}
bool stopOn(){return !(PORTF & 0x40);}
bool pauseOn(){return !(PORTB & 0x40);}
bool ffOn(){return !(PORTF & 0x10);}
bool rwOn(){return !(PORTB & 0x08);}
bool playing(uint8_t cmd){return playOn() && (revOn()==(cmd==rev));}
void check(bool ok,const char* test) {
 if(ok)return;
 std::fprintf(stderr,"v8extra FAIL %s: %s, initial=%s width=%d ticks=%d t=%lu.%d keys=0x%02x PORTB=0x%02x PORTF=0x%02x\n",
  stepName,test,direction==rev?"REV":"FWD",width,sampleCount,(unsigned long)t,int(phase)*25,
  int(k),int(PORTB),int(PORTF));
 std::abort();
}
void outputs() {
 check(int(playOn())+int(stopOn())+int(ffOn())+int(rwOn())+int(pauseOn())==1,
       "expected exactly one of STOP, PAUSE, D-PLAY, FF, REW");
 if(!winding)check(!ffOn() && !rwOn(),"unexpected FF/REW");
 if(uninterrupted)check(playOn() && !stopOn(),"direction change disturbed D-PLAY/STOP");
}
void inputs(uint8_t keys) {
 k=keys;
 PINB=uint8_t(255^((jumper?2:0)|(keys&64?16:0)|(keys&128?32:0)));
 PINE=(keys&32)?0xbf:255;
 PIND=uint8_t(0xff ^ ((keys&fwd?0x80:0)|(keys&halt?0x10:0)|(keys&1?2:0)|(keys&2?1:0)));
 PINC=uint8_t(0xff ^ (keys&rev?0x40:0));
}
void tick(uint8_t keys=0,bool runLoop=true) {
 inputs(keys);
 TIMER3_COMPB_vect();
 ++sampleCount;
 if(sampleCount>=3200*4)outputs();
 if(++phase==4){
  phase=0; ++t;
  if(runLoop){loop();++foreground;}
 }
 if(sampleCount>=3200*4)outputs();
}
void ticks(int count,uint8_t keys=0,bool runLoop=true) {
 for(int i=0;i<count;++i)tick(keys,runLoop);
}
void ms(int count,uint8_t keys=0){ticks(4*count,keys);}
void resetViaStop(){
 stepName="STOP and idle";
 // Deliberately no Timer1 interrupt. Test STOP via the ordinary input path.
 ms(30,halt);check(stopOn(),"STOP input missed");
 ms(550);check(stopOn(),"unexpected restart");
}
void prepare(uint8_t start) {
 direction=start;
 resetViaStop();
 stepName="play key";
 ms(60,start);
 ms(450);check(playing(start),"physical play key did not select direction");
}
void testDirection(uint8_t start) {
 uint8_t opposite=start==rev?fwd:rev;
 int pulseCases=0;
 for(int offset=0;offset<4;++offset)for(int n=1;n<=12;++n) {
  width=n;prepare(start);
  stepName="opposite pulse";
  ticks(offset);
  uninterrupted=true; ticks(n,opposite);
  ms(5);
  if(n<4)check(playing(start),"spike shorter than four samples interrupted playback");
  else check(playing(opposite),"direction change did not change CAP");
  ms(330);
  check(playing(n<4?start:opposite),"direction failed to hold");
  ms(40);
  check(playing(n<4?start:opposite),"qualified request lost or false reversal");
  ticks((4-phase)%4);uninterrupted=false;++pulseCases;
 }
 width=4;
 prepare(start);
 stepName="no foreground during pulse";
 uninterrupted=true; ticks(8,0,false);ticks(4,opposite,false);ticks(8,0,false);ms(5);
 check(playing(opposite),"four-sample request between loop calls missed");
 ms(400);check(playing(opposite),"latched request not executed");uninterrupted=false;
 prepare(start);
 stepName="latched request preempted by STOP";
 ticks(4,opposite,false);TIMER1_CAPT_vect();check(stopOn(),"STOP ISR failed");
 ms(500);check(stopOn(),"stored pulse replayed after STOP");
 prepare(start);
 stepName="nonconsecutive glitches";
 for(int offset=0;offset<4;++offset){
    ticks(offset);
    for(int i=0;i<30;++i){ticks(3,opposite);ticks(1);}
    ms(450);check(playing(start),"nonconsecutive samples accumulated");
    ticks((4-phase)%4);
 }
 prepare(start);
 stepName="brief wind conflict";
 ticks(8,3,false);ticks(4,0,false);ms(50);check(stopOn(),"missed simultaneous FF and REW");
 prepare(start);
 stepName="brief REC";
 ticks(4,64,false);ticks(4,0,false);ms(50);check(stopOn(),"missed brief REC");
 prepare(start);
 stepName="same-direction pulse";
 ticks(4,start);ms(450);check(playing(start),"same direction changed playback");
 prepare(start);
 stepName="conflicting directions";
 ms(60,fwd|rev);check(stopOn(),"both directions must cancel playback");
 ms(620);check(stopOn(),"stale request after conflict");
 prepare(start);
 stepName="STOP with opposite input";
 ms(30,opposite|halt);ms(600,opposite);
 check(stopOn(),"STOP failed to suppress held input");
 ms(600);check(stopOn(),"release started motor");
 prepare(start);
 stepName="long opposing key";
 uninterrupted=true;ms(100,opposite);check(playing(opposite),"held request failed");
 ms(1500,opposite);check(playing(opposite),"held input did not latch correctly");
 ms(500);check(playing(opposite),"release changed selected direction");uninterrupted=false;
 prepare(start);
 stepName="pause";
 ms(60,pauseKey);ms(500);check(pauseOn(),"pause did not latch");
 ms(60,start);ms(500);check(playing(start),"play failed after pause");
 for(int capture=0;capture<2;++capture)for(int pause=0;pause<=190;pause+=10) {
  resetViaStop();
  stepName=capture?"captured STOP in wind guard":"sampled STOP in wind guard";
  winding=true;
  ms(60,start==fwd?2:1);ms(200);
  check(start==fwd?ffOn():rwOn(),"wind command failed");
  ms(60,opposite);ms(pause);
  check(stopOn(),"wind-to-play guard missing");
  winding=false;
  if(capture)TIMER1_CAPT_vect();
  else ms(1,halt);
  check(stopOn(),"STOP failed to clear motion");
  ms(600);check(stopOn(),"stale restart after STOP");
 }
 resetViaStop();stepName="wind guard baseline";
 winding=true;ms(60,start==fwd?2:1);ms(200);
 check(start==fwd?ffOn():rwOn(),"wind missing");
 ms(60,opposite);check(stopOn(),"guard missing");
 winding=false;ms(500);check(playing(opposite),"wind-to-play guard never completed");
 prepare(start);stepName="held across STOP and release";
 ms(30,opposite);ms(40,halt|opposite);ms(1450,opposite);
 check(stopOn(),"held direction restarted after cancellation");
 ms(550);ms(60,opposite);ms(500);
 check(playing(opposite),"fresh press failed after release");
 std::printf("PASS %s: %d pulse/phase cases, 40 STOPs in guard, loop gap, spikes, long holds, conflict, pause, fresh rearm\n",start==rev?"REV":"FWD",pulseCases);
}
void run(){
 t=0;jumper=true;inputs(0);setup();TIFR1=0;
 ms(3200);check(stopOn(),"not STOP on boot");
 testDirection(fwd);testDirection(rev);
 std::printf("PASS %d sampler calls and %d foreground calls\n",sampleCount,foreground);
}
}
int main(){v7test::run();return 0;}
