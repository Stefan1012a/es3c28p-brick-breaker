// SPDX-FileCopyrightText: 2026 Neon Breaker contributors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <algorithm>
#include <initializer_list>
#include <esp_heap_caps.h>

// LCDWiki ES3C28P: ILI9341V, 240x320, SPI. Reset is shared with ESP32 EN.
constexpr int LCD_CS = 10, LCD_DC = 46, LCD_SCK = 12, LCD_MOSI = 11, LCD_MISO = 13, LCD_BL = 45;
constexpr uint16_t rgb(int r, int g, int b) {
  return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3);
}
constexpr uint16_t wireColor(uint16_t c) { return (c << 8) | (c >> 8); }

class Screen {
 public:
  static constexpr int Width = 240, Height = 320;
  uint16_t* pixels = nullptr;
  uint32_t id = 0;
  void command(uint8_t cmd, std::initializer_list<uint8_t> data = {}) {
    SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
    digitalWrite(LCD_CS, LOW); digitalWrite(LCD_DC, LOW); SPI.transfer(cmd);
    digitalWrite(LCD_DC, HIGH);
    for (uint8_t value : data) SPI.transfer(value);
    digitalWrite(LCD_CS, HIGH); SPI.endTransaction();
  }
  bool begin() {
    pixels = static_cast<uint16_t*>(heap_caps_malloc(Width * Height * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) pixels = static_cast<uint16_t*>(malloc(Width * Height * 2));
    if (!pixels) return false;
    pinMode(LCD_CS, OUTPUT); pinMode(LCD_DC, OUTPUT); pinMode(LCD_BL, OUTPUT);
    digitalWrite(LCD_CS, HIGH); digitalWrite(LCD_BL, LOW);
    SPI.begin(LCD_SCK, LCD_MISO, LCD_MOSI, LCD_CS);
    command(0x01); delay(150);
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(LCD_CS, LOW); digitalWrite(LCD_DC, LOW); SPI.transfer(0xD3); digitalWrite(LCD_DC, HIGH);
    for (int i = 0; i < 4; ++i) id = (id << 8) | SPI.transfer(0);
    digitalWrite(LCD_CS, HIGH); SPI.endTransaction();
    // Manufacturer's IPS initialization sequence, adapted from ILI9341V_Init.txt.
    command(0xCF, {0x00, 0xC1, 0x30}); command(0xED, {0x64, 0x03, 0x12, 0x81});
    command(0xE8, {0x85, 0x00, 0x78}); command(0xCB, {0x39, 0x2C, 0x00, 0x34, 0x02});
    command(0xF7, {0x20}); command(0xEA, {0x00, 0x00}); command(0xC0, {0x13});
    command(0xC1, {0x13}); command(0xC5, {0x22, 0x35}); command(0xC7, {0xBD});
    command(0x21); command(0x36, {0x08}); command(0xB6, {0x0A, 0xA2});
    command(0x3A, {0x55}); command(0xF6, {0x01, 0x30}); command(0xB1, {0x00, 0x1B});
    command(0xF2, {0x00}); command(0x26, {0x01});
    command(0xE0, {0x0F,0x35,0x31,0x0B,0x0E,0x06,0x49,0xA7,0x33,0x07,0x0F,0x03,0x0C,0x0A,0x00});
    command(0xE1, {0x00,0x0A,0x0F,0x04,0x11,0x08,0x36,0x58,0x4D,0x07,0x10,0x0C,0x32,0x34,0x0F});
    command(0x11); delay(120); command(0x29);
    clear(rgb(8, 13, 28)); present(); digitalWrite(LCD_BL, HIGH);
    return true;
  }
  void clear(uint16_t color) { std::fill(pixels, pixels + Width * Height, wireColor(color)); }
  void dot(int x, int y, uint16_t color) {
    if (x >= 0 && y >= 0 && x < Width && y < Height) pixels[y * Width + x] = wireColor(color);
  }
  void rect(int x, int y, int w, int h, uint16_t color) {
    int left = std::max(0, x), top = std::max(0, y);
    int right = std::min(Width, x + w), bottom = std::min(Height, y + h);
    if (left >= right || top >= bottom) return;
    for (int row = top; row < bottom; ++row)
      std::fill(pixels + row * Width + left, pixels + row * Width + right, wireColor(color));
  }
  void circle(int cx, int cy, int radius, uint16_t color) {
    for (int dy = -radius; dy <= radius; ++dy) {
      int dx = static_cast<int>(sqrtf(radius * radius - dy * dy));
      rect(cx - dx, cy + dy, dx * 2 + 1, 1, color);
    }
  }
  void roundRect(int x, int y, int w, int h, int r, uint16_t color) {
    r = std::min(r, std::min(w, h) / 2);
    rect(x + r, y, w - 2*r, h, color); rect(x, y + r, w, h - 2*r, color);
    circle(x+r, y+r, r, color); circle(x+w-r-1, y+r, r, color);
    circle(x+r, y+h-r-1, r, color); circle(x+w-r-1, y+h-r-1, r, color);
  }
  void outline(int x, int y, int w, int h, uint16_t c) {
    rect(x,y,w,1,c); rect(x,y+h-1,w,1,c); rect(x,y,1,h,c); rect(x+w-1,y,1,h,c);
  }
  void text(const char* str, int x, int y, uint16_t color, int scale = 1) {
    while (*str) {
      char ch = *str++;
      const uint8_t* rows = glyph(ch);
      for (int gy = 0; gy < 7; ++gy)
        for (int gx = 0; gx < 5; ++gx)
          if (rows[gy] & (1 << (4 - gx))) rect(x+gx*scale,y+gy*scale,scale,scale,color);
      x += 6 * scale;
    }
  }
  void center(const char* str, int y, uint16_t color, int scale = 1) {
    text(str, (Width - static_cast<int>(strlen(str))*6*scale + scale)/2, y, color, scale);
  }
  void present() {
    command(0x2A, {0,0,0,239}); command(0x2B, {0,0,1,63});
    SPI.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(LCD_CS, LOW); digitalWrite(LCD_DC, LOW); SPI.transfer(0x2C); digitalWrite(LCD_DC, HIGH);
    SPI.writeBytes(reinterpret_cast<uint8_t*>(pixels), Width * Height * 2);
    digitalWrite(LCD_CS, HIGH); SPI.endTransaction();
  }
 private:
  const uint8_t* glyph(char c) {
    static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.-/!+<>='";
    static const uint8_t data[][7] = {
      {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
      {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
      {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
      {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
      {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
      {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
      {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
      {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
      {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
      {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
      {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
      {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
      {14,17,17,15,1,1,14},{0,4,4,0,4,4,0},{0,0,0,0,0,12,12},
      {0,0,0,31,0,0,0},{1,2,2,4,8,8,16},{4,4,4,4,4,0,4},
      {0,4,4,31,4,4,0},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},
      {0,0,31,0,31,0,0},{4,4,8,0,0,0,0}
    };
    static const uint8_t blank[7] = {};
    const char* found = strchr(chars, c);
    return found ? data[found - chars] : blank;
  }
};
