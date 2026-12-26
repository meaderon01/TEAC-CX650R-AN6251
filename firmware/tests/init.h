void fresh(){
  clearCapture();
  startupBusy=ready=tracking=hardLock=faultStop=false;
  quietAt=quickCount=heartbeat=0;
  PINC=PIND=PINE=255;PINB=0xfd;
  DDRD=PORTD=TIFR1=0;
}
void levels(int key){
  k=key;
  PINB=uint8_t(255^((jumper?2:0)|(key&64?16:0)|(key&128?32:0)));
  PIND=uint8_t(255^((key&1?2:0)|(key&2?1:0)|(key&4?16:0)|(key&16?128:0)));
  PINC=(key&8)?0xbf:255;PINE=(key&32)?0xbf:255;
}
