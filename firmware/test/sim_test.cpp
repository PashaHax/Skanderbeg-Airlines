// Host-side simulation tests: runs the real flight computer code against fake pins and a fake clock.
// Build and run: ./run_tests.sh
#include "Arduino.h"
uint8_t PINC=0xFF,PCICR,PCMSK1,MCUSR; int pinState[22]; int analogState[22]; unsigned long simMillis=0;
int lastAnalogWrite[22]; int lastTone; uint8_t lastShift; SerialT Serial; int pinOut[22];
#include "../flight_computer/flight_computer.ino"
void run(unsigned long ms){ for(unsigned long i=0;i<ms;i++){ simMillis++; loop(); } }
float bankDeg(){ return (bankServo.us-1500)/US_PER_DEG; }
float pitchDeg(){ return (pitchServo.us-1500)/US_PER_DEG; }
void press(int pin,int ms){ pinState[pin]=LOW; run(ms); pinState[pin]=HIGH; run(60);}
void pressA(int pin){ analogState[pin]=0; run(60); analogState[pin]=1023; run(60);}
int fails=0;
void check(bool ok,const char*msg){ printf("%s %s\n", ok?"PASS":"FAIL", msg); if(!ok)fails++; }
int main(){
  for(int i=0;i<22;i++){pinState[i]=HIGH; analogState[i]=1023;}
  pinState[A4]=LOW; // MASTER off
  setup();
  run(3000);
  check(attract, "boots into attract mode");
  check(lastAnalogWrite[PIN_PROP]==PROP_IDLE_PWM, "attract: prop idles");
  float bmin=99,bmax=-99; for(int i=0;i<20000;i++){simMillis++;loop(); float b=bankDeg(); if(b<bmin)bmin=b; if(b>bmax)bmax=b;}
  check(bmax>15 && bmin<-15, "attract: plane banks gently on its own (+-20 deg)");
  check(lastTone==0, "attract: silent");

  pinState[A4]=HIGH; run(100);           // MASTER on
  check(!attract && master, "MASTER on exits attract");
  check(lastShift & L_COCKPIT, "cockpit light on with MASTER");
  press(A3,80);                          // press throttle knob = start
  check(engineOn && throttlePct==START_THROTTLE, "knob press starts engine at 40% throttle");
  run(2000);
  check(lastTone>0, "engine sound playing");
  check(lastAnalogWrite[PIN_PROP]>PROP_IDLE_PWM, "prop spinning above idle");

  encSteps=4; run(50); check(throttlePct==60, "encoder +4 detents -> 60% throttle");

  pinState[A0]=LOW; run(1000); pinState[A0]=HIGH; // stick right 1 s
  float bankAfterRoll=fl.bank; run(30);
  check(bankAfterRoll>25, "stick right 1 s banks right");
  check(bankDeg()>15, "bank servo follows (rate-limited)");
  run(4000);
  check(fabs(fl.bank)<3, "FBW: wings return level after release");

  pinState[A0]=LOW; run(3000); pinState[A0]=HIGH; run(30);
  check(fl.bank<=BANK_LIMIT+0.01 && fl.bank>=BANK_LIMIT-0.5, "bank clamps at gimbal limit");
  run(5000);

  // FBW stall protection: throttle to 0, hold full aft
  encSteps=-20; run(50); check(throttlePct==0, "throttle to 0");
  pinState[4]=LOW; run(20000);
  check(!fl.stalled, "FBW: cannot stall with full aft stick at idle");
  check(fl.airspeed>STALL_MPH-15, "FBW: holds airspeed near stall speed");
  pinState[4]=HIGH; run(100);

  // Manual mode stall
  pressA(A6); check(mode==MODE_MANUAL, "MODE button switches to MANUAL");
  encSteps=20; run(8000); encSteps=-20; run(50);
  pinState[4]=LOW; bool stalledSeen=false; uint8_t maxShake=0;
  for(int i=0;i<25000;i++){ simMillis++; loop(); if(fl.stalled)stalledSeen=true; if(fl.shake>maxShake)maxShake=fl.shake; }
  pinState[4]=HIGH;
  check(stalledSeen, "MANUAL: full aft at idle stalls the plane");
  check(maxShake==100 && lastAnalogWrite[PIN_SHAKER]>=0, "stick shaker at 100% in stall");
  pressA(A6); check(mode==MODE_FBW, "MODE button back to FBW");

  // Guns
  pinState[A5]=LOW; int gunFrames=0; for(int i=0;i<1000;i++){simMillis++;loop(); if(lastShift&L_GUN_L)gunFrames++;} pinState[A5]=HIGH; run(30);
  check(gunFrames>100, "GUNS: wing lights flicker while held");

  // Telemetry format
  run(60); std::string t=Serial.last; int commas=0; for(char c:t) if(c==',')commas++;
  check(t[0]=='T' && commas==13 && t.back()=='\n', ("telemetry line: "+t.substr(0,t.size()-1)).c_str());

  // Mission
  pressA(A7); check(missionActive, "MISSION button starts the sortie");
  bool gunsInMission=false; float minPitch=0,maxBank=-99,minBank=99;
  for(int i=0;i<32000;i++){simMillis++;loop(); if(firing)gunsInMission=true; if(fl.pitch<minPitch)minPitch=fl.pitch; if(fl.bank>maxBank)maxBank=fl.bank; if(fl.bank<minBank)minBank=fl.bank;}
  check(gunsInMission && minPitch<-10 && maxBank>30 && minBank<-30, "mission: turns both ways, dives, fires");
  check(!missionActive, "mission ends on its own after ~31 s");
  pressA(A7); run(2000); pinState[A0]=LOW; run(100); pinState[A0]=HIGH;
  check(!missionActive, "stick input aborts the mission");

  // Serial commands from laptop
  Serial.in="m"; run(30); check(mode==MODE_MANUAL, "laptop 'm' toggles mode"); Serial.in="m"; run(30);

  // MASTER off
  pinState[A4]=LOW; run(500);
  check(!engineOn && lastAnalogWrite[PIN_PROP]==0, "MASTER off kills engine and prop");
  run(5000); check(fabs(bankDeg())<1 && fabs(pitchDeg())<1, "parked: servos level");
  run(61000); check(attract, "back to attract after 60 s idle");
  printf("\n%d failures\n", fails); return fails;
}
