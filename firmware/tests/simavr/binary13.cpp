// v1.3 digital integration tests. Runs the flashed image in simavr 1.6.
// g++ -std=c++17 -O2 -I/usr/include/simavr binary13.cpp -lsimavr -o binary13
// ./binary13 TEAC6251_v13.bin
// Use a 32768-byte .bin or an AVR .elf. No programmer or deck involved.
#ifdef NDEBUG
#error "Assertions must be enabled"
#endif
#include "board.h"
#include <unistd.h>

using Eeprom=Board::Eeprom;
static const char *image;
static unsigned checks;

static void pass(const char *text, int side=0){
    printf("PASS %s%s\n",text,side==Board::REV?" (REV)":side==Board::FWD?" (FWD)":"");
    ++checks;
}

struct Deck : Board {
    unsigned gates=0, writes=0;
    double gateTime=-1, endTime=-1;
    explicit Deck(int keys=0, bool jumper=true, unsigned reset=1):Board(image,keys,jumper,reset){
        // Check every active drive of REC, including pulses too short for the
        // ~50 us external command model in board.h to sample.
        avr_irq_register_notify(avr_io_getirq(a, AVR_IOCTL_IOPORT_GETIRQ('F'), 5),
            [](avr_irq_t*,uint32_t,void* context){
                auto &d=*static_cast<Deck*>(context);
                if(!d.rec())return;
                ++d.writes;
                assert(d.play() && !d.stop() && !d.tms());
                assert(d.jp1 && !(d.key&(INHIBIT|STOP)));
            },this);
        avr_irq_register_notify(avr_io_getirq(a, AVR_IOCTL_IOPORT_GETIRQ('C'), 7),
            [](avr_irq_t*,uint32_t,void* context){
                auto &d=*static_cast<Deck*>(context);
                if(d.tms()){
                    assert(d.stop() && !d.rec() && !d.play());
                    d.gateTime=d.ms();
                    ++d.gates;
                } else if(d.gateTime>=0){
                    d.endTime=d.ms();
                }
            },this);
    }
    void stopped(const Trace& t){
        assert(stop() && !play() && !rec() && !tms() && !ff() && !rew());
        assert(!t.play && !t.rec && !t.ff && !t.rew && !writes);
    }
    void gesture(int pair=3500, int held=0){
        run(300,STOP|held); run(pair,STOP|PAUSE|held); run(300,STOP|held);
    }
    void glitch(int button){
        set(button); cycles(320); set(0); run(30);
        assert(stop() && !rec() && !play());
        const auto n=writes;
        run(200);
        assert(writes==n && stop() && !rec() && !play());
    }
};

static void verify(int side) {
    // No special gesture. EEPROM contains only the factory erase value.
    Deck d;
    Eeprom erased{};erased.fill(255);d.writeEE(erased);
    const auto t=d.timer(3000,side|d.REC);
    assert(t.rec && t.play && d.rec() && d.play() && !d.stop() && d.reverse()==(side==d.REV));
    assert(d.gates==2 && !d.tms() && d.writes==1 && d.readEE()==erased);
    printf("     gates from %.2f to %.2f ms, second width %.2f ms\n",
           t.first,d.endTime,d.endTime-d.gateTime);
    assert(d.endTime-d.gateTime>119 && d.endTime-d.gateTime<121);
    pass("Cold TIMER REC, erased EEPROM, no user input or EEPROM change",side);
    d.glitch(d.INHIBIT);
    pass("20 us permit loss stops recording without resuming",side);
    Deck again;
    again.writeEE(d.readEE());
    const auto r=again.timer(3000,side|d.REC);
    assert(r.rec && again.rec() && again.play() && again.writes==1 && again.gates==2);
    assert(again.readEE()==erased && again.reverse()==(side==d.REV));
    pass("Second cold power cycle starts recording again",side);
    again.glitch(d.STOP);
    pass("20 us STOP drops REC without resuming",side);
    Deck locked(d.INHIBIT);
    const auto l=locked.timer(3000,side|d.REC,d.INHIBIT);
    assert(l.play && !l.rec && locked.play() && !locked.rec() && !locked.writes);
    assert(locked.gates==2 && locked.reverse()==(side==d.REV));
    pass("Protected timer recording request becomes playback only",side);
    locked.run(1000);
    assert(locked.play() && !locked.writes && !locked.rec());
    pass("Returning permit cannot upgrade playback to REC",side);
    for(int inhibit:{0,int(d.INHIBIT)}){
        Deck p(inhibit);
        const auto play=p.timer(3000,side,inhibit);
        assert(!play.rec && !p.writes && play.play && p.play() && !p.stop() && p.gates==2);
        assert(p.reverse()==(side==d.REV));
        pass(inhibit?"TIMER PLAY with protected tape":"TIMER PLAY with writable tape",side);
    }
    // A valid old v1.2 marker in the opposite direction must have no effect.
    Eeprom legacy=erased;legacy[0]=0xa5;legacy[1]=side==d.FWD?0x2d:0xd2;
    legacy[2]=uint8_t(~legacy[1]);legacy[3]=0x78;
    Deck cold;cold.writeEE(legacy);
    const auto c=cold.timer(3000,side|d.REC);
    assert(c.rec && cold.rec() && cold.reverse()==(side==d.REV) && cold.readEE()==legacy);
    pass("Opposite old EEPROM direction ignored and EEPROM left intact",side);
}
int main(int argc,char**argv){
    if(argc!=2){fprintf(stderr,"Usage: %s firmware.bin\n",argv[0]);return 2;}
    alarm(180);
    setvbuf(stdout,nullptr,_IONBF,0);image=argv[1];
    for(int dir:{Board::REV,Board::FWD})verify(dir);
    Deck off;const auto e=off.readEE();off.stopped(off.timer(3200,0));
    assert(off.gates==1);
    pass("TIMER OFF no movement");
    off.gesture();
    off.stopped(off.timer(1700,off.FWD|off.REC));
    assert(off.gates==1 && e==off.readEE());
    pass("Former STOP + PAUSE sequence cannot request a probe or write data");
    for (unsigned flags:{2,4,5,8}) {
        Deck d(0,true,flags);
        d.stopped(d.timer(3200,d.FWD|d.REC));
        assert(!d.gates);printf("     MCUSR = %u\n",flags);
        pass("Non-clean startup suppressed");
    }
    Deck open(0,false);
    open.stopped(open.timer(3000,open.FWD|open.REC,0,false));
    assert(!open.gates);pass("JP1 open inhibits launch");
    Deck stuck(Board::REC);
    stuck.stopped(stuck.timer(3000,stuck.FWD|stuck.REC,stuck.REC));
    assert(!stuck.gates);pass("Visible REC held at power-up blocks launch");
    Deck ambig;
    ambig.stopped(ambig.timer(3000,ambig.FWD|ambig.REV|ambig.REC));
    pass("Conflicting directions cancel launch");
    printf("PASS %u compiled-image checks\n",checks);
}
