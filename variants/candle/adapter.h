#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "brain.h"
#include "candle.h"

static LGFX_Sprite g;
static struct CandleFace {
  Mood mood=NORMAL;
  bool chat=false, talking=false, forced=false;
  float fgx=0, fgy=0, s=1;
  candle::Face eyes;
  void draw() {
    static constexpr candle::Mood moods[] = {
      candle::Rest,candle::Happy,candle::Curious,candle::Sleepy,candle::Asleep,
      candle::Angry,candle::Scared,candle::Love,candle::Sad,candle::Listening,candle::Thinking
    };
    static_assert(THINKING==10, "Check candle mood mapping against brain.h");
    candle::Input in;
    in.mood=moods[mood];
    in.shape=static_cast<candle::Shape>(pet.pupil);
    in.shell=LOOKS[pet.look].white;
    in.light=LOOKS[pet.look].pupil;
    in.chat=chat;
    in.talking=talking;
    in.steer=forced;
    in.x=fgx;
    in.y=fgy;
    eyes.draw(static_cast<uint16_t*>(g.getBuffer()),millis(),in);
    s=eyes.scale();
  }
} face;
