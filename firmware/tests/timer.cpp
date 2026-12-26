// v1.3. Run actual application code with native mocked GPIO, 4 kHz timer,
// active-low gate return and selectable tab switch. No hardware connected.
#ifdef NDEBUG
#error Checks require assertions
#endif
#include "TEAC6251_v13.ino"
#include "init.h"
#include <cstdio>
#include <initializer_list>
namespace timer13=TimerStart;
constexpr int RWind=1,FFwd=2,S=4,B=8,F=16,P=32,R=64;
int side,position,pulses,tm1,tm2,edge1,edge2,delay1,delay2;
bool tabA,tabB,oldPC7,wrote,played,stuck,hold,permitted,fastRise;
int pulseWidth;
uint32_t msWritten,snapshots=0;
bool gate(){return PORTC&128;}
bool rev(){return !(PORTB&4);}
bool rec(){return !(PORTF&32);}
bool play(){return !(PORTF&128);}
bool stop(){return !(PORTF&64);}
bool tab(){return rev()?tabB:tabA;}
void inspect(){
 ++snapshots;
 assert((DDRC&128) && !(DDRC&64));
 assert(int(stop())+int(play())+!(PORTB&64)+!(PORTB&8)+!(PORTF&16)==1);
 if(gate())assert(stop()&&!rec());
 if(rec()){
  assert(play() && (PINB&32) && tab() && !gate() && jumper && permitted);
  if(!wrote)msWritten=t;
  wrote=true;
 }
 if(play())played=true;
}
void reset(int dir=F,int timer=0,int tabs=3,int resetFlags=1,bool jp=true,uint32_t origin=0){
  side=dir; position=timer;tabA=tabs&1;tabB=tabs&2;oldPC7=wrote=played=stuck=hold=permitted=fastRise=false;
  tm1=tm2=edge1=edge2=pulses=pulseWidth=0;delay1=17;delay2=16;
  fresh();panel=Panel();enabled=false;stopEdge=virtualKey=0;stops=0;d4Active=false;
  PORTC=DDRC=PORTB=PORTF=DDRB=DDRF=0;
  PCIFR=0;jumper=jp;levels(tabA?0:128);savedReset=resetFlags;t=origin-5;incoming=-1;
  setup();TIFR1=0;assert(!gate()&&stop()&&!rec());
}
void drive(int key=0){
  // TM1 = record, TM2 = selected direction, S902 and U616 modeled here.
  if(gate()){
    if(!oldPC7){++pulses;pulseWidth=0;}
    ++pulseWidth;
    if(position==2 && (!fastRise||pulseWidth>6)){tm1=1;edge1=delay1;}
    if(position){tm2=1;edge2=delay2;}
  }else{
    if(!hold && --edge1<=0)tm1=0;
    if(!hold && --edge2<=0)tm2=0;
  }
  oldPC7=gate();
  if(tm2)key|=side;
  if((tm1||stuck)&&(key&(F|B|P)))key|=R;
  bool prev=(PINB&32)!=0;
  if((key&S)&&!(k&S))TIMER1_CAPT_vect();
  levels(key|(tab()?0:128));
  if(prev!=tab())PCINT0_vect();
}
void tick(int key=0){
  drive(key);
  for(int j=0;j<4;++j){TIMER3_COMPB_vect();inspect();}
  ++t;loop();inspect();
}
void step(int n,int keys=0){while(n-->0)tick(keys);}
void dry(){assert(!wrote&&!played&&stop()&&!gate());}
void checkPlayback(int d){
 assert(!gate() && pulses==2 && played && play() && !rec() && !wrote && rev()==(d==B));
}
void checkRec(int d){
 assert(!gate() && pulses==2 && played && play() && wrote && rec() && rev()==(d==B));
}
void checkMatrix(){
 int n=0,writes=0,fallback=0;
 for(int d:{F,B})for(int sw:{0,1,2})for(int tabs=0;tabs<4;++tabs)
 for(int dt:{2,17,67})for(int ds:{2,16,67})for(bool delayed:{false,true}){
  reset(d,sw,tabs);delay1=dt;delay2=ds;fastRise=delayed;
  permitted=sw==2 && (tabs&(d==F?1:2));
  step(3500);
  if(sw==0){dry();assert(pulses==1);}
  else if(permitted){checkRec(d);++writes;}
  else{
    checkPlayback(d);
    if(sw==2)++fallback;
    tabA=tabB=true;step(520);checkPlayback(d);
    step(45,24-d);step(620);checkPlayback(24-d);
  }
  ++n;
 }
 printf("PASS %d boot cases, %d recordings and %d protected REC to PLAY cases. Both directions, all tab pairs, OFF/PLAY/REC, delayed command and unequal release tails, no accidental punch-in.\n",n,writes,fallback);
}
void coldCycles(){
 for(int d:{F,B}){
  for(int pass=0;pass<3;pass++){
   reset(d,2,3,1,true,pass==2?0xfffffb00UL:0);
   permitted=true;step(3500);checkRec(d);
   step(100,S);step(6000);assert(stop()&&!rec()&&pulses==2);
  }
  reset(d,0);step(3400);dry();position=2;
  step(1000,S);step(4000,S|P);step(1000,S);step(2800);
  dry();assert(pulses==1);
  // U616's gate makes this hidden mechanical fault indistinguishable
  // from a real REC timer pattern. Document and regression-test the limit.
  for(int tabs:{0,3}){
   reset(d,1,tabs);stuck=true;permitted=tabs!=0;step(3400);
   if(tabs)checkRec(d);else checkPlayback(d);
  }
 }
 puts("PASS repeat cold starts, millis rollover, STOP with switch unchanged, former gesture inactive. Verified known stuck-REC ambiguity with and without a writable tab.");
}
void checkFaults(){
 for(int f:{0,2,3,4,5,8,9,16,32,255}){
  reset(F,2,3,f);step(3400);dry();assert(!pulses);
 }
 reset(F,2,3,1,false);step(3400);dry();assert(!pulses);
 for(int v=1;v<128;v++){
  reset(F,2);step(2400,v);step(1200);dry();assert(!pulses);
 }
 for(int d:{F,B}){
  reset(d,2);step(2220);hold=true;step(1800);dry();hold=false;step(400);dry();
  reset(d,2);step(2300);side=24-d;step(1500);dry();
  reset(d,2);step(2300);position=1;step(1500);dry();
  reset(d,1);step(2300);position=2;step(1500);dry();
  reset(d,2);step(2120);assert(gate());jumper=false;tick();assert(!gate());jumper=true;step(1100);dry();
  reset(d,2);step(2120);assert(gate());
  for(int j=0;j<510;j++)TIMER3_COMPB_vect();
  assert(hardLock&&!gate());step(1100);dry();
  reset(d,2);step(2120);incoming='f';step(1100);dry();
  reset(d,2);step(2230);reset(d,2,3,4);step(3400);dry();
  reset(d,2);step(2520);reset(d,2,3,8);step(3400);dry();
  reset(d,2);step(2200);step(10,24-d);step(1450);dry();
 }
 puts("PASS reset causes, 127 startup key masks, stuck lines, mismatched switch responses, RUN loss, stall, serial cancel and interrupted probes.");
}
void stress(){
 int stopTests=0,tabTests=0;
 for(int d:{F,B}){
  reset(d,2);permitted=true;step(3200);checkRec(d);
  auto start=msWritten;
  assert(start>2600 && start<2900);
  for(unsigned off=2015;off<=start;off++){
    reset(d,2);step(off-1);
    TIMER1_CAPT_vect();assert(!gate()&&!rec());step(3200-off);dry();stopTests++;
  }
  for(unsigned off=start-98;off<start;off++)for(int wp=0;wp<3;wp++){
    reset(d,2);step(off);assert(timer13::stage==timer13::CHECK_TAB);
    if(wp==0)PCINT0_vect();
    if(wp==1){levels(128);TIMER3_COMPB_vect();levels(0);}
    if(wp==2){PCIFR=1;tick();PCIFR=0;}
    step(600);dry();++tabTests;
  }
  reset(d,2);permitted=true;step(3200);checkRec(d);
  PCINT0_vect();assert(stop()&&!rec());step(850);assert(!rec());
  reset(d,2);permitted=true;step(3200);checkRec(d);
  tabA=tabB=false;tick();assert(stop()&&!rec());tabA=tabB=true;step(1000);assert(stop()&&!rec());
  for(int a:{0,1})for(int b:{0,1}){
   reset(d,2,a+2*b);permitted=(d==F?a:b);step(3200);
   if(!permitted){checkPlayback(d);continue;}
   checkRec(d);
   step(45,24-d);step(650);
   if(d==F && b)assert(rec()&&rev()&&play());
   else assert(!rec()&&stop());
  }
 }
 printf("PASS %d STOP offsets through first REC, %d qualification interruptions, active tab loss, protected reversal, writable A to B and end of B.\n",stopTests,tabTests);
}
int main(){
 checkMatrix();coldCycles();checkFaults();stress();
 printf("PASS %lu timer GPIO snapshots, native digital model. No hardware connected.\n",(unsigned long)snapshots);
}
