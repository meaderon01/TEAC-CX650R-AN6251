#pragma once
// TEAC CX-650R | StockStop v1.3 | ATmega32U4-AU 5 V / 16 MHz
// AIO board with Pro Micro pin map. Select DIR before the wind-to-play delay.
// Hold REC and one PLAY or PAUSE in either order. After 0.25 s together,
// release REC alone and keep the partner down until REC is confirmed.
// Time limits apply at U608. REC alone may be invisible through U616.
// REC is active LOW at A2/PF5. Program off the deck with JP1 and JP2 open.
// JP2 joins A2 to U1.4. R15 is 1k from U1.4 to +5 V on the AIO.
// U1.16 -> U608.14. U1.13 stays grounded. U1.7 stays open. PC7 via added MOSFET to J1.20.
// U608.11 -> 1k -> D9, 47k D9 -> GND. HIGH permits the selected side.
// D8 is the deck's gated REC request. No USB record command. Timer REC follows the physical switch and selected tab.
// Manual REC + one PLAY or PAUSE. Release all keys to rearm after STOP.
// D15 open at boot locks STOP. Keep USB/ISP off the installed adapter.
// Application only, no bootloader. Existing stock tape-end circuitry required.
#include <Arduino.h>
#ifdef __AVR__
#include <avr/wdt.h>
uint8_t savedReset __attribute__((section(".noinit")));
// Runs before Arduino core initialization. Fall through to the next init stage.
extern "C" void earlyStop(void) __attribute__((naked,used,section(".init3")));
extern "C" void earlyStop(void) {
  savedReset=MCUSR;
  MCUSR=0;
  wdt_disable();
  PORTC &= ~_BV(PC7);
  DDRC |= _BV(PC7);               // timer MOSFET off, keep PC6 intact
  PORTF=0xb0; // PF7 play high, PF6 stop low, PF5 REC high, PF4 FF high
  PORTB=0x4c; // PB6 pause, PB3 rewind, PB2 direction high
  DDRF=0xf0;
  DDRB=0x4c;
}
#else
uint8_t savedReset=0; // test harness
#endif
#include <avr/interrupt.h>
#include <util/atomic.h>
#if !defined(__AVR_ATmega32U4__) || F_CPU != 16000000UL
#error Select an ATmega32U4 at 5 V / 16 MHz
#endif
static_assert(A0==18 && A1==19 && A2==20 && A3==21 && MISO==14 && MOSI==16 && SCK==15,
              "Use the standard ATmega32U4 Pro Micro pin map");

// Set bit = active LOW, in socket order. IN 2,3,6,7,8,9,10,11.
enum Keys : uint8_t {
  K_RW=1, K_FF=2, K_STOP=4, K_REV=8, K_FWD=16, K_PAUSE=32, K_REC=64, K_INH=128
};

// In socket order: 12,14,15,17,19,20 (PC7 separately),22,23.
enum Outputs : uint8_t {
  PAS=1, REC_OUT=2, CAP=4, DPLY=8, STP=16, OUT_FF=64, OUT_RW=128
};
enum Mode : uint8_t { STOPPED, FWD, REV, FF, RW, PAUSED };
enum RecPhase : uint8_t { IDLE, BRAKING, SETTLING, VERIFYING, ACTIVE };
// U608 timing pads 5, 16 and 21 are left open on this adapter.
// Nominal CR2/CR3 at the midpoint of the 5 V threshold range (0.60 VCC).
// t = -R*C*ln(0.4). R673/C619 = 12k/22u, R674/C620 = 100k/22u.
// CR1 is a reset input with no precise switching point specified. Its
// conservative floor is covered by the longer cold-start lockout below.
constexpr uint16_t RESET_MS=260, CR2_MS=242, TIMER_MS=2016;
constexpr uint16_t DEBOUNCE_MS=12, GUARD_MS=350;
constexpr uint16_t DIR_SETTLE_MS=35, PERMIT_MS=100;
// The timer ISR samples the socket at 4 kHz. Gating on the deck can hide
// REC-only. Neither the timeout nor ordinary key release alone proves that
// the physical REC contact opened. Require D8 HIGH with the SAME key LOW.
constexpr uint8_t CHORD_MASK=K_REV|K_FWD|K_PAUSE;
constexpr uint16_t WINDOW_TICKS=2000U*4, OVERLAP_TICKS=250U*4;
enum Gesture : uint8_t { CLEAR_KEYS, FIRST_KEY, TOGETHER, RELEASED_REC, BLOCKED };
volatile Gesture gesture=BLOCKED;
volatile uint8_t allowedKeys=0, startMask=0, partner=0, idleTicks=0;
volatile uint16_t chordTicks=0;
volatile bool leadInhibit=false, watchPermit=false, recBusy=false;
volatile uint8_t proofKey=0, tabSettleTicks=0;
inline void blockGesture(){
  gesture=BLOCKED;
  idleTicks=0;
  chordTicks=0;
  partner=0;
  startMask=0;
  tabSettleTicks=0;
}
inline void resetGesture(){
  blockGesture();
  leadInhibit=false;
  gesture=CLEAR_KEYS;
}

