#include <cstdlib>
#include <iostream>
#include "FM1_Four_V2/FM1_Four_V2.ino"

void idle() {
  for (int pin : {D2, D1, D6, D5}) assert(modes[pin] == INPUT);
}

void run(const std::string &cmd, const std::string &expect) {
  Serial.input = cmd + "\r\n";
  Serial.output.clear();
  armed = cmd == "VERIFIEDON";
  while (Serial.available()) loop();
  idle();
  if (Serial.output.find(expect) == std::string::npos) {
    std::cerr << cmd << " expected " << expect << ", got " << Serial.output << std::endl;
    std::exit(1);
  }
}

void initCase() {
  fault = OK;
  bitNo = 0;
  jumpTime = 0;
  value = 0;
  respond = false;
  holdCharge = true;
  pulses.clear();
  ackDelay = 12;
  for (int pin : {D2, D1, D6, D5}) levels[pin] = 0;
}

void benchAndCommands() {
  run("VERIFIEDON", "IDLE");
  for (auto f : {GNDPLUS, GNDMINUS, BRIDGE, OPENP, OPENM, REVERSE, STALE_AFTER_CLEAR}) {
    initCase();
    fault = f;
    run("BENCH", "STOP BENCH");
    run("VERIFIEDON", "IDLE");
    assert(!bitNo);
  }
  initCase();
  run("BENCH", "FREE 11=32/32   AFTER LOW 00=32/32");
  assert(!bitNo);
  for (auto cmd : {"POWERED", "VERIFIEDONxxx", "VERIFIEDONVERIFIEDON"}) {
    run("BENCH", "BENCH PASS");
    run(cmd, "IDLE");
    run("VERIFIEDON", "IDLE");
  }
  run("BENCH", "BENCH PASS");
  delay(120000);
  run("VERIFIEDON", "IDLE");
  assert(!bitNo);
}

void stopCases() {
  for (bool held : {false, true}) {
    initCase();
    holdCharge = held;
    run("BENCH", held ? "BENCH PASS" : "FREE 11=0/32   AFTER LOW 00=32/32");
    run("VERIFIEDON", "STOP NO_RISE");
    assert(bitNo > 1600 && pulses.empty());
  }

  const struct { Fault injected; const char *message; } cases[] = {
    {WRONG_CLOCK, "STOP CLOCK_HIGH"},
    {EARLY_HIGH, "STOP BEFORE_WORD"},
    {LATE_BOTH, "STOP RELEASE_DM_HIGH"},
    {NO_RECOVERY, "STOP SYNC_RELEASE"},
    {UNSTABLE, "STOP UNSTABLE_RISE"},
    {TIMINGFAIL, "STOP SYNC_TIMING"},
    {CHANGED, "STOP SYNC_LOW"},
    {LATE_DM, "STOP SYNC_RELEASE"},
    {ACK_ONLY, "STOP ACK_NO_RISE"},
  };
  for (auto test : cases) {
    initCase();
    run("BENCH", "BENCH PASS");
    fault = test.injected;
    respond = true;
    if (fault == ACK_ONLY) ackDelay = 1;
    run("VERIFIEDON", test.message);
    if (fault == EARLY_HIGH) assert(!bitNo);
    run("VERIFIEDON", "IDLE");
  }
}

void candidateCases() {
  initCase();
  run("BENCH", "BENCH PASS");
  respond = true;
  fault = DONE_LOW;
  run("VERIFIEDON", "SWAP NOW");
  assert(pulses.size() == 20);

  for (int delayUs : {0, 6, 12, 30, 150, 260}) {
    initCase();
    ticks = (1ULL << 32) - 1800;  // Wrap micros() during BENCH.
    run("BENCH", "BENCH PASS");
    respond = true;
    ackDelay = delayUs;
    run("VERIFIEDON", "SWAP NOW");
    assert(bitNo == 32 && pulses.size() == 1000);
    for (unsigned i = 1; i < pulses.size(); i++) {
      auto dt = pulses[i] - pulses[i - 1];
      assert(dt >= 998 && dt <= 1002);
    }
    run("VERIFIEDON", "IDLE");
  }

  initCase();
  ticks = (1ULL << 32) * 1000 - 100000;
  run("BENCH", "BENCH PASS");
  delay(1500);  // Wrap millis() after BENCH.
  respond = true;
  run("VERIFIEDON", "SWAP NOW");
}

int main() {
  setup();
  idle();
  benchAndCommands();
  stopCases();
  candidateCases();
  std::cout << "OK (simulated pins and time only)\n";
}
