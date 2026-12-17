#pragma once
#include <cstdint>
struct CRGB {
  enum Color : uint32_t {
    Black = 0, Yellow = 0xffff00, Blue = 0x0000ff, Orange = 0xffa500,
    Green = 0x008000, Pink = 0xffc0cb, Red = 0xff0000
  };
  uint32_t value;
  CRGB(Color color = Black) : value(color) {}
  CRGB(uint8_t red, uint8_t green, uint8_t blue)
      : value((uint32_t(red) << 16) | (uint32_t(green) << 8) | blue) {}
};
struct WS2812B {};
enum { GRB };
struct FakeFastLED {
  CRGB* pixels = nullptr;
  int count = 0;
  template <typename CHIP, uint8_t PIN, int ORDER>
  void addLeds(CRGB* data, int size) { pixels = data; count = size; }
  void setBrightness(uint8_t) {}
  void show() {}
};
extern FakeFastLED FastLED;
