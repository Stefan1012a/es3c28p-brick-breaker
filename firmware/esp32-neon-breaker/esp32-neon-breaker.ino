// SPDX-FileCopyrightText: 2026 Neon Breaker contributors
// SPDX-License-Identifier: GPL-3.0-only

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "Screen.h"
#include "Game.h"
#include "SelfTest.h"

using breaker::Mode;
Screen screen;
breaker::Game game;
Mode pausedFrom = Mode::Playing;
Preferences preferences;
constexpr uint16_t BG = rgb(8,13,28), INK = rgb(235,245,255), MUTED = rgb(107,133,168);
constexpr uint16_t CYAN = rgb(66,232,224), PINK = rgb(249,91,162), GOLD = rgb(255,201,83);
const uint16_t palette[] = {PINK, rgb(255,150,102), GOLD, rgb(139,231,126), CYAN};
bool touchOnline = false, fingerDown = false, previousFinger = false, demo = false;
int touchX = 0, touchY = 0, chipId = -1, firmwareId = -1, touchEvents = 0;
uint32_t frames = 0, frameTicks = 0, lastTime = 0, lastReport = 0, lastSave = 0, frameNumber = 0;
uint32_t worstFrameMs = 0, slowFrames = 0;
float fps = 0, elapsed = 0;
int savedBest = 0;
int ruleChecks = 0;
bool targets[4] = {};
String serialLine;

int touchRegister(uint8_t reg) {
  Wire.beginTransmission(0x38); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(0x38, 1) != 1) return -1;
  return Wire.read();
}

void beginTouch() {
  pinMode(18, OUTPUT); digitalWrite(18, LOW); delay(10); digitalWrite(18, HIGH); delay(180);
  pinMode(17, INPUT_PULLUP);
  Wire.begin(16, 15, 400000); Wire.setTimeOut(20);
  Wire.beginTransmission(0x38); touchOnline = Wire.endTransmission() == 0;
  if (touchOnline) { chipId = touchRegister(0xA3); firmwareId = touchRegister(0xA6); }
}

void readTouch() {
  previousFinger = fingerDown; fingerDown = false;
  if (!touchOnline) return;
  Wire.beginTransmission(0x38); Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom(0x38, 5) != 5) return;
  uint8_t count = Wire.read() & 0x0F;
  uint8_t xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
  if (count < 1 || count > 2) return;
  int x = ((xh & 0x0F) << 8) | xl, y = ((yh & 0x0F) << 8) | yl;
  if (x >= 240 || y >= 320) return;
  touchX = x; touchY = y; fingerDown = true;
  if (!previousFinger) {
    ++touchEvents;
    if (Serial.availableForWrite() >= 48) Serial.printf("TOUCH x=%d y=%d\n",touchX,touchY);
  }
}

bool inside(int x, int y, int w, int h) {
  return touchX >= x && touchX < x+w && touchY >= y && touchY < y+h;
}

void button(const char* text, int y, uint16_t color) {
  screen.roundRect(28, y, 184, 36, 7, color);
  screen.center(text, y+14, BG);
}

void stars() {
  for (int i=0; i<26; ++i) {
    int x = (i*73 + 17) % 232 + 4;
    int y = (i*47 + static_cast<int>(elapsed * (i%3+1)*2)) % 264 + 53;
    screen.dot(x,y, i%5==0 ? MUTED : rgb(25,43,64));
  }
}

void drawTitle() {
  stars();
  screen.center("POCKET ARCADE / 01", 24, MUTED);
  screen.center("NEON", 61, CYAN, 4);
  screen.center("BREAKER", 100, INK, 3);
  for(int c=0;c<6;++c) screen.roundRect(11+c*37,142,32,12,2,palette[c%5]);
  float px = 120 + sinf(elapsed*1.8f)*58;
  screen.roundRect(static_cast<int>(px)-22,197,44,6,3,CYAN);
  screen.circle(120+static_cast<int>(sinf(elapsed*2.5f)*74),174+static_cast<int>(cosf(elapsed*3)*12),4,GOLD);
  screen.center("DRAG TO MOVE. TAP TO LAUNCH.", 221, MUTED);
  button("LET'S PLAY", 242, CYAN);
  screen.center("SCREEN + TOUCH TEST", 297, MUTED);
  if(!touchOnline) screen.center("TOUCH NOT DETECTED", 204, PINK);
}