struct Panel {
  Mode mode=STOPPED, pending=STOPPED, destination=STOPPED;
  RecPhase phase=IDLE;
  bool reverse=false, armed=false, guard=false, locked=true, timer=true;
  uint8_t last=0, initiating=0;
  uint32_t born=0, changed=0, haltAt=0, phaseAt=0;
  uint16_t waitMs=GUARD_MS;
  bool manualStart=false;

  void stop(uint32_t now) {
    blockGesture();
    if(mode!=STOPPED || pending!=STOPPED || phase!=IDLE){haltAt=now;guard=true;}
    waitMs=GUARD_MS;
    manualStart=false;
    mode=pending=destination=STOPPED;
    phase=IDLE;
    initiating=0;
    // No automatic retry on a held button or a returning tab signal.
    armed=false;
  }
  void enter(Mode m) {
    mode=m;
    if(m==FWD || m==REV)reverse=(m==REV);
  }
  void selectSide(uint32_t now) {
    // The tab selector on the deck (U617) follows DIR.
    reverse=(destination==REV);
    phaseAt=now;
    phase=SETTLING;
  }
  void protectedStart(Mode requested) {
    // AN6251 p.216, simultaneous REC + PLAY/PAUSE with inhibit.
    // Discard REC. The non-record transport command is still valid.
    phase=IDLE;
    destination=STOPPED;
    initiating=0;
    armed=manualStart=false;
    enter(requested);
  }
  void requestRecord(Mode m,uint8_t k,uint32_t now,bool inhibited) {
    const bool turn=(m==FWD && reverse)||(m==REV && !reverse);
    const bool already=phase==ACTIVE;
    if(guard || timer || pending!=STOPPED || mode==FF || mode==RW ||
       (!already && (mode==FWD || mode==REV) && m!=mode) ||
       (already && reverse && m==FWD)){
      stop(now);return;
    }
    armed=false;
    manualStart=!already;
    // A tab edge can arrive after the last overlap sample and before
    // the foreground accepts it. Recheck the interrupt latch here too.
    if(!already && !turn && (inhibited || leadInhibit)){
      protectedStart(m);return;
    }
    if(already && !turn){
      // Keep REC low while pausing and resuming the same side.
      enter(m);return;
    }
    destination=m;
    initiating=k;
    phaseAt=now;
    if(turn){
      // During record reversal release REC and stop before changing CAP.
      // An initial reverse start from rest can set CAP immediately.
      mode=STOPPED;
      if(already)phase=BRAKING;
      else selectSide(now);
    }else{
      // Same direction. A flying start can keep playing while checking.
      phase=VERIFYING;
    }
  }
  void checkRecord(uint8_t k,uint32_t now,bool inhibited) {
    // Manual starts require REC released and the partner held all the way
    // through the permission check. Automatic turns use a brief request.
    if(manualStart ? k!=initiating : (k & ~initiating)!=0){stop(now);return;}
    if(phase==BRAKING){
      if(now-phaseAt>=GUARD_MS)selectSide(now);
      return;
    }
    if(phase==SETTLING){
      if(now-phaseAt<DIR_SETTLE_MS)return;
      if(inhibited){
        if(manualStart)protectedStart(destination);
        else stop(now); // Never carry arming into a protected second side.
        return;
      }
      phase=VERIFYING;
      phaseAt=now;
      return;
    }
    if(inhibited){stop(now);return;}
    if(now-phaseAt>=PERMIT_MS){
      phase=ACTIVE;
      enter(destination);
      // A key released during qualification may now rearm.
      armed=(!k && now-changed>=DEBOUNCE_MS);
    }
  }
  void sample(uint8_t keys,uint32_t now,uint8_t quick=0) {
    if(locked && now-born>=RESET_MS)locked=false;
    if(timer && now-born>=TIMER_MS)timer=false;
    if(guard && now-haltAt>=waitMs)guard=false;
    const uint8_t k=keys & ~K_INH;
    const bool inhibited=keys & K_INH;
    // Releasing a lone, unpaired REC is a cancel, never a pending request.
    const bool abandoned=(last==K_REC && !k && armed && phase==IDLE && now!=changed);
    if(k!=last){last=k;changed=now;}
    const uint8_t move=k & (K_FWD|K_REV|K_FF|K_RW);
    if(locked || abandoned || (k&K_STOP) || (move&(move-1)) ||
       (inhibited && (phase==ACTIVE || phase==VERIFYING))){
      stop(now);return;
    }
    if(phase!=IDLE && phase!=ACTIVE){checkRecord(k,now,inhibited);return;}
    const Mode request=move==K_FF?FF:move==K_RW?RW:(k&K_PAUSE)?PAUSED:
                       move==K_FWD?FWD:move==K_REV?REV:STOPPED;
    if(phase==IDLE && gesture==RELEASED_REC){
      // The 4 kHz sampler latched a real pair from a fresh key press.
      // PLAY may have already started normally and consumed panel.armed.
      // Re-read the partner at the pins before the first erase edge below.
      if(k==partner && k && !(k&~CHORD_MASK)){
        blockGesture();
        requestRecord(request,k,now,inhibited);
      }
      return;
    }
    if(k&K_REC){
      // A maintained LOW or an unconfirmed chord can never request REC.
      if(phase==ACTIVE || (k&(K_RW|K_FF)) || (move && (k&K_PAUSE)) ||
         guard || pending!=STOPPED || mode==FF || mode==RW){
        stop(now);return;
      }
      if(!(k&CHORD_MASK) && now-changed>=2000)stop(now);
      return;
    }
    if(pending!=STOPPED){
      if(k && request!=pending){stop(now);return;}
      if(!guard){enter(pending);pending=STOPPED;}
      return;
    }
    const bool instant=quick && armed && !timer && !guard && (!k || k==quick) &&
       ((mode==FWD && quick==K_REV) || (mode==REV && quick==K_FWD));
    if(instant){
      if(phase==ACTIVE){
        // Single-side end sends STOP. A forward auto-turn may continue
        // only after rechecking side B. A reverse-to-forward turn stops.
        requestRecord(quick==K_REV?REV:FWD,quick,now,inhibited);
      }else enter(quick==K_REV?REV:FWD);
      changed=now;
      armed=false;
      return;
    }
    if(!k){if(now-changed>=DEBOUNCE_MS)armed=true;return;}
    if(!armed || now-changed<DEBOUNCE_MS)return;
    armed=false;
    if(phase==ACTIVE){
      if(request==PAUSED){enter(PAUSED);return;}
      if(request==FWD || request==REV){
        if(request!=mode)requestRecord(request,k,now,inhibited);
        return;
      }
      stop(now);
      if(request==FF || request==RW)pending=request;
      return;
    }
    if(request==PAUSED){
      if(mode!=FF && mode!=RW)enter(PAUSED);
      return;
    }
    if(mode==request)return;
    if((mode==FWD && request==REV) || (mode==REV && request==FWD)){
      enter(request);return;
    }
    const bool fromWind=(mode==FF || mode==RW);
    if(fromWind || mode==FWD || mode==REV)stop(now);
    if(fromWind && (request==FWD || request==REV)){
      // AN6251 pp. 215–216: select CAP now. Only D-PLAY waits for CR2.
      // Wind is released and STOP held until playback may engage.
      reverse=(request==REV);
      waitMs=CR2_MS;
    }
    if(guard)pending=request;
    else enter(request);
  }
  uint8_t lows() const {
    uint8_t bits=(reverse?CAP:0)|(phase==ACTIVE?REC_OUT:0);
    if(mode==FF)return bits|OUT_FF;
    if(mode==RW)return bits|OUT_RW;
    if(mode==PAUSED)return bits|PAS;
    if((mode==FWD || mode==REV) && !timer)return bits|DPLY;
    return bits|STP;
  }
};

