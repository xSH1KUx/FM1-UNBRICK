// FM-1 Four v2, experimental. ESP8266 NodeMCU only. No flash or disk code.
// Read README.md or README.ru.md. BENCH only with the USB-C plug disconnected.
// D5 -> 220 + 220 ohms -> D2/D+, D6 -> 220 + 220 ohms -> D1/D-.
// D1/D2 are sense inputs. Never connect 5V or a second host. Never transmit
// to a powered-off synth. This board has no power-sense or cable-ID input.
#include <Arduino.h>
#if !defined(ARDUINO_ARCH_ESP8266)
#error "Select NodeMCU 1.0 (ESP-12E Module)"
#endif
#include <ESP8266WiFi.h>
#include <string.h>
static_assert(D5==14 && D6==12 && D2==4 && D1==5, "Unsupported pin map");
constexpr uint8_t kp=D5, km=D6, sp=D2, sm=D1;
constexpr uint16_t keyWord=0x16EF;
bool eligible=false;
uint32_t benchTime=0, packets=0;
int bitIndex=0;
const char *failure=nullptr;
int expectedPair=-1;
int observedPair=-1;

void triState() {
  pinMode(kp,INPUT); pinMode(km,INPUT);
  pinMode(sp,INPUT); pinMode(sm,INPUT);
}
uint8_t samplePair() {
  // One GPIO sample where the ESP core supplies GPI.
#if defined(GPI)
  const uint32_t pins=GPI;
  return ((pins>>sp)&1u)*2u + ((pins>>sm)&1u);
#else
  return (digitalRead(sp)?2:0) | (digitalRead(sm)?1:0);
#endif
}
void printBits(int val) {
  Serial.print((val&2)?'1':'0'); Serial.print((val&1)?'1':'0');
}
bool haltAt(const char *where, int wanted, int seen) {
  triState();
  failure=where; expectedPair=wanted; observedPair=seen;
  return false;
}
void lowOrOff(uint8_t p,bool off) {
  if (off) pinMode(p,INPUT);
  else { digitalWrite(p,LOW); pinMode(p,OUTPUT_OPEN_DRAIN); }
}
// No key during BENCH. Only weak pullups and resistor-limited low signals.
// Compare the old, unconditioned reading with readings following a low phase.
bool benchOnly() {
  int before=0, after=0;
  const uint8_t pattern[]={3,1,3,2,3,0,3};
  for (int roundNo=1;roundNo<=32;roundNo++) {
    packets=roundNo;
    pinMode(sp,INPUT_PULLUP); pinMode(sm,INPUT_PULLUP);
    for (uint8_t want:pattern) {
      lowOrOff(kp,want&2); lowOrOff(km,want&1);
      delayMicroseconds(250);
      const uint8_t v=samplePair();
      if (v!=want) return haltAt("BENCH_PATH",want,v);
    }
    triState();
    delayMicroseconds(25);
    if (samplePair()==3) ++before;
    lowOrOff(kp,false); lowOrOff(km,false);
    delayMicroseconds(4);
    uint8_t v=samplePair();
    triState();
    if (v) return haltAt("BENCH_LOW",0,v);
    delayMicroseconds(25);
    v=samplePair();
    if (v) return haltAt("BENCH_25US",0,v);
    delayMicroseconds(50);
    v=samplePair();
    if (v) return haltAt("BENCH_75US",0,v);
    ++after;
    yield();
  }
  Serial.print(F("FREE 11=")); Serial.print(before);
  Serial.print(F("/32   AFTER LOW 00=")); Serial.print(after);
  Serial.println(F("/32"));
  Serial.println(F("BENCH PASS. Local paths only. Cable, ground and power NOT verified."));
  return true;
}

// Returns 0 if the whole word matched and was brought low, 1 if an
// early both-low reply is possible, -1 for a driven mismatch.
int sendOneWord() {
  digitalWrite(kp,LOW); digitalWrite(km,LOW);
  pinMode(kp,OUTPUT); pinMode(km,OUTPUT);
  for(int i=0;i<16;i++) {
    bitIndex=i+1;
    const uint8_t data=(keyWord>>(15-i))&1;
    digitalWrite(kp,LOW);
    digitalWrite(km,data);
    delayMicroseconds(8);
    uint8_t v=samplePair();
    if (v!=data) { haltAt("CLOCK_LOW",data,v); return -1; }
    digitalWrite(kp,HIGH);
    delayMicroseconds(10);
    v=samplePair();
    if(v!=(data|2)) {
      triState();
      if(i==15 && v==0) return 1;
      haltAt("CLOCK_HIGH",data|2,v); return -1;
    }
  }
  // A matched final 11 gets a falling edge before high impedance.
  // Do not infer an ACK from the 00 produced here.
  digitalWrite(kp,LOW); digitalWrite(km,LOW);
  delayMicroseconds(4);
  const uint8_t endLevel=samplePair();
  triState();
  if(endLevel!=0) { haltAt("END_LOW",0,endLevel); return -1; }
  return 0;
}