void drawHud() {
  screen.text("NEON BREAKER", 10, 12, CYAN);
  char text[32]; snprintf(text,sizeof(text),"SCORE %04d",game.score);
  screen.text(text,10,31,INK);
  snprintf(text,sizeof(text),"WAVE %d",game.wave); screen.text(text,114,31,MUTED);
  for(int i=0;i<game.lives;++i) screen.circle(173+i*10,15,3,PINK);
  screen.roundRect(210,7,24,27,5,rgb(24,41,61));
  screen.rect(218,15,3,11,INK); screen.rect(224,15,3,11,INK);
  screen.rect(5,49,230,1,rgb(32,56,75));
}

void drawGame() {
  stars(); drawHud();
  screen.rect(3,54,1,246,rgb(24,43,66)); screen.rect(236,54,1,246,rgb(24,43,66));
  for(int r=0;r<breaker::ROWS;++r) for(int c=0;c<breaker::COLS;++c) {
    if(!game.bricks[r][c]) continue;
    int x=9+c*37,y=77+r*19;
    screen.roundRect(x,y,33,14,3,palette[r]);
    screen.rect(x+3,y+2,27,1,rgb(240,245,240));
    if(game.bricks[r][c]==2) screen.rect(x+7,y+9,19,2,INK);
  }
  screen.roundRect(static_cast<int>(game.paddle)-23,288,46,7,3,CYAN);
  screen.rect(static_cast<int>(game.paddle)-16,289,32,1,INK);
  if(game.mode==Mode::Playing) {
    for(int i=4;i>0;--i) screen.circle(static_cast<int>(game.x-game.vx*0.007f*i),
      static_cast<int>(game.y-game.vy*0.007f*i),2,rgb(40+i*3,58+i*4,70+i*8));
  }
  screen.circle(static_cast<int>(game.x),static_cast<int>(game.y),4,GOLD);
  screen.circle(static_cast<int>(game.x)-1,static_cast<int>(game.y)-1,1,INK);
  if(game.mode==Mode::Serving) {
    screen.center("TAP TO LAUNCH",223,INK);
    screen.center("DRAG ANYWHERE TO STEER",240,MUTED);
  }
  if(demo) screen.center("DEMO - TOUCH TO TAKE OVER",307,MUTED);
  else screen.center("KEEP THE BALL IN PLAY",307,MUTED);
  if(game.mode==Mode::Paused || game.mode==Mode::GameOver || game.mode==Mode::WaveClear) {
    screen.roundRect(15,152,210,116,9,rgb(18,30,50));
    screen.outline(18,155,204,110,rgb(45,72,94));
    const char* title=game.mode==Mode::Paused?"TAKE A BREATHER":game.mode==Mode::WaveClear?"WAVE CLEAR!":"NICE RUN!";
    screen.center(title,173,game.mode==Mode::WaveClear?CYAN:INK,2);
    char text[40]; snprintf(text,sizeof(text),"SCORE %d / BEST %d",game.score,game.best);
    screen.center(text,200,MUTED);
    button(game.mode==Mode::Paused?"RESUME":game.mode==Mode::WaveClear?"NEXT WAVE":"PLAY AGAIN",219,CYAN);
  }
}