struct KeyTest {
  uint8_t raw=255,step=0;
  uint32_t since=0;
  bool ready=false,held=false;
  enum Event {QUIET,READY,PRESS,WRONG,NEXT,PASS};
  Event sample(uint8_t k,uint32_t now){
    if(step>=8)return QUIET;
    if(k!=raw){raw=k;since=now;return QUIET;}
    if(now-since<30)return QUIET;
    if(!k){
      if(held){held=false;ready=true;return ++step==8?PASS:NEXT;}
      if(!ready){ready=true;return READY;}
    }else if(ready){
      ready=false;
      if(k==(1U<<step)){held=true;return PRESS;}
      return WRONG;
    }else if(held && k!=(1U<<step)){held=false;return WRONG;}
    return QUIET;
  }
};

Panel panel;
bool enabled=false;
volatile uint8_t stopEdge=0;
uint32_t stops=0;   // observed D4 assertions, not serial STOPs or raw reel pulses
bool d4Active=false;
uint8_t virtualKey=0;
uint32_t pressAt=0;
constexpr uint8_t QUALIFY=4;
constexpr uint16_t QUIET_MS=100;
volatile uint8_t watchKey=0, consecutive=0, eventKey=0;
volatile bool hardLock=false, faultStop=false, startupBusy=false;
volatile uint16_t heartbeat=0;
bool ready=false, tracking=false;
uint32_t quietAt=0, quickCount=0;

