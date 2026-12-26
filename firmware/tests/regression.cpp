#include "TEAC6251_v13.ino"
#include "init.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
uint8_t pins(){
 return (!(PORTB&64)?1:0)|(!(PORTB&4)?4:0)|(!(PORTF&128)?8:0)|(!(PORTF&64)?16:0)|(!(PORTF&32)?2:0)|(!(PORTF&16)?64:0)|(!(PORTB&8)?128:0);
}
void init(uint32_t born=0){
 panel=Panel(); enabled=false;stopEdge=virtualKey=0; stops=0;d4Active=false;
 DDRB=DDRF=0;PORTB=0xb3;PORTF=0x0f;jumper=true;PIND=0xff;t=born-5;k=0;
 fresh();setup();TIFR1=0;
 assert(TIMSK1==32&&TCCR1B==129&&pins()==16&&DDRF==240&&DDRB==76);
}
void tick(uint32_t stamp,uint8_t key=0){
 t=stamp;levels(key);
 loop();
 assert(pins()==panel.lows());
 assert((PORTB&0xb3)==0xb3 && (PORTF&0x0f)==0x0f);
 int sel=pins()&(1|8|16|64|128);assert(sel && !(sel&(sel-1)));
}
void press(uint32_t stamp,uint8_t key){
 tick(stamp,key); tick(stamp+12,key); tick(stamp+60);tick(stamp+72);
}
uint8_t expected(uint8_t key){return key==1?128:key==2?64:key==8?12:key==16?8:16;}
bool socket6(bool ff_n,bool rw_n,bool s901_13,bool u601_1,bool q609,bool stop_key_n){
 bool u614_6=!(ff_n&&rw_n),u617_3=!u614_6,u603_3=!(u617_3&&s901_13);
 bool u601_4=!(u603_3||u601_1),u601_10=!(u601_4||q609);
 return !(!stop_key_n||u601_10);
}
int main(){
 for(int w:{1,2})for(int comb=0;comb<16;comb++){
  bool q=comb&4,stop_n=comb&8;
  assert(socket6(w!=2,w!=1,comb&1,comb&2,q,stop_n)==(stop_n&&q));
 }
 puts("32 wind truth combinations: STOP follows Q609 unless manual STOP");
 for(int move:{1,2,8,16}){
  for(uint32_t base:{0u,0xffffe000u}){
   init(base);tick(base+300);tick(base+2350);tick(base+2900);press(base+3000,move);
   assert(pins()==expected(move));
   for(int i=3100;i<3603100;i+=10){tick(base+i);assert(pins()==expected(move));}
   // emulate brief STOP after digitalRead and before next sample
   TIMER1_CAPT_vect();assert(pins()==(16|(move==8?4:0)));
   tick(base+3603100);assert(stops==1&&panel.mode==STOPPED);
   tick(base+3603120);tick(base+3603800);assert(panel.mode==STOPPED);
  }
  init();tick(2800);tick(2900);tick(3000,move);tick(3020,move);
  tick(3100,move|4);tick(3200,move);tick(6800,move);assert(panel.mode==STOPPED);
  tick(7100);tick(7120);press(7200,move);assert(pins()==expected(move));
  jumper=false;tick(7400);jumper=true;press(8000,move);assert(!enabled&&panel.mode==STOPPED);
 }
 puts("FWD REV FF REW: one hour each, normal and rollover, between-poll capture, held command, lockout passed");
 for(int from:{1,2,8,16})for(int to:{1,2,8,16})if(from!=to){
   if(from>=8 && to>=8)continue;
   for(int p=0;p<=350;p++){
    init();tick(2200);tick(2500);press(3000,from);tick(3200,to);tick(3212,to);
    assert(panel.mode==STOPPED&&panel.pending!=STOPPED);
    TIMER1_CAPT_vect();tick(3212+p);tick(4000);tick(4100);
    assert(panel.mode==STOPPED&&panel.pending==STOPPED);
   }
   init();tick(2200);tick(2500);press(3000,from);press(3200,to);
   const int expectedWait=(from<=2 && to>=8)?242:350;
   tick(3212+expectedWait-1);assert(panel.mode==STOPPED);tick(3212+expectedWait);assert(pins()==(expected(to)|((from==8 && to<=2)?4:0)));
 }
 puts("10 wind changes, 3510 STOP interruptions passed");
 for(int start:{0,1,2,8,16,32})for(int c=0;c<256;c++){
  init();tick(2200);tick(2500);press(3000,start);press(3200,c);tick(4000);
  int mask=c&(1|2|8|16);
  if((c&4) || ((c&64) && !(c&(8|16|32))) || (mask&(mask-1)))assert(panel.mode==STOPPED&&panel.pending==STOPPED);
 }
 puts("1536 key/initial-state cases passed");
 init();tick(2200);tick(2500);press(3000,8);press(3200,4);press(4000,2);assert(pins()==68);
 press(4300,32);assert(pins()==68);press(4600,1);tick(5100);assert(pins()==132);
 TIFR1=32;tick(5110);TIFR1=0;tick(6000);assert(pins()==20);
 init();tick(0,1);tick(15000,1);assert(panel.mode==STOPPED);tick(15050);tick(15150);
 incoming='w';tick(15200);tick(15220);assert(pins()==64);tick(15260);tick(15280);
 incoming='s';tick(15300);assert(pins()==16 && stops==0);
 puts("CAP retained, pause in wind, pending capture flag, held-at-boot, serial controls passed");
}
