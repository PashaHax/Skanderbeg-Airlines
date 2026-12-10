// Host-side tests for the engine demo sketch. Build: g++ -std=c++17 -I. -w engine_demo_test.cpp -o engine_demo_test
#include "Arduino.h"
uint8_t PINC=0xFF,PCICR,PCMSK1,MCUSR; int pinState[22]; int analogState[22]; unsigned long simMillis=0;
int lastAnalogWrite[22]; int lastTone; uint8_t lastShift; SerialT Serial; int pinOut[22];
#include "../engine_demo/engine_demo.ino"
void run(unsigned long ms){ for(unsigned long i=0;i<ms;i++){ simMillis++; loop(); } }
void tap(int pin){ pinState[pin]=LOW; run(80); pinState[pin]=HIGH; run(80); }
int fails=0; void check(bool ok,const char*m){printf("%s %s\n",ok?"PASS":"FAIL",m); if(!ok)fails++;}
int main(){ for(int i=0;i<22;i++)pinState[i]=HIGH; setup(); run(1000);
 check(engine==OFF && lastAnalogWrite[PIN_PROP]==0 && lastTone==0, "boots off and silent");
 tap(PIN_THR_UP); check(throttle==0, "throttle ignored while engine off");
 tap(PIN_START); check(engine==STARTING, "START begins the cough");
 int zeros=0, nonzero=0; for(int i=0;i<1500;i++){simMillis++;loop(); if(lastAnalogWrite[PIN_PROP]==0)zeros++; else nonzero++;}
 check(zeros>100 && nonzero>100, "prop sputters during start-up");
 run(600); check(engine==RUNNING, "engine catches and runs after ~2 s");
 run(1000); int idle=lastAnalogWrite[PIN_PROP]; check(idle>=PROP_IDLE_PWM && idle<PROP_IDLE_PWM+40, "idle prop speed");
 int toneIdle=lastTone; check(toneIdle>40 && toneIdle<120, "engine growl at idle");
 for(int i=0;i<10;i++) tap(PIN_THR_UP); run(1500);
 check(throttle==100, "THROTTLE + caps at 100%");
 check(lastAnalogWrite[PIN_PROP]==PROP_PWM_MAX, "full throttle = capped max PWM (motor safe)");
 check(lastTone>toneIdle+40, "engine pitch rises with throttle");
 pinState[PIN_THR_DOWN]=LOW; run(1500); pinState[PIN_THR_DOWN]=HIGH; run(100);
 check(throttle<60, "holding THROTTLE - repeats");
 pinState[PIN_GUNS]=LOW; int high=0; for(int i=0;i<500;i++){simMillis++;loop(); if(lastTone>=600)high++;} pinState[PIN_GUNS]=HIGH; run(50);
 check(high>100, "GUNS plays bursts");
 tap(PIN_START); check(engine==STOPPING, "START again shuts down");
 run(1700); check(engine==OFF && lastAnalogWrite[PIN_PROP]==0 && lastTone==0, "spins down to off and silent");
 // ramp check: max PWM change per tick
 tap(PIN_START); run(2200); for(int i=0;i<10;i++) tap(PIN_THR_UP);
 int prev=lastAnalogWrite[PIN_PROP], maxJump=0; for(int i=0;i<2000;i++){simMillis++;loop(); int d=abs(lastAnalogWrite[PIN_PROP]-prev); if(d>maxJump)maxJump=d; prev=lastAnalogWrite[PIN_PROP];}
 check(maxJump<=5, "prop speed ramps smoothly (no jumps)");
 printf("\n%d failures\n",fails); return fails; }