inline void clearCapture(){watchKey=0;consecutive=0;eventKey=0;}


// PB6 PAUSE, PB3 REW, PB2 DIR. PF7 PLAY, PF6 STOP, PF5 REC, PF4 FF.
constexpr uint8_t OFF_B=_BV(PB6)|_BV(PB3), OFF_F=_BV(PF7)|_BV(PF4)|_BV(PF5);
inline bool canWriteNow();
#include "timer.h"
inline void forceStop() {
  TimerStart::fault();
  PORTF |= _BV(PF5);              // Always release REC before motion changes.
  PORTB |= OFF_B;
  PORTF = (PORTF | OFF_F) & ~_BV(PF6);
}
inline void cancelFromISR() {
  forceStop();
  clearCapture();
  blockGesture();
  faultStop=true;
}
ISR(TIMER1_CAPT_vect) {
  cancelFromISR();
  stopEdge=1;
}
ISR(PCINT0_vect) {
  // Catch even sub-sample interruptions of the selected permit.
  if(watchPermit || TimerStart::monitoringTab())cancelFromISR();
  else if(!recBusy && !tabSettleTicks && (gesture==FIRST_KEY || gesture==TOGETHER ||
                       gesture==RELEASED_REC))leadInhibit=true;
}
inline uint8_t physicalPartner(bool rev,bool fwd,bool pause){
  return (rev?K_REV:0)|(fwd?K_FWD:0)|(pause?K_PAUSE:0);
}
// Test only on the first activation, after the independent tab check.
// Keep using raw GPIO so a serial command can never stand in for a key.
inline bool proofPresent(uint8_t key){
  const uint8_t pd=PIND;
  return (PINB&_BV(PB4)) && (pd&3)==3 &&
    physicalPartner(!(PINC&_BV(PC6)),!(pd&_BV(PD7)),!(PINE&_BV(PE6)))==key;
}
inline void qualifyChord(uint8_t pd,bool rev,bool fwd,bool pause,bool rec) {
  const uint8_t current=physicalPartner(rev,fwd,pause);
  const bool wind=(pd&3)!=3;
  if(proofKey && (current!=proofKey || rec || wind)){
    cancelFromISR();return;
  }
  if(recBusy)return;
  if(!rec && !current && !wind){
    // A released pair, or PLAY released before REC, is never confirmation.
    if(gesture==FIRST_KEY && !partner && chordTicks>=4){
      cancelFromISR();return;
    }
    if(gesture!=BLOCKED && gesture!=CLEAR_KEYS)blockGesture();
    if(gesture==BLOCKED && ++idleTicks>=48)resetGesture();
    return;
  }
  idleTicks=0;
  if(wind || (current&(current-1))){blockGesture();return;}
  if(gesture==BLOCKED)return;
  if(gesture==CLEAR_KEYS){
    startMask=allowedKeys;
    if(!startMask){blockGesture();return;}
    gesture=FIRST_KEY;
    partner=current;
    chordTicks=0;
  }
  if((current && !(current&startMask)) || (partner && current!=partner)){
    blockGesture();return;
  }
  // When PLAY took effect before D8, the selector must switch to
  // the new tab. Only this actual side change gets a settling interval.
  if(tabSettleTicks)--tabSettleTicks;
  if(!tabSettleTicks && !(PINB&_BV(PB5)))leadInhibit=true;
  if(gesture==FIRST_KEY){
    if(rec && current){
      partner=current;
      gesture=TOGETHER;
      chordTicks=1;
    }else if((!partner && !rec) || (partner && !current)){
      blockGesture();
    }else if(++chordTicks>=WINDOW_TICKS){
      // A held PLAY remains ordinary playback. REC alone times out to STOP.
      if(rec)cancelFromISR();else blockGesture();
    }
    return;
  }
  if(gesture==TOGETHER){
    if(rec){
      if(++chordTicks>=WINDOW_TICKS)cancelFromISR();
    }else if(chordTicks>=OVERLAP_TICKS){
      gesture=RELEASED_REC;
    }else blockGesture();
    return;
  }
  if(gesture==RELEASED_REC && rec)cancelFromISR();
}
ISR(TIMER3_COMPB_vect) {
  if((PINB&_BV(PB1)) || (heartbeat && --heartbeat==0)){
    hardLock=true;forceStop();clearCapture();return;
  }
  if(TimerStart::stage!=TimerStart::NONE){
    if(!heartbeat || (TIFR1&_BV(ICF1)) || stopEdge){cancelFromISR();return;}
    TimerStart::tick(TimerStart::physical());return;
  }
  const uint8_t target=watchKey;
  if(!heartbeat){
    if((PIND&0x93)!=0x93 || !(PINC&_BV(PC6)) || !(PINE&_BV(PE6)) ||
       !(PINB&_BV(PB4)))startupBusy=true;
    return;
  }
  const uint8_t pd=PIND;
  const bool rev=!(PINC&_BV(PC6)), fwd=!(pd&_BV(PD7));
  const bool wind=(pd&3)!=3, rec=!(PINB&_BV(PB4)), pause=!(PINE&_BV(PE6));
  if(!(pd&_BV(PD4)) || (TIFR1&_BV(ICF1)) || stopEdge){
    cancelFromISR();stopEdge=1;return;
  }
  if((pd&3)==0 || (rev && fwd) || (wind && (rev || fwd || rec)) ||
     ((rec || recBusy) && pause && (rev || fwd)) ||
     (watchPermit && !(PINB&_BV(PB5)))){
    cancelFromISR();return;
  }
  qualifyChord(pd,rev,fwd,pause,rec);
  if(!target)return;
  if(wind || pause || rec){consecutive=eventKey=0;return;}
  if((target==K_REV)?rev:fwd){
    if(consecutive<QUALIFY)++consecutive;
    if(consecutive==QUALIFY)eventKey=target;
  }else{
    consecutive=0;
    if(rev || fwd)eventKey=0;
  }
}
void startCapture() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
    PCICR=0;
    PCMSK0=_BV(PCINT5);