void drawDiagnostics() {
  screen.text("< BACK",10,15,CYAN);
  screen.text("DISPLAY TEST",105,15,INK);
  const uint16_t colors[]={rgb(255,0,0),rgb(0,255,0),rgb(0,0,255),rgb(255,255,255)};
  for(int i=0;i<4;++i) screen.rect(i*60,35,60,20,colors[i]);
  const int xs[]={23,216,23,216}, ys[]={82,82,270,270};
  int count=0;
  for(int i=0;i<4;++i) {
    count+=targets[i];
    screen.circle(xs[i],ys[i],13,targets[i]?CYAN:rgb(54,72,92));
    screen.circle(xs[i],ys[i],9,BG);
    if(targets[i]) screen.circle(xs[i],ys[i],4,CYAN);
  }
  screen.center("TOUCH ALL FOUR CIRCLES",116,INK);
  char text[40]; snprintf(text,sizeof(text),"TARGETS %d/4",count); screen.center(text,142,CYAN,2);
  snprintf(text,sizeof(text),"X:%03d Y:%03d",touchX,touchY); screen.center(text,174,MUTED,2);
  snprintf(text,sizeof(text),"FPS %.0f  TOUCHES %d",fps,touchEvents); screen.center(text,205,MUTED);
  screen.center(touchOnline?"FT6336 TOUCH CONNECTED":"TOUCH NOT DETECTED",226,touchOnline?CYAN:PINK);
  screen.center(count==4?"ALL CORNERS REACHED!":"DRAG TO CHECK TRACKING",299,count==4?CYAN:MUTED);
  if(fingerDown) { screen.circle(touchX,touchY,7,PINK); screen.circle(touchX,touchY,3,INK); }
}

void handleInput() {
  bool pressed=fingerDown && !previousFinger;
  if(fingerDown && demo) { demo=false; game.best=savedBest; game.newGame(); }
  if(game.mode==Mode::Title) {
    if(pressed && inside(20,237,200,46)) game.newGame();
    else if(pressed && touchY>=286) { game.mode=Mode::Diagnostics; memset(targets,0,sizeof(targets)); }
  } else if(game.mode==Mode::Diagnostics) {
    if(pressed && inside(0,0,80,32)) game.mode=Mode::Title;
    else if(fingerDown) {
      const int xs[]={23,216,23,216},ys[]={82,82,270,270};
      for(int i=0;i<4;++i) if(abs(touchX-xs[i])<18 && abs(touchY-ys[i])<18) targets[i]=true;
    }
  } else if(game.mode==Mode::Serving || game.mode==Mode::Playing) {
    if(pressed && inside(202,0,38,45)) {
      pausedFrom=game.mode;
      game.mode=Mode::Paused;
    } else if(fingerDown && touchY>45) {
      game.move(touchX);
      if(pressed && game.mode==Mode::Serving) game.launch();
    }
  } else if(pressed && inside(20,215,200,45)) {
    if(game.mode==Mode::Paused) game.mode=pausedFrom;
    else if(game.mode==Mode::WaveClear) game.nextWave();
    else game.newGame();
  }
  static bool previousBoot=false;
  bool boot=digitalRead(0)==LOW;
  if(boot && !previousBoot) { demo=false; game.best=savedBest; game.mode=Mode::Title; }
  previousBoot=boot;
}

const char* modeName() {
  switch(game.mode) {
    case Mode::Title:return "title"; case Mode::Serving:return "serving"; case Mode::Playing:return "playing";
    case Mode::Paused:return "paused"; case Mode::GameOver:return "game_over"; case Mode::WaveClear:return "wave_clear";
    default:return "diagnostics";
  }
}

void report() {
  Serial.printf("STATUS {\"game\":\"neon-breaker\",\"mode\":\"%s\",\"score\":%d,\"best\":%d,\"lives\":%d,\"wave\":%d,\"fps\":%.1f,\"touch_online\":%s,\"touches\":%d,\"lcd_id\":%lu,\"frames\":%lu,\"hits\":%d,\"paddle_hits\":%d,\"rule_checks\":%d,\"worst_frame_ms\":%lu,\"slow_frames\":%lu}\n",
    modeName(),game.score,game.best,game.lives,game.wave,fps,touchOnline?"true":"false",touchEvents,
    static_cast<unsigned long>(screen.id),static_cast<unsigned long>(frameNumber),game.hits,game.paddleHits,ruleChecks,
    static_cast<unsigned long>(worstFrameMs),static_cast<unsigned long>(slowFrames));
}

