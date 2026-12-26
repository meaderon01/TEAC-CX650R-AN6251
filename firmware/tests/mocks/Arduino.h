#pragma once
#include <stdint.h>
#include <cassert>
#define __AVR_ATmega32U4__ 1
#define F_CPU 16000000UL
#define _BV(bit) (1U<<(bit))
#define F(s) s
enum{A0=18,A1=19,A2=20,A3=21,MISO=14,SCK=15,MOSI=16,PB6=6,PB3=3,PB2=2,PF7=7,PF6=6,PF5=5,PF4=4,PD4=4,ACIC=2,ICF1=5,ICNC1=7,CS10=0,ICIE1=5,INPUT=0,INPUT_PULLUP=1,LOW=0};
uint8_t PORTB,PORTF,DDRB,DDRF,PIND,ACSR,TIMSK1,TCCR1B,TCCR1A,TCCR1C,TIFR1;
uint16_t TCNT1;
uint32_t t;
uint8_t k;bool jumper;
int incoming=-1;
void pinMode(int p,int m){assert((p==15&&m==INPUT_PULLUP) || (p>=2&&p<=9&&(m==INPUT || (m==INPUT_PULLUP&&p==8))));}
int digitalRead(int p){if(p==15)return !jumper;assert(p>=2&&p<=9);return !(k&_BV(p-2));}
uint32_t millis(){return t;}
void delay(uint32_t d){t+=d;}
struct CDC {
 int available(){return incoming>=0;}
 int read(){int c=incoming;incoming=-1;return c;}
 int availableForWrite(){return 64;}
 void begin(int){}
 template<typename T>void print(T){}
 template<typename T>void println(T){}
} Serial;
enum{PD3=3, PD7=7, PC6=6, PB1=1, PB4=4, PE6=6, WGM32=3, CS31=1, OCF3B=2, OCIE3B=2};
uint8_t PINC=255,PINE=255,PINB=0xfd,DDRD=0,PORTD=0,TIMSK3=0,TCCR3A=0,TCCR3B=0,TCCR3C=0,TIFR3=0;
uint16_t TCNT3=0,OCR3A=0,OCR3B=0;
enum {PB5=5,PCINT5=5,PCIF0=0,PCIE0=0};
uint8_t PCIFR=0,PCICR=0,PCMSK0=0;
enum {PC7=7}; uint8_t DDRC=0, PORTC=0;
