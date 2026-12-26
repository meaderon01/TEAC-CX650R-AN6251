// v1.3 host timing and interlock tests. Outputs are checked at the
// MCU latches after every interrupt sample and foreground loop.
// Model each tab independently and follow the actual DIR output.
#ifdef NDEBUG
#error Leave assertions enabled
#endif
#include "TEAC6251_v13.ino"
#include "init.h"
#include <cstdio>
#include <initializer_list>

namespace {
constexpr int REW_KEY=1, FF_KEY=2, HALT=4, BACK=8, FORWARD=16, HOLD=32, WRITE=64;
bool tabA,tabB;
unsigned long samples;
bool wasWriting;
bool recording(){return !(PORTF&32);} // 14
bool reverseSide(){return !(PORTB&4);} // 15
bool play(){return !(PORTF&128);}     // 17
bool stop(){return !(PORTF&64);}      // 19
bool pauseMode(){return !(PORTB&64);} // 12
bool writable(){return reverseSide()?tabB:tabA;}

void verify(){
  ++samples;
  assert(int(stop())+play()+pauseMode()+!(PORTF&16)+!(PORTB&8)==1);
  if(recording()){
    wasWriting=true;
    assert((PINB&32) && writable() && jumper && (play()||pauseMode()));
  }
}
void inputs(int keys){
  const bool allowed=writable();
  const bool old=PINB&32;
  if((keys&HALT) && !(k&HALT))TIMER1_CAPT_vect();
  levels(keys|(allowed?0:128));
  if(old!=allowed)PCINT0_vect();
}
void tick(int keys=0){
  inputs(keys);
  for(int i=0;i<4;i++){TIMER3_COMPB_vect();verify();}
  ++t;loop();verify();
}
void run(int duration,int keys=0){while(duration-->0)tick(keys);}
void press(int key){run(65,key);run(550);}
void boot(bool a=true,bool b=true,int prior=FORWARD,uint32_t origin=0,int held=0){
  fresh();panel=Panel();enabled=false;stopEdge=virtualKey=0;stops=0;
  hardLock=false;d4Active=false;PORTB=PORTF=DDRB=DDRF=0;PCIFR=0;
  tabA=a;tabB=b;jumper=true;levels(a?0:128);
  t=origin-5;setup();TIFR1=0;wasWriting=false;
  run(2700,held);
  if(prior==BACK){press(BACK);press(HALT);}
  assert(stop() && reverseSide()==(prior==BACK) && !wasWriting);
}
void checkActive(int key,bool sideB){
  assert(recording() && reverseSide()==sideB);
  assert(key==HOLD ? pauseMode() : play());
}

void windTiming(){
  for(int prior:{FORWARD,BACK})for(int wind:{FF_KEY,REW_KEY})
  for(int dest:{FORWARD,BACK})for(bool wraps:{false,true}){
    // Make millis() roll over 100 ms after the accepted request.
    const uint32_t elapsed=2700u+(prior==BACK?1230u:0u)+615u+13u;
    boot(true,true,prior,wraps?0u-elapsed-100u:0u);
    press(wind);
    run(12,dest);
    assert(reverseSide()==(prior==BACK));
    assert(wind==FF_KEY ? !(PORTF&16) : !(PORTB&8));
    tick(dest); // debounce complete
    for(int offset=0;offset<242;++offset){
      assert(stop() && !play() && !wasWriting && reverseSide()==(dest==BACK));
      tick();
    }
    assert(play() && !stop() && reverseSide()==(dest==BACK) && !wasWriting);
    if(wraps)assert(t==142);
  }
  for(int offset:{0,1,120,240,241}){
    boot();press(FF_KEY);run(13,BACK);run(offset);tick(HALT);run(650);
    assert(stop() && !wasWriting);
  }
  puts("PASS DIR at acceptance, STOP and D-PLAY through +241 ms, play at +242 ms. Both starting directions, FF/REW, both destinations, rollover and STOP.");
}

// The direct fixture can pull pin 10 LOW on its own. The simplified deck
// model combines the raw REC contact with a PLAY or PAUSE signal (TIMER off).
// A physical REC-only lead is invisible to the firmware on the gated path.
enum Fixture { DIRECT, GATED };
int socketKeys(Fixture fixture,int physical){
  if(fixture==GATED && !(physical&(FORWARD|BACK|HOLD)))return physical&~WRITE;
  return physical;
}
void confirmed(int partner){
  run(300,WRITE|partner);
  assert(!wasWriting);
  run(99,partner);
  assert(!wasWriting);
  run(101,partner);
}

void gestureMatrix(){
  unsigned count=0,permitted=0;
  for(int prior:{FORWARD,BACK})for(int dest:{FORWARD,BACK,HOLD})
  for(bool a:{false,true})for(bool b:{false,true})
  for(Fixture fixture:{DIRECT,GATED})for(int first:{dest,WRITE})
  for(int lead:{0,1,11,12,13,35,60,125,400,999,1750,1999}){
    const bool sideB=(dest==HOLD?prior:dest)==BACK;
    const bool allow=sideB?b:a;
    boot(a,b,prior);
    run(lead,socketKeys(fixture,first));
    assert(!wasWriting);
    if(first==dest && lead>=35 && dest!=HOLD)
      assert(play() && reverseSide()==sideB);
    run(250,WRITE|dest);
    assert(!wasWriting);
    run(99,dest);
    assert(!wasWriting);
    run(101,dest);
    if(allow){
      checkActive(dest,sideB);
      run(150);checkActive(dest,sideB);
      ++permitted;
    }else {
      assert(!wasWriting);
      // A tab restored with one key still held cannot revive a rejected gesture.
      tabA=tabB=true;
      run(300,dest);confirmed(dest);run(400);
      assert(!wasWriting);
    }
    ++count;
  }
  printf("PASS %u gesture cases (%u permitted, %u blocked), either order, direct and gated D8, both prior sides, four tab pairs, FWD/REV/PAUSE.\n",count,permitted,count-permitted);
}

void timingLimits(){
  for(int dest:{FORWARD,BACK,HOLD}){
    for(int first:{dest,WRITE}){
      for(int lead:{2000,2001,3300,17000}){
        boot();run(lead,first);confirmed(dest);confirmed(dest);
        run(11);confirmed(dest);assert(!wasWriting);
        run(550);confirmed(dest);checkActive(dest,dest==BACK);
      }
      for(int overlap:{1,40,100,249,2000,2001,5000}){
        boot();run(350,first);run(overlap,WRITE|dest);
        run(300,dest);run(500);assert(!wasWriting);
      }
      for(int overlap:{251,500,1300,1999}){
        boot();run(700,first);run(overlap,WRITE|dest);
        assert(!wasWriting);run(200,dest);checkActive(dest,dest==BACK);
      }
      for(uint32_t wrap:{1u,350u,500u,650u,725u}){
        boot(true,true,FORWARD,0u-2700u-wrap);
        run(350,first);confirmed(dest);checkActive(dest,dest==BACK);
      }
      // Debounced presses must still be simultaneous for 250 continuous ms.
      boot();run(350,first);run(180,WRITE|dest);run(4,first);
      run(180,WRITE|dest);run(300,dest);run(500);assert(!wasWriting);
    }
  }
  puts("PASS 2 s first-visible-key and overlap timeouts, 250 ms overlap minimum, held retry lockout, fresh press, interrupted overlap and millis rollover.");
}

void stuckAndInterrupted(){
  for(int dest:{FORWARD,BACK,HOLD}){
    for(Fixture fixture:{DIRECT,GATED}){
      // A permanently closed REC contact cannot supply the required
      // release edge while the partner is still held.
      for(int alone:{0,100,4000}){
        boot();
        for(int hold:{100,300,1000,2700}){
          run(alone,socketKeys(fixture,WRITE));run(hold,WRITE|dest);
          run(550,socketKeys(fixture,WRITE));
          assert(!wasWriting);
        }
      }
      for(int release:{0,WRITE}){
        boot();run(400,WRITE|dest);run(400,socketKeys(fixture,release));
        run(500);assert(!wasWriting);
      }
      // A long hidden REC-only lead on the stock gate has no visible
      // electrical start time. Intentional REC release is still necessary.
      if(fixture==GATED){
        boot();run(4500,socketKeys(fixture,WRITE));confirmed(dest);
        checkActive(dest,dest==BACK);
      }
    }
    for(int held:{WRITE,dest,WRITE|dest}){
      boot(true,true,FORWARD,0,held);confirmed(dest);
      run(500);assert(!wasWriting);
    }
    // A brief release, missing partner, direction swap, wind or PAUSE
    // substitution during confirmation must not commit a pending write.
    for(int gap:{0,1,20,75,95}){
      for(int other:{0,WRITE|dest,FF_KEY,REW_KEY,dest==FORWARD?BACK:FORWARD,dest==HOLD?BACK:HOLD}){
        if(!gap && other==(WRITE|dest))continue;
        boot();run(350,WRITE|dest);run(gap,dest);run(30,other);
        run(450,dest);run(400);assert(!wasWriting);
      }
    }
  }
  for(int dir:{FORWARD,BACK}){
    const int opposite=(dir==FORWARD?BACK:FORWARD);
    // A request generated by the deck at tape end can resemble a
    // PLAY key. Model a held REC contact gated by that direction pulse.
    for(int duration:{1,25,200,300,1500}){
      boot();press(dir);assert(play());
      run(2500,socketKeys(GATED,WRITE));
      run(duration,socketKeys(GATED,WRITE|opposite));
      run(500,socketKeys(GATED,WRITE));assert(!wasWriting);
    }
  }
  puts("PASS gated direction pulses during playback with a stuck REC contact.");
  puts("PASS stuck REC, visible keys held at startup, hidden REC lead, simultaneous release, wrong order, lost partner and conflicting commands.");
}

void playbackCases(){
  for(int dir:{FORWARD,BACK}){
    const int opposite=dir==FORWARD?BACK:FORWARD;
    // Same-side punch-in needs a fresh press. The opposing input also
    // carries automatic turns, so it cannot arm a write during playback.
    for(int first:{dir,WRITE}){
      boot();press(dir);run(400,first);confirmed(dir);
      checkActive(dir,dir==BACK);
      boot();press(dir);run(400,first==dir?opposite:WRITE);
      confirmed(opposite);run(400);assert(!wasWriting);
    }
    // A short transition of the sensed tab after PLAY selects a new
    // direction must not invalidate a writable side or let stale HIGH
    // from a writable side permit erasure of the protected side.
    for(bool next:{false,true})for(int delay:{0,1,10,20,30,34,35,36}){
      boot(!next,!next,dir);
      run(13,opposite);assert(reverseSide()==(opposite==BACK));
      run(delay,opposite);
      tabA=tabB=next;
      run(100,opposite);confirmed(opposite);
      // Once the 35 ms settlement interval expires, a LOW must
      // latch. Its return cannot enable REC for this same key hold.
      if(next && delay<35)checkActive(opposite,opposite==BACK);
      else assert(!wasWriting);
    }
  }
  puts("PASS same-side punch-in, opposing PLAY blocked as a new record partner, tab changes before and after the 35 ms settling boundary.");
}

// Inject a complete D9 inhibit pulse before the foreground can observe
// the change. Both edges invoke the real pin-change handler.
void tabPulse(int keys){
  levels(keys|128);PCINT0_vect();verify();
  levels(keys);PCINT0_vect();verify();
}
void protection(){
  unsigned stopsTested=0,pulses=0;
  for(int prior:{FORWARD,BACK})for(int dest:{prior,HOLD}){
    for(int offset:{1,30,125,249,250,275,299,300,301,340,390,398}){
      boot(true,true,prior);run(100,WRITE);
      run(offset<300?offset:300,WRITE|dest);
      if(offset>300)run(offset-300,dest);
      tabPulse(offset>300?dest:WRITE|dest);
      if(offset<300)run(300-offset,WRITE|dest);
      run(250,dest);run(550);assert(!wasWriting);
      confirmed(dest);checkActive(dest,prior==BACK);
      ++pulses;
    }
    // Last overlap sample, then a protection pulse before loop().
    boot(true,true,prior);run(30,WRITE);run(249,WRITE|dest);
    inputs(WRITE|dest);
    for(int i=0;i<4;++i){TIMER3_COMPB_vect();verify();}
    tabPulse(WRITE|dest);++t;loop();verify();
    run(300,dest);run(500);assert(!wasWriting);
    ++pulses;
    // Restoring the current side during the initial REC lead must
    // not automatically arm it.
    for(int offset:{1,50,125,199}){
      boot(true,true,prior);run(offset,WRITE);
      tabA=tabB=false;tick(WRITE);tabA=tabB=true;
      run(200-offset,WRITE);confirmed(dest);
      assert(!wasWriting);++pulses;
    }
  }
  for(int dest:{FORWARD,BACK,HOLD})for(int first:{dest,WRITE}){
    for(int offset=0;offset<500;++offset){
      boot();
      for(int i=0;i<610;++i){
        int key=i<100?first:i<400?(WRITE|dest):dest;
        tick(key|(i==offset?HALT:0));
      }
      run(500);assert(!wasWriting);++stopsTested;
    }
    boot();run(200,first);confirmed(dest);checkActive(dest,dest==BACK);
    tabA=tabB=false;tick();assert(stop()&&!recording());
    tabA=tabB=true;run(500);assert(!recording());
  }
  printf("PASS %u STOP offsets and %u inhibit cases including the last overlap sample, between-sample pulses and return of permission. Active permit loss stops REC.\n",stopsTested,pulses);
}
}
int main(){
  windTiming();
  gestureMatrix();
  timingLimits();
  stuckAndInterrupted();
  playbackCases();
  protection();
  printf("PASS %lu additional GPIO snapshots for v1.3 timing and protection.\n",samples);
}
