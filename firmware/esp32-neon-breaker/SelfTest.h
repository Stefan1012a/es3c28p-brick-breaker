// SPDX-FileCopyrightText: 2026 Neon Breaker contributors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include "Game.h"

// Execute the same game rules on the device before opening the title screen.
inline int runGameChecks() {
  using namespace breaker;
  int passed = 0;
  {
    Game g; g.newGame(); g.launch(); g.x=7; g.y=220; g.vx=-100; g.vy=0; g.tick(0.02f);
    passed += g.x>=7 && g.vx>0;
  }
  {
    Game g; g.newGame(); g.launch(); g.x=120; g.y=284; g.vx=0; g.vy=200; g.tick(0.02f);
    passed += g.vy<0 && g.paddleHits==1;
  }
  {
    Game g; g.newGame(); g.launch(); g.x=20; g.y=324; g.vx=0; g.vy=80; g.tick(0.02f);
    passed += g.lives==2 && g.mode==Mode::Serving;
  }
  {
    Game g; g.newGame(); g.launch(); g.lives=1; g.x=20; g.y=324; g.vx=0; g.vy=80; g.tick(0.02f);
    passed += g.lives==0 && g.mode==Mode::GameOver;
  }
  {
    Game g; g.newGame(); g.launch(); g.x=99; g.y=172; g.vx=0; g.vy=-200; g.tick(0.025f);
    passed += g.bricks[4][2]==0 && g.score==10 && g.vy>0;
  }
  {
    Game g; g.newGame(); g.launch();
    for(int r=0;r<ROWS;++r) for(int c=0;c<COLS;++c) g.bricks[r][c]=0;
    g.bricks[4][2]=1; g.x=99; g.y=172; g.vx=0; g.vy=-200; g.tick(0.025f);
    passed += g.mode==Mode::WaveClear && g.best==10;
  }
  return passed;
}
