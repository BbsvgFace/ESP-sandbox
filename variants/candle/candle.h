#pragma once
#include <stdint.h>
#include "glance.h"
#ifdef __wasm__
extern "C" float sinf(float);
extern "C" float expf(float);
#else
#include <math.h>
#endif

// 320 x 240, RGB565 in display byte order. No Arduino dependencies or heap allocations.
namespace candle {
enum Mood { Rest, Happy, Curious, Sleepy, Asleep, Angry, Scared, Love, Sad, Listening, Thinking };
enum Shape { Circle, Cat, Acorn, Dot };
struct Input {
  Mood mood = Rest;
  Shape shape = Circle;
  bool chat = false, talking = false, steer = false;
  float x = 0, y = 0; // normalized, positive down and right
  uint32_t shell = 0x96394A, light = 0xF8FBBA;
};

inline float mix(float a, float b, float t) { return a + (b-a)*t; }
inline float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float ease(float v) {
  v = clamp(v, 0, 1);
  return v*v*(3-2*v);
}
struct Point { float x, y; };
struct Curve {
  Point p[4];
  Point at(float t) const {
    float a=1-t, b=a*a*a, c=3*a*a*t, d=3*a*t*t, e=t*t*t;
    return {b*p[0].x+c*p[1].x+d*p[2].x+e*p[3].x,
            b*p[0].y+c*p[1].y+d*p[2].y+e*p[3].y};
  }
};
// Each half runs left to right in eye space, from the temple to the nose.
// The middle knots can slide independently, which keeps the silhouette soft
// as the upper lid rolls over the pupil.
struct Outline { Point p[12]; };
constexpr Outline open = {{
  {-62,-8},{-62,-42},{-26,-56},{8,-56},{45,-56},{62,-31},{62,0},
  {62,33},{35,56},{4,56},{-32,56},{-62,30}
}};
constexpr Outline wide = {{
  {-61,-10},{-61,-50},{-36,-72},{-8,-72},{30,-72},{61,-31},{61,7},
  {61,45},{38,72},{6,72},{-33,72},{-61,36}
}};
constexpr Outline low = {{
  {-56,13},{-56,6},{-41,13},{-12,12},{30,11},{56,-9},{56,14},
  {56,38},{24,46},{-2,46},{-32,46},{-56,34}
}};
constexpr Outline shut = {{
  {-55,17},{-50,26},{-31,34},{0,34},{33,34},{49,27},{55,17},
  {55,30},{31,39},{0,39},{-31,39},{-55,31}
}};
constexpr Outline smile = {{
  {-55,12},{-55,-12},{-26,-37},{0,-37},{26,-37},{55,-12},{55,12},
  {43,0},{23,-13},{0,-13},{-23,-13},{-43,0}
}};
constexpr Outline stern = {{
  {-59,-21},{-59,-41},{-32,-25},{-3,-15},{24,-6},{59,0},{59,9},
  {59,36},{32,50},{1,50},{-35,50},{-59,17}
}};
constexpr Outline roundPupil = {{
  {-1,0},{-1,-.55f},{-.56f,-1},{0,-1},{.58f,-1},{1,-.52f},{1,.07f},
  {1,.54f},{.49f,1},{.04f,1},{-.45f,1},{-1,.55f}
}};
inline Point blend(Point a, Point b, float t) { return {mix(a.x,b.x,t),mix(a.y,b.y,t)}; }
struct Pose {
  float wide=0, low=0, shut=0, smile=0, stern=0;
  float dilation=1, roll=0, lift=0, squish=0;
  float gx=0, gy=0, chat=0, speech=0, track=0, steer=0;
  float rx=33, ry=35;
  void follow(const Pose& b, float dt) {
    const float k=1-expf(-dt/85), quick=1-expf(-dt/41);
    auto step=[&](float& a,float v){ a=mix(a,v,k); };
    step(wide,b.wide); step(low,b.low); step(shut,b.shut); step(smile,b.smile);
    step(stern,b.stern); step(dilation,b.dilation);
    step(roll,b.roll); step(lift,b.lift); step(squish,b.squish);
    step(chat,b.chat); step(speech,b.speech); step(rx,b.rx); step(ry,b.ry);
    step(track,b.track); steer=mix(steer,b.steer,quick);
    gx=mix(gx,b.gx,quick); gy=mix(gy,b.gy,quick);
  }
};

struct Color {
  int r,g,b;
  explicit Color(uint32_t rgb):r(rgb>>16 & 255),g(rgb>>8 & 255),b(rgb & 255) {}
  static uint16_t pack(int r,int g,int b) {
    return __builtin_bswap16(uint16_t(((r>>3)<<11)|((g>>2)<<5)|(b>>3)));
  }
  uint16_t solid() const { return pack(r,g,b); }
};

// Four horizontal samples per column. Vertical coverage is integrated in
// sixteenths of a pixel. Only the few edge pixels need color blending.
class Raster {
  static constexpr int N=4;
  struct Span { int16_t top, bottom; };
  struct Column { Span eye[N], pupil[N]; };
  Column cols[160];
  int start, count;
  void segment(Point a, Point b, bool upper, bool pupil) {
    if (b.x<a.x) { Point tmp=a; a=b; b=tmp; }
    if (b.x<=a.x) return;
    const float slope=(b.y-a.y)/(b.x-a.x);
    int i=int((a.x-start)*N+.5f);
    if (i<0) i=0;
    const int end=int((b.x-start)*N+.5f);
    for (;i<end && i<count*N;++i) {
      Span &s=(pupil ? cols[i/N].pupil : cols[i/N].eye)[i%N];
      float y=a.y+(start+(i+.5f)/N-a.x)*slope;
      (upper?s.top:s.bottom)=int16_t(y*16+.5f);
    }
  }
  void path(const Outline& o, bool pupil) {
    for (int j=0;j<12;j+=3) {
      Curve c={{o.p[j],o.p[j+1],o.p[j+2],o.p[(j+3)%12]}};
      Point a=c.p[0];
      for (int i=1;i<=16;i++) {
        Point b=c.at(i/16.f);
        segment(a,b,j<6,pupil);
        a=b;
      }
    }
  }
  static int overlap(Span s, int y) {
    int a=s.top>y?s.top:y, b=s.bottom<y+16?s.bottom:y+16;
    return b>a?b-a:0;
  }
public:
  void paint(uint16_t* buf,const Outline& eye,const Outline& pupil,
             Color body,Color dot,float visible) {
    float l=eye.p[0].x, r=eye.p[6].x;
    if (r<l) { float tmp=l;l=r;r=tmp; }
    start=int(clamp(l,0,320));
    count=int(clamp(r+1,0,320))-start;
    if (count<=0 || count>160) return;
    for(int i=0;i<count;i++) cols[i]=Column{};
    path(eye,false);
    if (visible>0) path(pupil,true);
    const int alpha=int(visible*64+.5f);
    const uint16_t ink=body.solid(), glow=dot.solid();
    for(int i=0;i<count;i++) {
      Column& c=cols[i];
      int lo=3840,hi=0,innerTop=0,innerBottom=3840;
      int pLo=3840,pHi=0,pTop=0,pBottom=3840;
      for(int j=0;j<N;j++) {
        Span a=c.eye[j],b=c.pupil[j];
        if(a.bottom>a.top && a.top<lo) lo=a.top;
        if(a.bottom>hi) hi=a.bottom;
        if(a.top>innerTop) innerTop=a.top;
        if(a.bottom<innerBottom) innerBottom=a.bottom;
        if(b.bottom>b.top && b.top<pLo) pLo=b.top;
        if(b.bottom>pHi) pHi=b.bottom;
        if(b.top>pTop) pTop=b.top;
        if(b.bottom<pBottom) pBottom=b.bottom;
      }
      if(lo<0) lo=0;
      if(hi>3840) hi=3840;
      for(int y=lo/16*16;y<hi;y+=16) {
        uint16_t& out=buf[(y/16)*320+start+i];
        if(y>=innerTop && y+16<=innerBottom) {
          if(y>=pHi || y+16<=pLo) { out=ink; continue; }
          if(y>=pTop && y+16<=pBottom && alpha==64) { out=glow; continue; }
        }
        int coverage=0, bright=0;
        for(int j=0;j<N;j++) {
          Span a=c.eye[j],b=c.pupil[j];
          coverage+=overlap(a,y);
          if(b.top<a.top) b.top=a.top;
          if(b.bottom>a.bottom) b.bottom=a.bottom;
          bright+=overlap(b,y);
        }
        bright=(bright*alpha+32)>>6;
        int base=coverage-bright;
        out=Color::pack((base*body.r+bright*dot.r+32)>>6,
                        (base*body.g+bright*dot.g+32)>>6,
                        (base*body.b+bright*dot.b+32)>>6);
      }
    }
  }
};

class Face {
  Pose p;
  Raster raster;
  uint32_t previous=0, age=0, seed=0xa8e571u;
  uint32_t lookAt=1150, blinkAt=5800, blinkStart=0;
  bool started=false, blinking=false, twice=false;
  float glanceX=0, glanceY=0;
  // Cubic interpolation preserves velocity across sampled gaze positions.
  float key(int field) const {
    constexpr int last=sizeof glance/sizeof glance[0]-1;
    float f=age%15000u>14500 ? 0 : clamp((age%15000u)*.01f,0,last);
    int n=int(f);
    if (n==last) return glance[last][field];
    float a=glance[n?n-1:0][field], b=glance[n][field];
    float c=glance[n+1][field], d=glance[n+1<last?n+2:last][field];
    float u=f-n;
    return b+.5f*u*(c-a+u*(2*a-5*b+4*c-d+u*(3*(b-c)+d-a)));
  }
  uint32_t randomWord() {
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; return seed;
  }
  static bool reached(uint32_t now,uint32_t when) { return int32_t(now-when)>=0; }
  float blink() {
    if (!blinking && reached(age,blinkAt)) {
      blinking=true;
      blinkStart=blinkAt;
    }
    if (!blinking) return 0;
    uint32_t elapsed=age-blinkStart;
    if(elapsed<82) return ease(elapsed/82.f);
    if(elapsed<126) return 1;
    if(elapsed<284) return 1-ease((elapsed-126)/158.f);
    blinking=false;
    twice=!twice && randomWord()%5==0;
    blinkAt=age+(twice?96:2050+randomWord()%3000);
    return 0;
  }
  Pose target(const Input& in, float t) {
    Pose a;
    a.chat=in.chat;
    a.speech=in.talking;
    if(reached(age,lookAt)) {
      glanceX=(int(randomWord()%201)-100)*.0065f;
      glanceY=(int(randomWord()%201)-100)*.0055f;
      if(randomWord()%3==0) glanceX=glanceY=0;
      lookAt=age+850+randomWord()%2100;
    }
    a.gx=glanceX; a.gy=glanceY;
    switch(in.shape) {
      case Cat:   a.rx=7.5f; a.ry=48; break;
      case Acorn: a.rx=30; a.ry=61; break;
      case Dot:   a.rx=6.5f; a.ry=9; break;
      default: break;
    }
    switch(in.mood) {
      case Happy: a.smile=1; a.lift=-5-6*sinf(10*t); break;
      case Curious: a.roll=.095f; a.wide=.5f; a.squish=.085f; a.gy=-.48f; break;
      case Sleepy: a.low=1; a.gy=.03f; a.lift=4; a.roll=.038f; break;
      case Asleep: a.shut=1; a.lift=5; a.roll=.045f; break;
      case Angry: a.stern=1; a.dilation=.7f; a.gx=0; a.gy=.4f; break;
      case Scared: a.wide=1; a.dilation=.38f; a.gx=.13f*sinf(21*t); a.gy=0; break;
      case Love: a.dilation=1.26f+.07f*sinf(7*t); a.gx=0; a.gy=-.1f; a.lift=-3; break;
      case Sad: a.low=.53f; a.roll=-.048f; a.gy=.84f; a.dilation=.87f; a.lift=7; break;
      case Listening: a.wide=.88f; a.lift=-7; a.gx=0; a.gy=-.12f; break;
      case Thinking: a.low=.27f; a.gx=.84f; a.gy=-.92f; a.roll=-.09f; break;
      default:
        a.track=(!in.chat && !in.steer) ? 1.f : 0.f;
        // A slow stretch punctuates the shorter gaze shifts.
        a.wide=ease((sinf(t*1.256637f-2)-.52f)/.48f)*.86f;
        // An occasional long, heavy-lidded blink between stretches.
        if (!in.steer && !in.chat) {
          float beat=(age%15000u)*.001f;
          a.low=ease((beat-9.2f)/.65f)*(1-ease((beat-10.6f)/.45f));
          a.shut=ease((beat-10.15f)/.26f)*(1-ease((beat-10.65f)/.32f));
          a.gy=mix(a.gy,0,a.low);
        }
        a.roll=.07f*sinf(t*1.570796f); break;
    }
    if(in.chat) { a.gx=.95f; a.gy=0; }
    if(in.steer) {
      a.gx=clamp(in.x,-1,1); a.gy=clamp(in.y,-1,1);
      a.roll=.08f*a.gx; a.wide=.4f; a.steer=1;
    }
    return a;
  }
  void eye(uint16_t* buf,const Input& in,float t,float close,int dir) {
    float s=scale(), size=s*(1-dir*p.squish);
    float roll=p.roll;
    float cx=mix(160,53,p.chat)-dir*68*s+14*p.gx*p.steer*s;
    float cy=mix(132,111,p.chat)+s*(p.lift+3*sinf(t*3.141593f)-dir*68*roll-8*p.wide);
    cy+=p.gy*15*p.steer*s;
    float stretch=1+.024f*sinf(t*3.141593f)+p.speech*.055f*sinf(t*17);
    float beat=float(age%15000u);
    float weight=p.track*(1-ease((beat-4200)/530)+ease((beat-14500)/500));
    weight*=1-ease(p.chat/.55f);
    float lid=ease((beat-3540)/190)*(1-ease((beat-3790)/235));
    close=mix(close,lid,weight);
    int base=dir==1?0:8;
    float k[8]={};
    if(weight>0) for(int j=0;j<8;j++) k[j]=key(base+j);
    auto project=[&](Point v) -> Point {
      return {cx+dir*v.x*size*(1+dir*.085f*p.gx*p.steer),
              cy+(stretch*v.y+dir*v.x*roll)*size};
    };
    Outline body, pupil;
    const float closed=mix(p.shut,1,close*(1-p.smile));
    float inward=18*(1-.68f*__builtin_fabsf(p.gx));
    float px=inward+dir*p.gx*24-2.5f*dir;
    float py=-3+25*p.gy+6*p.wide;
    for(int i=0;i<12;i++) {
      Point v=blend(open.p[i],wide.p[i],p.wide);
      v=blend(v,low.p[i],p.low);
      v=blend(v,stern.p[i],p.stern);
      v=blend(v,smile.p[i],p.smile);
      v=blend(v,shut.p[i],closed);
      body.p[i]=project(v);
      Point q=roundPupil.p[i];
      float h=p.ry*p.dilation;
      pupil.p[i]=project({px+q.x*p.rx*p.dilation,py+q.y*h});
      if(weight>0) {
        Point z=blend(wide.p[i],shut.p[i],closed);
        constexpr float fit=1.26f;
        Point eyeKey={160+fit*(k[0]-160+dir*z.x*k[2]/61),
                      120+fit*(k[1]-120+z.y*k[3]/mix(72,56,closed))};
        Point dotKey={160+fit*(k[4]-160+dir*q.x*k[6]*p.rx/33),
                      120+fit*(k[5]-120+q.y*k[7]*p.ry/35)};
        body.p[i]=blend(body.p[i],eyeKey,weight);
        pupil.p[i]=blend(pupil.p[i],dotKey,weight);
      }
    }
    raster.paint(buf,body,pupil,Color(in.shell),Color(in.light),
                 (1-ease((closed-.65f)/.32f))*(1-ease(p.smile/.8f)));
  }
public:
  float scale() const { return mix(1,.355f,p.chat); }
  // Pauses and millis() wrap are safe. Keep one instance alive across frames.
  void draw(uint16_t* buf,uint32_t ms,const Input& in) {
    uint32_t dt=started ? ms-previous : 0;
    previous=ms;
    age+=dt;
    float t=(age%200000u)*.001f;
    Pose goal=target(in,t);
    if(!started) { p=goal; started=true; }
    else p.follow(goal,float(dt>500?500:dt));
    float k=blink();
    if(in.steer) k=0;
    for(int i=0;i<320*240;i++) buf[i]=0;
    eye(buf,in,t,k,1);
    eye(buf,in,t,k,-1);
  }
};
} // namespace candle