// Wait with all four pins as inputs. Do not drive high during the gap.
// 00 alone is inconclusive. A candidate requires four consecutive 10 samples.
// The long passive gap trades packet rate for avoiding contention during ACK.
int waitForRise(uint32_t durationUs) {
  const uint32_t began=micros();
  int consecutive=0;
  do {
    delayMicroseconds(25);
    const uint8_t v=samplePair();
    if(v&1) { haltAt("RELEASE_DM_HIGH",-1,v); return -1; }
    if(v==2) {
      if(++consecutive>=4) return 1;
    } else if(consecutive) {
      haltAt("UNSTABLE_RISE",2,v); return -1;
    }
    if(durationUs>10000 && !consecutive) yield();
  } while(uint32_t(micros()-began)<durationUs || consecutive);
  return 0;
}

// Only sink D+ through both resistors, then let go. D- stays an input.
// Require the line to recover on its own. A pulse count is not USB evidence.
bool endOfClock(unsigned good, uint8_t v, const char *where) {
  triState();
  if(v!=0 || good<12) return haltAt(where,2,v);
  // A sustained D+ drop after a train of verified pulses can mean
  // calibration finished. A loose wire could look the same. PC must verify.
  for(int n=0;n<6;n++) {
    delayMicroseconds(75);
    v=samplePair();
    if(v!=0) return haltAt("SYNC_UNSTABLE",0,v);
  }
  return true;
}
bool clockCandidate() {
  uint32_t next=micros();
  unsigned good=0;
  for(unsigned slot=0;slot<1000;slot++) {
    while(int32_t(micros()-next)<0) delayMicroseconds(1);
    const uint32_t now=micros();
    if(uint32_t(now-next)>50) return haltAt("SYNC_TIMING",-1,-1);
    next+=1000;
    uint8_t v=samplePair();
    if(v!=2) return endOfClock(good,v,"SYNC_BEFORE");
    lowOrOff(kp,false);
    delayMicroseconds(4);
    const uint8_t lowV=samplePair();
    pinMode(kp,INPUT);
    if(lowV!=0) return haltAt("SYNC_LOW",0,lowV);
    delayMicroseconds(15);
    v=samplePair();
    if(v!=2) return endOfClock(good,v,"SYNC_RELEASE");
    ++good;
    yield();
  }
  return good==1000;
}
bool tryOnce() {
  triState();
  const uint32_t began=micros();
  while(uint32_t(micros()-began)<5500000UL) {
    bitIndex=0;
    delayMicroseconds(25);
    uint8_t v=samplePair();
    if(v!=0) {
      if(packets && v==2 && waitForRise(150)==1) return clockCandidate();
      if(failure) return false;
      return haltAt("BEFORE_WORD",0,v);
    }
    ++packets;
    int outcome=sendOneWord();
    if(outcome<0) return false;
    int rise=waitForRise(outcome==1?500000UL:3500UL);
    if(rise<0) return false;
    if(rise==1) return clockCandidate();
    if(outcome==1) return haltAt("ACK_NO_RISE",2,0);
    yield();
  }
  return haltAt("NO_RISE",-1,0);
}
void messageStop() {
  triState();
  Serial.print(F("STOP ")); Serial.print(failure?failure:"UNKNOWN");
  Serial.print(F(" round=")); Serial.print(packets);
  Serial.print(F(" bit=")); Serial.print(bitIndex);
  if(expectedPair>=0) { Serial.print(F(" want="));printBits(expectedPair); }
  if(observedPair>=0) { Serial.print(F(" got="));printBits(observedPair); }
  Serial.println(F(" (D2,D1). Pins released. Disconnect jig."));
}
void commandV2(const char* s) {
  const bool wasEligible=eligible && uint32_t(millis()-benchTime)<120000UL;
  eligible=false;
  packets=0; bitIndex=0; failure=nullptr;
  expectedPair=observedPair=-1; triState();
  if(!strcmp(s,"BENCH")) {
    if(benchOnly()) { benchTime=millis(); eligible=true; }
    else messageStop();
  } else if(!strcmp(s,"VERIFIEDON") && wasEligible) {
    if(tryOnce()) {
      triState();
      Serial.println(F("SWAP NOW. Keep FM-1 ON. Remove jig, connect normal PC cable. Check 4C4A:8057. Cancel format."));
    } else messageStop();
  } else {
    Serial.println(F("IDLE. FM1 Four v2. BENCH with USB-C unplugged only. Read README.md."));
  }
}
void setup() {
  triState(); WiFi.persistent(false); WiFi.mode(WIFI_OFF);
  Serial.begin(115200);
  Serial.println(F("FM1 Four v2. USB-C must be free for BENCH. 115200 New Line."));
}
void loop() {
  static char line[16];
  static unsigned used=0;
  static bool bad=false;
  // Expiry is sticky even across millis() rollover.
  if(eligible && uint32_t(millis()-benchTime)>=120000UL) eligible=false;
  if(!Serial.available()) { delay(1); return; }
  const char c=(char) Serial.read();
  if(c=='\n'||c=='\r') {
    if(!used && !bad) return;
    line[used]=0;
    commandV2(bad?"?":line);
    used=0; bad=false;
  } else if(c>='A' && c<='Z' && used<sizeof(line)-1) line[used++]=c;
  else bad=true;
}
