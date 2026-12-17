#pragma once
#include <cstdint>
#include <deque>
#include <string>
constexpr uint8_t LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2;
constexpr uint8_t NUM_DIGITAL_PINS = 70;
struct __FlashStringHelper {};
#define F(value) reinterpret_cast<const __FlashStringHelper*>(value)
extern uint32_t fakeNow;
extern uint8_t fakePins[70];
inline uint32_t millis() { return fakeNow; }
inline int digitalRead(uint8_t pin) { return fakePins[pin]; }
inline void digitalWrite(uint8_t pin, uint8_t value) { fakePins[pin] = value; }
inline void pinMode(uint8_t, uint8_t) {}
struct FakeSerial {
  std::deque<char> input;
  void receive(const std::string& text) { for (char byte : text) input.push_back(byte); }
  int available() const { return static_cast<int>(input.size()); }
  int read() {
    if (input.empty()) return -1;
    const char byte = input.front();
    input.pop_front();
    return byte;
  }
  void begin(int) {}
  template <typename T> void print(T) {}
  template <typename T> void println(T) {}
  void println() {}
};
extern FakeSerial Serial;
