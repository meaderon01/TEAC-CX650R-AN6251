#pragma once
#include <array>
#include <cstdio>
#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <functional>
#include <sim_avr.h>
#include <avr_ioport.h>
#include <avr_eeprom.h>
#include <sim_elf.h>

struct Board {
  enum Key : int { RW=1,FF=2,STOP=4,REV=8,FWD=16,PAUSE=32,REC=64,INHIBIT=128 };
  avr_t *a;
  int key=-1; bool jp1=true;
  explicit Board(const char *file, int keys=0, bool run=true,unsigned resetflags=1){
    a=avr_make_mcu_by_name("atmega32u4");assert(a);
    int err=avr_init(a); assert(err==0);
    a->frequency=16000000; a->vcc=a->avcc=a->aref=5000;
    a->fuse[0]=255;a->fuse[1]=0xd9;a->fuse[2]=0xf8;
    if (strstr(file,".elf")){
      elf_firmware_t fw{};int r=elf_read_firmware(file,&fw);assert(r==0);
      avr_load_firmware(a,&fw);
    } else {
      FILE *f=fopen(file,"rb");assert(f);
      uint8_t buf[32768];size_t n=fread(buf,1,sizeof(buf),f);
      assert(n==sizeof(buf) && fgetc(f)==EOF); fclose(f);avr_loadcode(a,buf,n,0);
    }
    // simavr 1.6 does not implement a W1C handler for ATmega32U4 PCIFR.
    // Correct only software writes to PCIFR. Interrupt generation remains native.
    if (!a->io[0x3b-0x20].w.c)
      avr_register_io_write(a,0x3b,[](avr_t* core,avr_io_addr_t addr,uint8_t value,void*){
        avr_core_watch_write(core,addr,core->data[addr]&~value);
      },nullptr);
    a->data[0x54]=resetflags; // simulated MCUSR flags
    set(keys,run);
  }
  ~Board(){avr_terminate(a);}
  void drive(char port,unsigned mask,unsigned levels){
    avr_ioport_external_t state{}; state.name=port;state.mask=mask;state.value=levels&mask;
    int err=avr_ioctl(a,AVR_IOCTL_IOPORT_SET_EXTERNAL(port),&state); assert(err==0);
    for (int i=0;i<8;i++)if(mask&(1<<i)){
      avr_irq_t* pin=avr_io_getirq(a,AVR_IOCTL_IOPORT_GETIRQ(port),i);assert(pin);
      avr_raise_irq(pin,(levels>>i)&1);
    }
  }
  void set(int k,bool run=true){
    if (key==k && jp1==run)return;
    key=k;jp1=run;
    drive('B',0x32,~((run?2:0)|(k&64?16:0)|(k&128?32:0)));
    drive('D',0x93,~((k&1?2:0)|(k&2?1:0)|(k&4?16:0)|(k&16?128:0)));
    drive('C',0x40,~(k&8?64:0));
    drive('E',0x40,~(k&32?64:0));
  }
  double ms()const{return a->cycle/16000.;}
  void cycles(uint64_t cycles){
    const auto end=a->cycle+cycles;
    while (a->cycle<end){
      int state=avr_run(a);assert(state!=cpu_Crashed && state!=cpu_Done);
    }
  }
  bool high(char port,int bit)const{
    const int base=0x20+3*(port-'A');
    return (a->data[base+1]&a->data[base+2]&(1<<bit))!=0;
  }
  bool low(char port,int bit)const{
    const int base=0x20+3*(port-'A');
    return (a->data[base+1]&~a->data[base+2]&(1<<bit))!=0;
  }
  bool tms()const{return high('C',7);}
  bool play()const{return low('F',7);}
  bool rec()const{return low('F',5);}
  bool reverse()const{return low('B',2);}
  bool stop()const{return low('F',6);}
  bool pause()const{return low('B',6);}
  bool ff()const{return low('F',4);}
  bool rew()const{return low('B',3);}
  void run(int millis,int keys=0,bool jumper=true){set(keys,jumper);cycles(16000ull*millis);}
  using Eeprom=std::array<uint8_t,1024>;
  Eeprom readEE()const{
    Eeprom e{};avr_eeprom_desc_t req={e.data(),0,1024};
    // simavr 1.6.1 ioctl can return -1 even on a successful copy.
    avr_ioctl(a,AVR_IOCTL_EEPROM_GET,&req);
    return e;
  }
  void writeEE(Eeprom e){
    avr_eeprom_desc_t req={e.data(),0,1024};
    avr_ioctl(a,AVR_IOCTL_EEPROM_SET,&req);
    assert(e==readEE());
  }
  void byteEE(size_t at,uint8_t value){
    auto e=readEE();e.at(at)=value;writeEE(e);
  }
  struct Trace{ bool tms=false,play=false,rec=false,ff=false,rew=false;double first=-1,last=-1;};
  // Delay under ~50us between simulated PC7 gate and returned keyboard levels.
  Trace timer(int millis,int response,int held=0,bool run=true){
    Trace tr{};
    const auto end=a->cycle+16000ull*millis;
    while(a->cycle<end) {
      if(tms()){if(!tr.tms)tr.first=ms();tr.tms=true;tr.last=ms();}
      tr.play|=play();tr.rec|=rec();tr.ff|=ff();tr.rew|=rew();
      set(held|(tms()?response:0),run);
      cycles(800);
    }
    return tr;
  }
  void dump(){
    printf("%10.3f ms   %04x PLOCK=%x MCUSR=%x Key=%02x ",ms(),a->pc,a->data[0x49],a->data[0x54],key);
    for(char port: {'B','C','D','E','F'}){
      const int base=0x20+3*(port-'A');
      printf("%c=%02x/%02x/%02x ",port,a->data[base],a->data[base+1],a->data[base+2]);
    }
    printf(" TMS=%d PLAY=%d REC=%d REV=%d STOP=%d\n",tms(),play(),rec(),reverse(),stop());
  }
};