#ifdef __AVR__
    PCIFR=_BV(PCIF0); // clear by writing one
#endif
    PCICR=_BV(PCIE0);
    TIMSK1=0; TCCR1B=0; TCCR1A=0; TCCR1C=0;
    ACSR &= ~_BV(ACIC);     // select ICP1 = PD4 = D4
    TCNT1=0;
    TIFR1=_BV(ICF1);        // write one to clear stale capture
    TCCR1B=_BV(ICNC1)|_BV(CS10);  // falling edge, four-sample filter
    TIMSK1=_BV(ICIE1);
    TIMSK3=0; TCCR3B=0; TCCR3A=0; TCCR3C=0; TCNT3=0;
    OCR3A=499; OCR3B=249; // 16 MHz / (8 * 500) = 4000 Hz
    TIFR3=_BV(OCF3B);
    TCCR3B=_BV(WGM32)|_BV(CS31);
    TIMSK3=_BV(OCIE3B);
  }
}

inline bool canWriteNow() {
  return (PINB & (_BV(PB1)|_BV(PB5)))==_BV(PB5) &&
         (PIND&_BV(PD4)) && !(TIFR1&_BV(ICF1)) && !(PCIFR&_BV(PCIF0)) &&
         !stopEdge && !faultStop && !hardLock;
}
// Caller holds the interrupt lock. Drop REC before any change of DIR.
// A valid pause keeps REC asserted. Only TimerStart controls PC7.
void writeOutputs(uint8_t bits) {
  if(!(bits&REC_OUT)) PORTF |= _BV(PF5);
  if(!(bits&OUT_RW)) PORTB |= _BV(PB3);
  if(!(bits&PAS))    PORTB |= _BV(PB6);
  if(!(bits&OUT_FF)) PORTF |= _BV(PF4);
  if(!(bits&DPLY))   PORTF |= _BV(PF7);
  if(bits&STP) PORTF &= ~_BV(PF6);
  if(bits&CAP) PORTB &= ~_BV(PB2); else PORTB |= _BV(PB2);
  if(!(bits&STP)) PORTF |= _BV(PF6);
  if(bits&PAS)    PORTB &= ~_BV(PB6);
  if(bits&DPLY)   PORTF &= ~_BV(PF7);
  if(bits&OUT_FF) PORTF &= ~_BV(PF4);
  if(bits&OUT_RW) PORTB &= ~_BV(PB3);
  if(bits&REC_OUT){
    if((bits&(STP|OUT_RW|OUT_FF)) || !(bits&(DPLY|PAS)) ||
       !watchPermit || !canWriteNow()){cancelFromISR();return;}
    PORTF &= ~_BV(PF5);
    if(!canWriteNow())cancelFromISR();
  }
}
void setup() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
    watchPermit=recBusy=false;
    allowedKeys=proofKey=0;
    resetGesture();
    writeOutputs(STP);
    DDRF |= OFF_F|_BV(PF6)|_BV(PF5);
    DDRB |= OFF_B|_BV(PB2);
  }
  for(uint8_t i=2;i<=9;++i)pinMode(i,INPUT);
  pinMode(8,INPUT_PULLUP); // open command wire means idle
  pinMode(9,INPUT);        // R16 holds an open permit wire LOW
  pinMode(15,INPUT_PULLUP);
  if(savedReset & 0x08)hardLock=true; // WDRF: require a fresh reset
  TimerStart::reset();
  startCapture();
  delay(5);
  enabled=digitalRead(15)==LOW && !hardLock;
  panel.born=millis();
  Serial.begin(115200);
