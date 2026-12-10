// Host-side tests for the all-in-one exhibit sketch. Build: g++ -std=c++17 -I. -w exhibit_test.cpp -o exhibit_test
#include "Arduino.h"
uint8_t PINC=0xFF,PCICR,PCMSK1,MCUSR; int pinState[22]; int analogState[22]; unsigned long simMillis=0;
int lastAnalogWrite[22]; int lastTone; uint8_t lastShift; SerialT Serial; int pinOut[22];
#include "../exhibit/exhibit.ino"

void run(unsigned long ms){ for(unsigned long i=0;i<ms;i++){ simMillis++; loop(); } }
void tap(int pin){ pinState[pin]=LOW; run(80); pinState[pin]=HIGH; run(80); }
std::string nextTelemetry(){ for(int i=0;i<200;i++){ simMillis++; loop(); if(Serial.last.rfind("T,",0)==0) return Serial.last; } return ""; }
int field(const std::string &line,int n){ int idx=0; size_t pos=0; while(idx<n){ pos=line.find(',',pos)+1; idx++; } return atoi(line.c_str()+pos); }
int fails=0; void check(bool ok,const char*m){printf("%s %s\n",ok?"PASS":"FAIL",m); if(!ok)fails++;}

int main(){
  for(int i=0;i<22;i++) pinState[i]=HIGH;
  analogState[PIN_STICK_X]=512; analogState[PIN_STICK_Y]=512;   // stick resting at center
  analogState[PIN_LIGHT]=200;                                   // lit room
  analogState[PIN_KNOB]=300;
  setup(); run(1000);

  check(engine==OFF && lastAnalogWrite[PIN_PROP]==0 && lastTone==0, "boots off and silent");
  int redChanges=0, prevRed=pinOut[PIN_LED_RED];
  for(int i=0;i<2000;i++){ simMillis++; loop(); if(pinOut[PIN_LED_RED]!=prevRed){redChanges++; prevRed=pinOut[PIN_LED_RED];} }
  check(redChanges>=3 && pinOut[PIN_LED_GREEN]==LOW, "red wingtip blinks while waiting, green off");

  std::string t=nextTelemetry();
  check(t.size()>0 && t.size()<48, "telemetry line goes out and fits the send buffer");
  check(field(t,5)==0, "altitude reads 0 with the engine off");

  analogState[PIN_LIGHT]=950; run(120); analogState[PIN_LIGHT]=200; run(200);
  check(engine==OFF, "a quick shadow over the sensor does nothing");
  analogState[PIN_LIGHT]=950; run(400);
  check(engine==STARTING, "covering the sensor starts the engine");
  analogState[PIN_LIGHT]=200;
  run(2100);
  check(engine==RUNNING, "engine catches and runs");
  check(pinOut[PIN_LED_GREEN]==HIGH && pinOut[PIN_LED_WHITE]==HIGH && pinOut[PIN_LED_RED]==HIGH, "nav lights on while running");

  analogState[PIN_KNOB]=818; run(300);
  check(throttle==79 || throttle==80, "turning the knob sets the throttle");
  tap(PIN_THR_DOWN);
  check(throttle==69 || throttle==70, "THR- button still works after the knob");
  run(1500); check(lastAnalogWrite[PIN_PROP]>PROP_IDLE_PWM+50, "prop speeds up with throttle");

  analogState[PIN_STICK_X]=1023; run(2000);
  t=nextTelemetry();
  check(bank>25 && field(t,1)>250, "full right stick banks right on model and screen data");
  check(heading!=270, "banking turns the heading");
  analogState[PIN_STICK_X]=512; run(2000);
  check(fabs(bank)<2, "centered stick levels the wings");

  analogState[PIN_STICK_Y]=0; run(1500);
  check(pitch>10, "pulling back raises the nose");
  float alt0=altitude; run(1000);
  check(altitude>alt0, "nose up climbs");
  analogState[PIN_KNOB]=0; run(6000);
  t=nextTelemetry();
  check(stalled || (field(t,6)&8), "low throttle + nose high = stall warning");
  check(pitch<10, "stall drops the nose");
  analogState[PIN_STICK_Y]=512; analogState[PIN_KNOB]=600; run(3000);
  check(!stalled, "stall clears with throttle and stick forward");

  pinState[PIN_STICK_SW]=LOW; int high=0, flashes=0;
  for(int i=0;i<500;i++){ simMillis++; loop(); if(lastTone>=600) high++; if(pinOut[PIN_LED_GUNS]==HIGH) flashes++; }
  pinState[PIN_STICK_SW]=HIGH; run(60);
  check(high>100 && flashes>100, "stick click fires guns with sound and flashes");
  check(pinOut[PIN_LED_GUNS]==LOW, "gun lights off after the trigger is released");

  run(91000);
  check(engine==STOPPING || engine==OFF, "auto-off after 90 s untouched");
  run(2000);
  check(engine==OFF && lastAnalogWrite[PIN_PROP]==0 && lastTone==0, "spins down to off and silent");

  tap(PIN_START); run(2200);
  check(engine==RUNNING, "START button still starts it");
  tap(PIN_START); run(2000);
  check(engine==OFF, "START again shuts down");

  // An unplugged light sensor reads 1023 through the pull-up: must never start the engine.
  for(int i=0;i<22;i++) pinState[i]=HIGH;
  analogState[PIN_LIGHT]=1023; lightBase=1023; run(5000);
  check(engine==OFF, "unplugged light sensor is ignored");

  printf("\n%d failures\n",fails); return fails;
}
