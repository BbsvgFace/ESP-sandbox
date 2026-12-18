#include "../candle.h"

static uint16_t pixels[320*240];
static candle::Face face;
extern "C" uint16_t* frame(uint32_t ms,int mood,int shape,int flags,float x,float y,
                           uint32_t shell,uint32_t light) {
  candle::Input in;
  in.mood=static_cast<candle::Mood>(mood);
  in.shape=static_cast<candle::Shape>(shape);
  in.chat=flags&1;
  in.talking=flags&2;
  in.steer=flags&4;
  in.follow=flags&16;
  in.x=x; in.y=y;
  if (flags&8) { in.shell=shell; in.light=light; }
  face.draw(pixels,ms,in);
  return pixels;
}
