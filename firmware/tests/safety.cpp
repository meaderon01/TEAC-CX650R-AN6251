#include "TEAC6251_v13.ino"
#include "init.h"
#include <cstdio>
#include <initializer_list>
void init(uint32_t start=5){
  fresh();panel=Panel();enabled=false;stopEdge=virtualKey=0;stops=0;d4Active=false;
  DDRB=DDRF=0;PORTB=0xb3;PORTF=0x0f;jumper=true;k=0;t=start-5;
  setup();TIFR1=0;
  assert(!(DDRD&8) && !(PORTD&8) && TIMSK3==4 && OCR3A==499 && OCR3B==249);
}
void hold(int ms,int key=0){
  levels(key);
  for(int i=0;i<ms;i++){
    for(int j=0;j<4;j++)TIMER3_COMPB_vect();
    ++t;loop();
    assert(!(PORTD&8));
  }
}
void stopped(){
  assert((PORTB&72)==72 && (PORTF&0xf0)==0xb0);
}
bool motionEnabled(){assert(!(DDRD&8));return ready && !hardLock && heartbeat;}
int main(){
  for(int key=0;key<256;key++){
    init();hold(2115,key);stopped();assert(!motionEnabled());
    hold(1,key);stopped();assert(motionEnabled()==((key&127)==0));
    hold(1000,key);stopped();
    hold(100);stopped();hold(1);assert(motionEnabled());stopped();
  }
  for(unsigned stamp:{0u,0xfffffe10u}){
    init(stamp);hold(2115);assert(!motionEnabled());
    TIMER1_CAPT_vect();hold(100);assert(!motionEnabled());hold(2);assert(motionEnabled());
  }
  init();hold(2017);hold(98);hold(1,8);hold(100);assert(!motionEnabled());hold(1);assert(motionEnabled());
  for(int key:{1,2,4,8,16,32,64,128}){
    init();hold(2115);levels(key);TIMER3_COMPB_vect();levels(0);
    hold(1);assert(motionEnabled()==(key==128));stopped();
    hold(101);assert(motionEnabled());stopped();
  }
  init();hold(2600);hold(55,16);hold(100);
  assert(!(PORTF&128));for(int i=0;i<499;i++)TIMER3_COMPB_vect();
  assert(motionEnabled());TIMER3_COMPB_vect();
  stopped();assert(!motionEnabled());hold(1000);hold(100,8);assert(!motionEnabled());stopped();
  for(int key:{1,2,8,16,32}){
    init();hold(3000);hold(60,key);jumper=false;levels(0);
    TIMER3_COMPB_vect();stopped();assert(!motionEnabled());
    jumper=true;hold(3000);hold(100,key);stopped();assert(!motionEnabled());
    init();hold(3000);hold(60,key);
    init();stopped();assert(!motionEnabled());hold(3000,key);assert(!motionEnabled());stopped();
  }
  savedReset=8;init();hold(3000);hold(60,16);stopped();assert(!motionEnabled());
  savedReset=0;init();hold(3000);assert(motionEnabled());
  puts("PASS simulated WDRF lock and fresh reset");
  puts("PASS 256 boot combinations, 100 ms quiet interval with inter-poll glitches, rollover, resets, late STOP, 125 ms stall, D15 trip");
}
