#include "../../../desk_pet/candle.h"

static uint16_t pixels[320*240];
static candle::Face face;
static candle::Input controls(int mood,int shape,int flags,float x,float y) {
  candle::Input in;
  in.mood=static_cast<candle::Mood>(mood);
  in.shape=static_cast<candle::Shape>(shape);
  in.chat=flags&1;
  in.talking=flags&2;
  in.steer=flags&4;
  in.follow=flags&16;
  in.effects=!(flags&32);
  in.x=x; in.y=y;
  return in;
}

// Two eyes (49 floats each), then up to four accents (24 coordinates, RGB, opacity).
extern "C" float* paths(uint32_t ms,int mood,int shape,int flags,float x,float y) {
  static float result[98+4*26];
  float* out=result;
  face.paths(ms,controls(mood,shape,flags,x,y),
    [&](const candle::Outline& body,const candle::Outline& pupil,float visible) {
      for(auto v:body.p) { *out++=v.x; *out++=v.y; }
      for(auto v:pupil.p) { *out++=v.x; *out++=v.y; }
      *out++=visible;
    });
  face.accents([&](const candle::Outline& path,uint32_t color,float alpha) {
    for(auto v:path.p) { *out++=v.x; *out++=v.y; }
    *out++=float(color);
    *out++=alpha;
  });
  while(out<result+202) { out[25]=0; out+=26; }
  return result;
}

extern "C" uint16_t* frame(uint32_t ms,int mood,int shape,int flags,float x,float y,
                           uint32_t shell,uint32_t light) {
  auto in=controls(mood,shape,flags,x,y);
  if (flags&8) { in.shell=shell; in.light=light; }
  face.draw(pixels,ms,in);
  return pixels;
}
