// Minimal stand-in for the Arduino API so the firmware can run on a laptop for testing.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define A0 14
#define A1 15
#define A2 16
#define A3 17
#define A4 18
#define A5 19
#define A6 20
#define A7 21
#define _BV(b) (1u<<(b))
#define PCIE1 1
#define PCINT9 1
#define WDTO_2S 7
#define ISR(v) void isr_##v()
extern uint8_t PINC, PCICR, PCMSK1, MCUSR;
extern int pinState[22]; extern int analogState[22]; extern unsigned long simMillis;
extern int lastAnalogWrite[22]; extern int lastTone; extern uint8_t lastShift;
inline unsigned long millis(){return simMillis;}
inline unsigned long micros(){return simMillis*1000;}
inline void pinMode(uint8_t,uint8_t){}
inline int digitalRead(uint8_t p){return pinState[p];}
extern int pinOut[22]; inline void digitalWrite(uint8_t p,uint8_t v){pinOut[p]=v;}
inline int analogRead(uint8_t p){return analogState[p];}
inline void analogWrite(uint8_t p,int v){lastAnalogWrite[p]=v;}
inline void shiftOut(uint8_t,uint8_t,uint8_t,uint8_t v){lastShift=v;}
inline void tone(uint8_t,unsigned int f){lastTone=f;}
inline void noTone(uint8_t){lastTone=0;}
inline long random(long m){return rand()%m;}
inline void randomSeed(unsigned long s){srand(s);}
inline void noInterrupts(){} inline void interrupts(){}
inline void wdt_disable(){} inline void wdt_enable(int){} inline void wdt_reset(){}
struct SerialT{ std::string last; std::string in; void begin(long){} int available(){return in.size();}
 int read(){ if(in.empty())return -1; int c=in[0]; in.erase(0,1); return c;} void print(const char*s){last=s; if(getenv("TLOG")){FILE*f=fopen(getenv("TLOG"),"a");fputs(s,f);fclose(f);}} };
extern SerialT Serial;
