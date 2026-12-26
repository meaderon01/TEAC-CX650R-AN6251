// Closed-loop timing replay for the unchanged StockStop v1.3 HEX.
// Output transitions are recorded at AVR GPIO, with U1 modeled as non-inverting.
#ifdef NDEBUG
#error "Run with checks enabled"
#endif
#include "board.h"
#include <array>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
using std::string;

struct Deck : Board {
    struct Event { Deck* self; int add, remove; const char* name; };
    struct Delay { double d_on,d_off,r_on,r_off; };
    std::array<Event,48> events{};
    size_t nEvents=0;
    std::array<Delay,2> t;
    bool dirRev,reqRec,protect,connected;
    string fault;
    double gates[2][2]={{-1,-1},{-1,-1}};
    double playAt=-1,recordAt=-1,lastRecordHigh=-1,dirAt=-1,permitAt=-1;
    unsigned ng=0,stopToRun=0,recFalling=0;
    bool oldPC7=false,oldRev=false,oldPlay=false,oldRec=false,armed=false;
    double maxErrUs=0;
    uint64_t due[48]{};

    // Timer switched direction and write permission of the chosen side.
    // The opposite side always has the opposite tab state. This exercises
    // direction-controlled changes in PB5 for reverse play/record.
    Deck(const char *file, const string &mode, bool rev, bool prot, bool jp2,
         string faultType, std::array<Delay,2> delays)
        : Board(file,(prot != rev)?INHIBIT:0,true,1), t(delays),dirRev(rev),
          reqRec(mode=="REC"),protect(prot),connected(jp2),fault(faultType) {
        for (auto [p,b] : std::vector<std::pair<char,int>>{
                {'C',7},{'F',5},{'B',2},{'F',7},{'F',6},{'F',4},{'B',3},{'B',6}}) {
            avr_irq_register_notify(avr_io_getirq(a,AVR_IOCTL_IOPORT_GETIRQ(p),b),
                [](avr_irq_t*,uint32_t,void* v){
                    auto &d=*static_cast<Deck*>(v);
                    if(d.armed) d.observe();
                },this);
        }
        driveOff=(mode=="OFF");
        armed=true;
    }
    bool driveOff=false;
    void trace(const char* what) const {
        // The high impedance reset interval is not interpreted as an actively driven state.
        printf("E,%.6f,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
           ms(),what,!!tms(),!(key&REV),!(key&FWD),!(key&REC),!(key&INHIBIT),
           !pause(),!rec(),!(connected&&rec()),!reverse(),!play(),!stop(),!ff(),!rew());
    }
    void add(double us,int setBits,int clearBits,const char *name){
        assert(std::isfinite(us) && us>=0 && nEvents<events.size());
        const auto delta=std::max<uint64_t>(1,llround(us*16));
        auto &ev=events[nEvents];
        due[nEvents]=a->cycle+delta;
        ++nEvents;
        ev={this,setBits,clearBits,name};
        avr_cycle_timer_register(a,delta,[](avr_t*,avr_cycle_count_t,void* ptr)->avr_cycle_count_t{
            Event &ev=*static_cast<Event*>(ptr);
            Deck &d=*ev.self;
            const uint64_t due=d.due[&ev-d.events.data()];
            d.maxErrUs=std::max(d.maxErrUs,std::abs(double(d.a->cycle)-double(due))/16.);
            d.set((d.key|ev.add)&~ev.remove);
            if(ev.add&INHIBIT)d.permitAt=d.ms();
            d.trace(ev.name);
            return 0;
        },&ev);
    }
    void observe(){
        if(tms()!=oldPC7){
            oldPC7=tms();
            assert(stop()&&!rec()&&!play());
            if(tms()) ++ng;
            assert(ng>=1 && ng<=2);
            const size_t i=ng-1;
            const auto &v=t[i];
            gates[i][tms()?0:1]=ms();
            trace(tms()?"PC7_high":"PC7_low");
            if(!driveOff){
                const int d=dirRev?REV:FWD;
                const bool want=reqRec && !(fault=="omit_rec2" && ng==2);
                if(tms()){
                    add(v.d_on,d,0,"direction_assert");
                    if(want)add(v.r_on,REC,0,"REC_assert");
                }else{
                    if(fault!="stuck")add(v.d_off,0,d,"direction_release");
                    if(want)add(v.r_off,0,REC,"REC_release");
                }
            }
        }
        if(reverse()!=oldRev){
            oldRev=reverse();
            assert(reverse() && dirRev && !tms() && !rec());
            dirAt=ms();
            trace("DIR_reverse");
            add(1000,protect?INHIBIT:0,protect?0:INHIBIT,"selected_tab");
        }
        if(play()!=oldPlay){
            oldPlay=play();
            trace(play()?"PLAY_on":"PLAY_off");
            if(play()){
                assert(!stop()&&!tms()&&reverse()==dirRev&&ng==2);
                playAt=ms();++stopToRun;
            }
        }
        if(rec()!=oldRec){
            oldRec=rec();
            trace(rec()?"PF5_record":"PF5_idle");
            if(rec()){
                ++recFalling;
                assert(reqRec && play() && !stop() && !tms() && reverse()==dirRev);
                assert(!protect && !(key&INHIBIT) && ng==2);
                recordAt=ms();
                if(fault=="tab_loss"){
                    add(70000,INHIBIT,0,"tab_lost");
                    add(90000,0,INHIBIT,"tab_restored");
                }
            }else lastRecordHigh=ms();
        }
        assert(!pause()&&!ff()&&!rew());
    }
    void simulate(){
        cycles(16000ULL*25);trace("settled");
        assert(stop()&&!play()&&!rec()&&!tms()&&!reverse()&&ng==0);
        cycles(16000ULL*3225);trace("end");
        bool abort=driveOff || fault=="stuck" || fault=="omit_rec2";
        bool failureAfter=fault=="tab_loss";
        assert(ng==(driveOff||fault=="stuck"?1u:2u));
        for(unsigned i=0;i<ng;i++){
            auto delta=gates[i][1]-gates[i][0];
            // Missing REC but present direction on second read is rejected at 120 ms.
            assert(delta>=119.0 && delta<=121.0);
        }
        assert(maxErrUs<5.0);
        assert(!tms() && !ff() && !rew() && !pause());
        if(abort||failureAfter) assert(stop()&&!play()&&!rec());
        else{
            assert(!stop() && play() && reverse()==dirRev && rec()==(reqRec&&!protect));
            assert(!(key&127));
        }
        assert(stopToRun==(abort?0u:1u));
        assert(recFalling==unsigned(!abort && reqRec && !protect));
        if(failureAfter)assert(recordAt>0 && permitAt>0 && lastRecordHigh>permitAt && lastRecordHigh-permitAt<1.0);
        printf("S,%u,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%s,%.4f\n",
          ng,gates[0][0],gates[0][1],gates[1][0],gates[1][1],dirAt,playAt,recordAt,permitAt,lastRecordHigh,
          recFalling,recFalling*connected,!(key&INHIBIT),!pause(),!rec(),!(connected&&rec()),!reverse(),!play(),!stop(),!ff(),!rew(),
          stop()?"STOP":connected&&rec()?"REC":"PLAY",maxErrUs);
    }
};
int main(int argc,char **argv){
    assert(argc==15);
    std::array<Deck::Delay,2> t{};
    for(int k=0;k<2;k++){
        auto a=argv+7+k*4;
        t[k]={atof(a[0]),atof(a[1]),atof(a[2]),atof(a[3])};
    }
    setvbuf(stdout,nullptr,_IONBF,0);
    Deck d(argv[1],argv[2],atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),argv[6],t);
    d.simulate();
}
