// SPDX-FileCopyrightText: 2026 Neon Breaker contributors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace breaker {
constexpr int W = 240, H = 320, COLS = 6, ROWS = 5;
constexpr float PADDLE_Y = 288, HALF_PADDLE = 23, RADIUS = 3;
enum class Mode { Title, Serving, Playing, Paused, GameOver, WaveClear, Diagnostics };

struct Game {
  Mode mode = Mode::Title;
  float paddle = 120, x = 120, y = 278, vx = 85, vy = -170;
  int score = 0, best = 0, lives = 3, wave = 1;
  uint8_t bricks[ROWS][COLS] = {};
  int hits = 0, broken = 0, paddleHits = 0;

  static float clamp(float value, float low, float high) { return std::max(low, std::min(high, value)); }
  void loadBricks() {
    for (int r = 0; r < ROWS; ++r)
      for (int c = 0; c < COLS; ++c) bricks[r][c] = (r == 0 ? 2 : 1);
  }
  void newGame() {
    score = 0; lives = 3; wave = 1; hits = 0; broken = 0; paddleHits = 0;
    paddle = 120; loadBricks(); serve();
  }
  void serve() { mode = Mode::Serving; x = paddle; y = PADDLE_Y - 9; }
  void launch() {
    if (mode != Mode::Serving) return;
    vx = 85; vy = -170 - std::min(50, (wave - 1) * 12); mode = Mode::Playing;
  }
  void move(float position) {
    paddle = clamp(position, HALF_PADDLE + 5, W - HALF_PADDLE - 5);
    if (mode == Mode::Serving) x = paddle;
  }
  void nextWave() { ++wave; loadBricks(); serve(); }
  void tick(float seconds) {
    if (mode != Mode::Playing) return;
    seconds = std::min(seconds, 0.08f);
    const int steps = std::max(1, static_cast<int>(std::ceil(seconds / 0.006f)));
    const float dt = seconds / steps;
    for (int step = 0; step < steps && mode == Mode::Playing; ++step) {
      const float oldX = x, oldY = y;
      x += vx * dt; y += vy * dt;
      if (x < 7) { x = 7; vx = std::abs(vx); }
      if (x > W - 7) { x = W - 7; vx = -std::abs(vx); }
      if (y < 57) { y = 57; vy = std::abs(vy); }
      if (vy > 0 && oldY + RADIUS <= PADDLE_Y + 3 && y + RADIUS >= PADDLE_Y &&
          x + RADIUS >= paddle - HALF_PADDLE && x - RADIUS <= paddle + HALF_PADDLE) {
        const float offset = clamp((x - paddle) / HALF_PADDLE, -1, 1);
        const float speed = std::min(300.0f, 205.0f + wave * 9 + hits * 0.65f);
        vx = offset * speed * 0.85f;
        if (std::abs(vx) < 28) vx = (vx < 0 ? -28 : 28);
        vy = -std::sqrt(speed * speed - vx * vx);
        y = PADDLE_Y - RADIUS - 0.1f;
        ++paddleHits;
      }
      bool collided = false;
      for (int r = 0; r < ROWS && !collided; ++r) {
        for (int c = 0; c < COLS; ++c) {
          if (!bricks[r][c]) continue;
          const float left = 9 + c * 37, top = 77 + r * 19;
          const float right = left + 33, bottom = top + 14;
          const float closestX = clamp(x, left, right), closestY = clamp(y, top, bottom);
          const float dx = x - closestX, dy = y - closestY;
          if (dx * dx + dy * dy > RADIUS * RADIUS) continue;
          --bricks[r][c]; ++hits;
          score += (bricks[r][c] ? 5 : 10);
          if (!bricks[r][c]) ++broken;
          best = std::max(best, score);
          if (oldX + RADIUS <= left || oldX - RADIUS >= right) vx = -vx;
          else vy = -vy;
          x = oldX; y = oldY;
          collided = true;
          break;
        }
      }
      bool remaining = false;
      for (int r = 0; r < ROWS; ++r) for (int c = 0; c < COLS; ++c) remaining |= bricks[r][c] != 0;
      if (!remaining) { mode = Mode::WaveClear; break; }
      if (y > H + RADIUS) {
        --lives;
        if (!lives) mode = Mode::GameOver;
        else serve();
      }
    }
  }
};
}
