#pragma once
// CX-650R A1. External inverting MOSFET ONLY. Never connect PC7 to J1.20.
// S902 returns a direction via U607 and the gated REC request via U616.
// The selected side's permit comes from U617 on J1.11. No EEPROM state.
namespace TimerStart {
constexpr uint16_t pulseTicks=120*4, stableStart=20*4, releaseLimit=260*4;
constexpr uint16_t releaseQuiet=100*4, settleTicks=DIR_SETTLE_MS*4, permitTicks=PERMIT_MS*4;
enum Stage : uint8_t {
  NONE, PULSE, FALL, SELECT_SIDE, SETTLING_TAB, CHECK_TAB, ACCEPT_PLAY, ACCEPT_REC, FAILED
};
volatile Stage stage=NONE;
volatile uint16_t ticks=0,clean=0;
volatile uint8_t seen=0,first=0,tail=0;
volatile bool second=false;
bool candidate=false;

inline void drive(bool on){
  if(on)PORTC|=_BV(PC7);
  else PORTC&=~_BV(PC7);
}
inline uint8_t physical(){
  const uint8_t d=PIND;
  return (!(d&2)?K_RW:0) | (!(d&1)?K_FF:0) | (!(d&16)?K_STOP:0) |
         (!(PINC&_BV(PC6))?K_REV:0) | (!(d&128)?K_FWD:0) |
         (!(PINE&_BV(PE6))?K_PAUSE:0) | (!(PINB&_BV(PB4))?K_REC:0);
}
inline void fault(){
  drive(false);
  if(stage!=NONE)stage=FAILED;
}
inline void reset(){
  drive(false);
  DDRC|=_BV(PC7);
  stage=NONE;second=false;first=seen=tail=0;clean=ticks=0;
  // Only a fresh power-on. A brownout, watchdog, ISP or external reset
  // must not by itself request unattended recording.
  candidate=(savedReset==1);
}
inline bool monitoringTab(){
  return stage==CHECK_TAB || stage==ACCEPT_REC;
}
inline void beginPulse(){
  seen=tail=0;clean=ticks=0;
  stage=PULSE;drive(true);
}
inline void begin(){
  second=false;first=0;clearCapture();blockGesture();
  beginPulse();
}

// 4 kHz. Retain the A1's two matching probes and release checks with
// STOP held. A stuck REC contact during timer PLAY can mimic timer REC.
inline void tick(uint8_t v){
  if(stage==FAILED || stage==NONE)return;
  if((v & (K_RW|K_FF|K_PAUSE|K_STOP)) || (v & (K_FWD|K_REV))==(K_FWD|K_REV)){
    fault();return;
  }
  if(stage==PULSE){
    if((seen & ~v) || (ticks>=stableStart && v!=seen)){fault();return;}
    seen=v;
    if(++ticks<pulseTicks)return;
    drive(false);
    if(!(seen&(K_FWD|K_REV)) || (second && seen!=first)){fault();return;}
    first=seen;tail=seen;ticks=clean=0;stage=FALL;return;
  }
  if(stage==FALL){
    if((v & ~tail) || ++ticks>releaseLimit){fault();return;}
    tail=v;
    if(v)return;
    if(++clean>=releaseQuiet){
      if(second){stage=SELECT_SIDE;return;}
      second=true;beginPulse();
    }
    return;
  }
  if(v){fault();return;}
  if(stage==SETTLING_TAB){
    if(++ticks<settleTicks)return;
    if(PCIFR&_BV(PCIF0)){fault();return;}
    // AN6251 multiple-input table, p.216. An initially inhibited
    // REC + PLAY is PLAY only. This decision cannot later become REC.
    if(!(PINB&_BV(PB5))){stage=ACCEPT_PLAY;return;}
    ticks=0;stage=CHECK_TAB;
  }else if(monitoringTab()){
    // After qualification starts a loss is a fault, never a deferred REC.
    if(!(PINB&_BV(PB5)) || (PCIFR&_BV(PCIF0))){fault();return;}
    if(stage==CHECK_TAB && ++ticks>=permitTicks)stage=ACCEPT_REC;
  }
}
inline void leave(uint32_t now,bool cancel){
  drive(false);stage=NONE;candidate=false;
  clearCapture();blockGesture();
  if(cancel){
    panel.stop(now);
    ready=false;tracking=false;startupBusy=true;
  }
}

// Foreground with interrupts masked. No transport motion until the
// command lines are quiet. The normal controller takes over on launch.
inline void service(uint32_t now,bool stopNow){
  panel.stop(now);
  if(stopNow || stage==FAILED || hardLock || !enabled ||
     !(PIND&_BV(PD4)) || (TIFR1&_BV(ICF1)) || stopEdge){
    leave(now,true);return;
  }
  if(stage==SELECT_SIDE){
    if(physical()){leave(now,true);return;}
    panel.reverse=(first&K_REV)!=0;
    if(first&K_REC){stage=SETTLING_TAB;ticks=0;}
    else stage=ACCEPT_PLAY;
    return;
  }
  if(stage!=ACCEPT_PLAY && stage!=ACCEPT_REC)return;
  const bool rec=stage==ACCEPT_REC;
  const uint8_t dir=first&(K_FWD|K_REV);
  if(physical() || (rec && (!(first&K_REC) || !canWriteNow())) ||
     (panel.reverse!=!(PORTB&_BV(PB2)))){
    leave(now,true);return;
  }
  leave(now,false);
  panel.enter(dir==K_REV?REV:FWD);
  panel.phase=rec?ACTIVE:IDLE;panel.manualStart=false;
  panel.armed=true;panel.changed=now;panel.last=0;
  resetGesture();
}
}