#ifdef __AVR__
  wdt_enable(WDTO_500MS);
#endif
}
void statusLine(uint8_t keys, uint8_t bits, uint32_t now, bool query) {
  static uint8_t oldKeys=0,oldBits=0,oldState=255;
  static uint32_t sent=0,oldStops=0;
  const uint8_t state=!enabled?6:!ready?8:panel.pending!=STOPPED?7:
    panel.phase==ACTIVE?(panel.mode==PAUSED?10:panel.reverse?12:11):
    panel.phase!=IDLE?9:panel.mode;
  if(!query && oldKeys==keys && oldBits==bits && oldState==state &&
     oldStops==stops && now-sent<1000)return;
  if(Serial.availableForWrite()<63)return;
  const char *names[]={"STOP","FWD","REV","FF","REW","PAUSE","LOCKED","GUARD","START","CHECK","RPAUSE","REC_F","REC_R"};
  Serial.print(now);Serial.print(' ');
  for(uint8_t i=0;i<8;++i)Serial.print((keys&_BV(i))?'0':'1');
  Serial.print(' ');
  for(uint8_t i=0;i<8;++i)Serial.print((bits&_BV(i))?'0':'1');
  Serial.print(' ');Serial.print(names[state]);Serial.print(F(" D4="));Serial.print(stops);
  Serial.print(F(" Q="));Serial.println(quickCount);
  oldKeys=keys;oldBits=bits;oldState=state;sent=now;oldStops=stops;
}
void loop() {
  uint32_t now=millis();
  if(digitalRead(15)!=LOW || hardLock)enabled=false;
  if(!enabled || now-pressAt>=60)virtualKey=0;
  bool query=false, retest=false, serialActivity=false;
  if(Serial.available()){
    int c=Serial.read();serialActivity=true;
    if(c=='?')query=true;
    else if(!enabled && c=='t')retest=true;
    else if(enabled && c!='\r' && c!='\n'){
      virtualKey=c=='f'?K_FWD:c=='r'?K_REV:c=='w'?K_FF:c=='b'?K_RW:
                 c=='p'?K_PAUSE:K_STOP;
      pressAt=now;
    }
  }
  uint8_t keys=0;
  for(uint8_t i=0;i<8;++i)if(digitalRead(i+2)==LOW)keys|=_BV(i);
  uint8_t bits;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
    // A pulse may have ended between polls. A held LOW at boot has no edge.
    if(stopEdge || (TIFR1&_BV(ICF1)) || !(PIND&_BV(PD4))){
      stopEdge=0;keys|=K_STOP;
    }
    if((keys&K_STOP) && !d4Active)++stops;
    d4Active=keys&K_STOP;
    // Serial can only cancel a record operation. It cannot supply part
    // of a physical chord, resume REC PAUSE or select another write side.
    if(virtualKey && ((keys&K_REC) || panel.phase!=IDLE ||
       gesture==TOGETHER || gesture==RELEASED_REC))keys|=K_STOP;
    else keys|=virtualKey;
    if(virtualKey)blockGesture();
    if(hardLock || (PINB&_BV(PB1)))enabled=false;
    if(faultStop){keys|=K_STOP;faultStop=false;}
    if(!enabled){
      if(TimerStart::stage!=TimerStart::NONE)TimerStart::leave(now,true);
      ready=false;tracking=false;TimerStart::candidate=false;
    }
    const uint8_t oldProof=proofKey;
    const bool priorSide=panel.reverse;
    const uint8_t quick=eventKey;
    eventKey=0;
    if(!ready){
      panel.sample(K_STOP,now);
      const bool busy=startupBusy;
      startupBusy=false;
      if(busy || (keys&127) || serialActivity || virtualKey){
        TimerStart::candidate=false;
      }
      if(!enabled || panel.timer || busy || (keys & ~K_INH))tracking=false;
      else if(!tracking){tracking=true;quietAt=now;}
      else if(now-quietAt>=QUIET_MS){
        resetGesture();ready=true;panel.last=0;panel.changed=now;panel.armed=true;
        if(TimerStart::candidate && !TimerStart::physical() && !hardLock && !stopEdge){
          TimerStart::candidate=false;
          panel.stop(now);TimerStart::begin();
        }else TimerStart::candidate=false;
      }
    }else if(TimerStart::stage!=TimerStart::NONE){
      TimerStart::service(now,(keys&K_STOP) || serialActivity || virtualKey);
    }else{
      const uint8_t before=panel.mode;
      // Only the sampler may accept an opposing physical play request.
      // Otherwise a periodic glitch can alias as a held key in the slow loop.
      uint8_t effective=keys;
      if(watchKey && !quick && !virtualKey && (keys&127)==watchKey)
        effective=keys&K_INH;
      panel.sample(effective,now,quick);
      if(quick && before!=panel.mode && (panel.mode==FWD || panel.mode==REV))++quickCount;
    }
    if((TIFR1&_BV(ICF1)) || !(PIND&_BV(PD4))){
      if(TimerStart::stage!=TimerStart::NONE)TimerStart::leave(now,true);
      TimerStart::candidate=false;
      panel.stop(now);tracking=false;
    }
    if((panel.phase==VERIFYING || panel.phase==ACTIVE) && !canWriteNow()){
      panel.stop(now);
    }
    if(oldProof && panel.phase==ACTIVE && !proofPresent(oldProof)){
      panel.stop(now);
    }
    // PLAY first can select a different tab before REC arrives. Discard
    // only the old side's permission history when the selector changes.
    if(priorSide!=panel.reverse && panel.phase==IDLE && gesture==FIRST_KEY){
      leadInhibit=false;
      tabSettleTicks=4U*DIR_SETTLE_MS;
    }
    watchPermit=(panel.phase==VERIFYING || panel.phase==ACTIVE);
    proofKey=(panel.manualStart &&
              (panel.phase==VERIFYING || panel.phase==SETTLING))?panel.initiating:0;
    allowedKeys=0;
    if(ready && TimerStart::stage==TimerStart::NONE && panel.armed && panel.phase==IDLE && !panel.timer &&
       !panel.guard && panel.pending==STOPPED && !virtualKey){
      if(panel.mode==STOPPED || panel.mode==PAUSED)allowedKeys=CHORD_MASK;
      // Only a fresh, same-direction command may punch in while playing.
      // The opposite auto-reverse input is not a record partner.
      else if(panel.mode==FWD)allowedKeys=K_FWD;
      else if(panel.mode==REV)allowedKeys=K_REV;
    }
    recBusy=panel.phase!=IDLE;
    bits=panel.lows();
    writeOutputs(bits);
    const uint8_t target=(!ready || !panel.armed || panel.timer || panel.guard)?0:
                         panel.mode==FWD?K_REV:panel.mode==REV?K_FWD:0;
    if(target!=watchKey){clearCapture();watchKey=target;}
    // Give the foreground 125 ms between services. Never enable an unprepared bus.
    if(ready && !hardLock){
      heartbeat=500;
    }else{
      heartbeat=0;
    }
  }
  if(!enabled){
    static KeyTest tester;
    if(retest)tester=KeyTest();
    KeyTest::Event e=tester.sample(keys,now);
    if(e!=KeyTest::QUIET && Serial.availableForWrite()>=48){
      if(e==KeyTest::READY || e==KeyTest::NEXT){
        Serial.print(F("TEST press D"));Serial.println(tester.step+2);
      }else if(e==KeyTest::PRESS)Serial.println(F("OK release"));
      else if(e==KeyTest::WRONG)Serial.println(F("WRONG: release and retry"));
      else if(e==KeyTest::PASS)Serial.println(F("PASS 8/8 inputs"));
    }
  }
  statusLine(keys,bits,now,query);
#ifdef __AVR__
  wdt_reset();  // foreground only
#endif
}