void serialCommands() {
  while(Serial.available()) {
    char c=Serial.read();
    if(c=='\r') continue;
    if(c!='\n') { if(serialLine.length()<40) serialLine+=c; continue; }
    serialLine.trim(); serialLine.toUpperCase();
    if(serialLine=="STATUS") report();
    else if(serialLine=="HOME") { demo=false; game.best=savedBest; game.mode=Mode::Title; Serial.println("OK HOME"); }
    else if(serialLine=="DEMO") { game.newGame(); game.launch(); demo=true; Serial.println("OK DEMO"); }
    else if(serialLine=="TEST") { game.mode=Mode::Diagnostics; memset(targets,0,sizeof(targets)); Serial.println("OK TEST"); }
    else if(serialLine=="FRAME") {
      Serial.setTxTimeoutMs(100); // Explicit capture may wait for the host to receive the frame.
      Serial.printf("FRAME 240 320 %d\n",240*320*2);
      Serial.write(reinterpret_cast<uint8_t*>(screen.pixels),240*320*2);
      Serial.println("\nEND_FRAME");
      Serial.setTxTimeoutMs(0);
      lastTime=millis(); // Explicit inspection is outside normal game frame timing.
    }
    serialLine="";
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0); // Never pause gameplay when the computer stops reading USB logs.
  pinMode(0,INPUT_PULLUP);
  pinMode(1,OUTPUT); digitalWrite(1,HIGH); // Keep the unused audio amplifier muted.
  preferences.begin("neon-breaker",false);
  savedBest=preferences.getInt("best",0); game.best=savedBest;
  ruleChecks=runGameChecks();
  if(!screen.begin()) { Serial.println("FATAL framebuffer allocation failed"); while(true) delay(1000); }
  beginTouch(); game.loadBricks();
  Serial.printf("NEON_BREAKER READY LCD=0x%08lx TOUCH=%s CHIP=0x%02x FW=0x%02x PSRAM=%lu FLASH=%lu\n",
    static_cast<unsigned long>(screen.id),touchOnline?"OK":"MISSING",chipId,firmwareId,
    static_cast<unsigned long>(ESP.getPsramSize()),static_cast<unsigned long>(ESP.getFlashChipSize()));
  lastTime=millis(); frameTicks=lastTime;
}

void loop() {
  uint32_t now=millis();
  uint32_t frameMs=now-lastTime;
  worstFrameMs=std::max(worstFrameMs,frameMs);
  if(frameMs>100) ++slowFrames;
  float dt=std::min(frameMs/1000.0f,0.08f); lastTime=now; elapsed+=dt;
  readTouch(); handleInput(); serialCommands();
  if(demo) {
    game.move(game.x + sinf(elapsed*1.3f)*12);
    if(game.mode==Mode::Serving) game.launch();
    if(game.mode==Mode::WaveClear) game.nextWave();
    if(game.mode==Mode::GameOver) { game.newGame(); game.launch(); }
  }
  game.tick(dt);
  screen.clear(BG);
  if(game.mode==Mode::Title) drawTitle();
  else if(game.mode==Mode::Diagnostics) drawDiagnostics();
  else drawGame();
  screen.present(); ++frames; ++frameNumber;
  if(now-frameTicks>=1000) { fps=frames*1000.0f/(now-frameTicks); frames=0; frameTicks=now; }
  if(now-lastReport>=5000) {
    if(Serial.availableForWrite()>=512) report();
    lastReport=now;
  }
  if(!demo && game.best>savedBest && now-lastSave>=3000) {
    savedBest=game.best; preferences.putInt("best",savedBest); lastSave=now;
  }
  uint32_t spent=millis()-now;
  delay(spent<33?33-spent:1);
}
