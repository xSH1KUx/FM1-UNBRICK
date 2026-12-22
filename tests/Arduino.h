#pragma once

// Single-translation-unit Arduino shim. These are logical states and a virtual
// clock only. No electrical or cycle-accurate behavior is modeled.
#include <cassert>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

constexpr int D1 = 5, D2 = 4, D5 = 14, D6 = 12;
constexpr int HIGH = 1, LOW = 0;
constexpr int INPUT = 0, OUTPUT = 1, OUTPUT_OPEN_DRAIN = 2, INPUT_PULLUP = 3;
#define F(x) (x)

struct UART {
  std::string input, output;
  void begin(int) {}
  int available() { return input.size(); }
  int read() {
    int c = input.at(0);
    input.erase(0, 1);
    return c;
  }
  void flush() {}
  template<typename T> void print(T v) {
    std::ostringstream os;
    os << v;
    output += os.str();
  }
  template<typename T> void println(T v) {
    print(v);
    output += '\n';
  }
} Serial;

enum Fault {
  OK, GNDPLUS, GNDMINUS, BRIDGE, OPENP, OPENM, REVERSE, STALE_AFTER_CLEAR,
  WRONG_CLOCK, EARLY_HIGH, LATE_BOTH, NO_RECOVERY, UNSTABLE, TIMINGFAIL,
  CHANGED, DONE_LOW, LATE_DM, ACK_ONLY
};
Fault fault = OK;
uint64_t ticks = 0, jumpTime = 0;
int levels[20] = {}, modes[20] = {}, latched[20] = {};
bool armed = false, respond = false, holdCharge = true;
int bitNo = 0, ackDelay = 12;
uint16_t value = 0;
std::vector<uint64_t> pulses;

uint32_t millis() { return ticks / 1000; }
uint32_t micros() { return ticks++; }
void delayMicroseconds(uint32_t d) { ticks += d; }
void delay(uint32_t d) { ticks += d * 1000; }
void yield() {
  assert(modes[D5] == INPUT && modes[D6] == INPUT);
  ticks += (fault == TIMINGFAIL && !pulses.empty()) ? 1140 : 5;
}

void pinMode(int p, int m) {
  assert(p == D2 || p == D1 || p == D6 || p == D5);
  if (p == D2 || p == D1) assert(m == INPUT || (m == INPUT_PULLUP && !armed));
  if (m == OUTPUT) assert(armed);

  // Model the two independent paths D5 to D2 and D6 to D1.
  int node = (p == D5 || p == D2) ? D2 : D1;
  if (m == INPUT_PULLUP || (m == INPUT && p != node && modes[node] == INPUT_PULLUP))
    levels[node] = 1;
  if (m == OUTPUT || m == OUTPUT_OPEN_DRAIN) {
    assert(!latched[p]);
    levels[node] = 0;
    if (m == OUTPUT_OPEN_DRAIN && armed) {
      assert(p == D5 && modes[D6] == INPUT);
      pulses.push_back(ticks);
    }
  }
  modes[p] = m;
}

void digitalWrite(int p, int v) {
  assert(p == D5 || p == D6);
  if (v) assert(modes[p] == OUTPUT && armed);
  if (modes[p] == OUTPUT) levels[p == D5 ? D2 : D1] = v;
  if (p == D5 && modes[p] == OUTPUT && v && !latched[p]) {
    assert(modes[D6] == OUTPUT);
    value = (value << 1) | latched[D6];
    if (++bitNo % 16 == 0) {
      assert(value == 0x16EF);
      if (bitNo == 32 && respond) jumpTime = ticks + ackDelay;
    }
  }
  latched[p] = v;
}

int digitalRead(int pin) {
  assert(pin == D2 || pin == D1);
  if (fault == GNDPLUS && pin == D2) return 0;
  if (fault == GNDMINUS && pin == D1) return 0;
  if (fault == BRIDGE) return levels[D2] & levels[D1];
  if (fault == OPENP && pin == D2) return 1;
  if (fault == OPENM && pin == D1) return 1;
  if (fault == STALE_AFTER_CLEAR && modes[pin] == INPUT) return 1;
  if (fault == REVERSE) pin = (pin == D2 ? D1 : D2);
  if (fault == WRONG_CLOCK && bitNo == 2 && pin == D2) return 0;
  if (fault == EARLY_HIGH) return pin == D2;
  if (fault == LATE_BOTH && bitNo == 16 && modes[D5] == INPUT) return 1;

  // A synthetic reply begins after the second word. Inject line changes at
  // known times or pulse counts to exercise the sketch's stop conditions.
  if (jumpTime && ticks >= jumpTime) {
    if (ticks < jumpTime + 1500 || fault == ACK_ONLY) return 0;
    if (fault == UNSTABLE && ticks >= jumpTime + 1545) return 0;
    if (fault == CHANGED && pulses.size() == 7) return 1;
    if (modes[D5] == OUTPUT_OPEN_DRAIN) return 0;
    if (fault == DONE_LOW && pulses.size() >= 20) return 0;
    if (fault == LATE_DM && pulses.size() >= 20) return pin == D1;
    if (fault == NO_RECOVERY && !pulses.empty()) return 0;
    return pin == D2;
  }
  if (modes[pin == D2 ? D5 : D6] == INPUT && modes[pin] == INPUT && !holdCharge)
    return 0;
  return levels[pin];
}

#ifdef TEST_GPI
#define GPI ((digitalRead(D2) << D2) | (digitalRead(D1) << D1))
#endif
