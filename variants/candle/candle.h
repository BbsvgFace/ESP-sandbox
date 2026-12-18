#pragma once
#include <stdint.h>
#include "glance.h"
#include "motion.h"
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
  bool chat = false, talking = false, steer = false, follow = false;
  float x = 0, y = 0; // normalized, positive down and right
  uint32_t shell = 0x96394A, light = 0xF8FBBA;
  bool effects = true;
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
// Monotone upper and lower edges for the same antialiased rasterizer as the eyes.
constexpr Outline sparkle = {{
  {-1,0},{-.24f,-.12f},{-.12f,-.25f},{0,-1},{.12f,-.25f},{.24f,-.12f},{1,0},
  {.24f,.12f},{.12f,.25f},{0,1},{-.12f,.25f},{-.24f,.12f}
}};
constexpr Outline heart = {{
  {-1,-.35f},{-1,-1.06f},{-.31f,-1.15f},{0,-.56f},{.31f,-1.15f},{1,-1.06f},{1,-.35f},
  {1,.16f},{.43f,.67f},{0,1},{-.43f,.67f},{-1,.16f}
}};
constexpr Outline tear = {{
  {-1,.34f},{-1,-.1f},{-.32f,-.7f},{0,-1},{.32f,-.7f},{1,-.1f},{1,.34f},
  {1,.76f},{.55f,1},{0,1},{-.55f,1},{-1,.76f}
}};
inline Point blend(Point a, Point b, float t) { return {mix(a.x,b.x,t),mix(a.y,b.y,t)}; }
struct Pose {
  float wide=0, low=0, shut=0, smile=0, stern=0;
  float dilation=1, roll=0, lift=0, squish=0;
  float gx=0, gy=0, chat=0, speech=0, track=0, steer=0;
  // Fractions of each eye's radii. Positive x points toward the nose.
  float rx=.51f, ry=.48f, ox=.36f, oy=.07f, lean=0, pointer=0;
  void follow(const Pose& b, float dt) {
    const float k=1-expf(-dt/85), quick=1-expf(-dt/41);
    auto step=[&](float& a,float v){ a=mix(a,v,k); };
    step(wide,b.wide); step(low,b.low); step(shut,b.shut); step(smile,b.smile);
    step(stern,b.stern); step(dilation,b.dilation);
    step(roll,b.roll); step(lift,b.lift); step(squish,b.squish);
    step(chat,b.chat); step(speech,b.speech); step(rx,b.rx); step(ry,b.ry);
    step(track,b.track); steer=mix(steer,b.steer,quick);
    step(ox,b.ox); step(oy,b.oy); step(lean,b.lean); step(pointer,b.pointer);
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
  template<bool overlay=false>
  void paint(uint16_t* buf,const Outline& eye,const Outline& pupil,
             Color body,Color dot,float visible,float opacity=1) {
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
        if(!overlay && y>=innerTop && y+16<=innerBottom) {
          if(y>=pHi || y+16<=pLo) { out=ink; continue; }
          if(y>=pTop && y+16<=pBottom && alpha==64) { out=glow; continue; }
        }
        int coverage=0, bright=0;
        for(int j=0;j<N;j++) {
          Span a=c.eye[j],b=c.pupil[j];
          coverage+=overlap(a,y);
          if(overlay) continue;
          if(b.top<a.top) b.top=a.top;
          if(b.bottom>a.bottom) b.bottom=a.bottom;
          bright+=overlap(b,y);
        }
        // Only small accents need source-over compositing on the existing eyes.
        if(overlay) {
          int a=int(coverage*opacity+.5f);
          if(!a) continue;
          uint16_t old=__builtin_bswap16(out);
          int r=old>>11,g=(old>>5)&63,b=old&31;
          out=Color::pack((body.r*a+((r<<3)|(r>>2))*(64-a)+32)>>6,
                          (body.g*a+((g<<2)|(g>>4))*(64-a)+32)>>6,
                          (body.b*a+((b<<3)|(b>>2))*(64-a)+32)>>6);
          continue;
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
  Mood accentMood=Rest;
  uint32_t accentStart=0;
  uint32_t previous=0, age=0, seed=0xa8e571u;
  uint32_t lookAt=1150, blinkAt=5800, blinkStart=0;
  bool started=false, blinking=false, twice=false;
  float glanceX=0, glanceY=0;
  static constexpr uint32_t period=40900;
  struct Geometry {
    float x,y,w,h,tilt,dx,dy,sx,sy,slant;
    void toward(const Geometry &b,float k) {
      x=mix(x,b.x,k); y=mix(y,b.y,k); w=mix(w,b.w,k); h=mix(h,b.h,k);
      tilt=mix(tilt,b.tilt,k); dx=mix(dx,b.dx,k); dy=mix(dy,b.dy,k);
      sx=mix(sx,b.sx,k); sy=mix(sy,b.sy,k); slant=mix(slant,b.slant,k);
    }
  };
  template<int N,int F>
  static float key(const uint8_t (&samples)[N][F],float f,int field) {
    f=clamp(f,0,N-1);
    int n=int(f);
    if(n==N-1) return samples[n][field];
    float a=samples[n?n-1:0][field], b=samples[n][field];
    float c=samples[n+1][field], d=samples[n+2<N?n+2:N-1][field];
    float u=f-n;
    return b+.5f*u*(c-a+u*(2*a-5*b+4*c-d+u*(3*(b-c)+d-a)));
  }
  static Geometry sample(uint32_t ms,int dir) {
    Geometry g{};
    if(ms>=4200) {
      float k[10];
      for(int i=0;i<10;i++)
        k[i]=key(motion,(float(ms)-4800)*.01f,(dir==1?0:10)+i);
      g={dir==1?k[0]:320-k[0],k[1],k[2],k[3],(k[4]-128)*.01f,
         (k[5]-128)*.01f,(k[6]-128)*.01f,k[7]*.01f,k[8]*.01f,(k[9]-128)*.01f};
      if(ms>=4800 && ms<=40300) return g;
    }
    // The first clip measured circles directly in a slightly wider viewport.
    float v[8];
    for(int i=0;i<8;i++) v[i]=key(glance,ms>40300?0:ms*.01f,(dir==1?0:8)+i);
    Geometry a={160+1.26f*(v[0]-160),120+1.26f*(v[1]-120),1.26f*v[2],1.26f*v[3],.12f,
                dir*(v[4]-v[0])/v[2]-.36f,(v[5]-v[1])/v[3]-.07f,
                v[6]/(.51f*v[2]),v[7]/(.48f*v[3]),0};
    if(ms>=4200)
      a.toward(g,ms>40300?1-ease((ms-40300)/600.f):ease((ms-4200)/600.f));
    return a;
  }
  // Tracking moves the entire pair. The far eye narrows and the gap shortens
  // as the head turns. Keep the pupils on the nasal side even at full travel.
  Geometry pointer(int dir) const {
    float x=p.gx,y=p.gy,turn=__builtin_fabsf(x);
    float far=clamp(-dir*x,0,1),near=clamp(dir*x,0,1);
    return {160+50*x-dir*(69-14*turn*turn),123+33*y+dir*10*x*y,
            66-25*far-4*near*near,73+6*near-9*far,
            .10f-dir*.32f*x*y,.045f*far+.035f*dir*x,-.07f*y,
            1+.04f*far,1-.045f*turn,-dir*.27f*x*y};
  }
  static float recordedBlink(uint32_t ms) {
    // Start, complete closure, first opening and return to full height.
    static constexpr uint16_t lids[][4]={
      {3540,3730,3790,4025}, {8740,8920,9070,9400}, {13860,14050,14270,14580},
      {22130,22310,22450,22750}, {26250,26390,26630,26960},
      {30870,31060,31090,31420}, {37180,37370,37540,37850}
    };
    for(const auto &b:lids) {
      if(ms<b[0]) break;
      if(ms<=b[3]) {
        if(ms<b[1]) return ease(float(ms-b[0])/(b[1]-b[0]));
        if(ms<=b[2]) return 1;
        float u=float(ms-b[2])/(b[3]-b[2]);
        return (1-u)*(1-u);
      }
    }
    return 0;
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
      case Cat:   a.rx=.215f; a.ry=.70f; a.ox=.35f; a.oy=.04f; a.lean=-.31f; break;
      case Acorn: a.rx=.49f; a.ry=.92f; a.ox=.19f; a.oy=.22f; a.lean=-.11f; break;
      case Dot:   a.rx=.105f; a.ry=.126f; a.ox=.56f; a.oy=.11f; break;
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
        a.pointer=in.follow;
        if(in.follow) {
          a.gx=clamp(in.x,-1,1); a.gy=clamp(in.y,-1,1);
        }
        break;
    }
    if(in.chat) { a.gx=.95f; a.gy=0; }
    if(in.steer) {
      a.gx=clamp(in.x,-1,1); a.gy=clamp(in.y,-1,1);
      a.roll=.08f*a.gx; a.wide=.4f; a.steer=1;
    }
    return a;
  }
  template<class Paint>
  void eye(Paint& paint,float t,float close,int dir) {
    float s=scale(), size=s*(1-dir*p.squish);
    float cx=mix(160,53,p.chat)-dir*68*s+14*p.gx*p.steer*s;
    float cy=mix(132,111,p.chat)+s*(p.lift+3*sinf(t*3.141593f)-dir*68*p.roll-8*p.wide);
    cy+=p.gy*15*p.steer*s;
    float stretch=1+.024f*sinf(t*3.141593f)+p.speech*.055f*sinf(t*17);
    float weight=p.track*(1-ease(p.chat/.55f));
    Geometry g=sample(age%period,dir);
    if(p.pointer>0) g.toward(pointer(dir),p.pointer);
    // The circular demo has more headroom than a 4:3 panel.
    g.y=clamp(g.y,g.h+3,237-g.h);
    auto project=[&](Point v) -> Point {
      return {cx+dir*v.x*size*(1+dir*.085f*p.gx*p.steer),
              cy+(stretch*v.y+dir*v.x*p.roll)*size};
    };
    Outline body,pupil;
    float closed=mix(p.shut,1,close*(1-p.smile));
    float inward=p.ox*62*(1-.68f*__builtin_fabsf(p.gx));
    float px=inward+dir*p.gx*24;
    float py=70*p.oy+25*p.gy;
    // A shear in y keeps x monotone for the column rasterizer. Compensate
    // for the shear so the measured vertical radius is preserved.
    float slant=clamp(g.slant+p.lean,-.75f,.75f);
    float pupilHeight=__builtin_sqrtf(1-slant*slant);
    float tilt=clamp(g.tilt,-.8f,.8f);
    float height=__builtin_sqrtf(1-tilt*tilt);
    float lidRoll=closed>0 ? clamp((sample(age%period,-dir).y-g.y)/136,-.23f,.23f) : 0;
    float pupilX=g.x+dir*g.w*(p.ox+g.dx);
    float pupilY=g.y+g.h*(p.oy+g.dy);
    for(int i=0;i<12;i++) {
      Point v=blend(open.p[i],wide.p[i],p.wide);
      v=blend(v,low.p[i],p.low);
      v=blend(v,stern.p[i],p.stern);
      v=blend(v,smile.p[i],p.smile);
      v=blend(v,shut.p[i],closed);
      body.p[i]=project(v);
      Point q=roundPupil.p[i];
      pupil.p[i]=project({px+q.x*62*p.rx*p.dilation,
                          py+(q.y+p.lean*q.x)*70*p.ry*p.dilation});
      if(weight>0) {
        Point ellipse={q.x,q.y*height+q.x*tilt};
        // At full closure the filmed eyelid is about 4 pixels thick.
        float lower=i>6 ? 2.35f : 0.f;
        Point line={shut.p[i].x/64,(shut.p[i].y-lower)/52+lidRoll*q.x};
        Point z=blend(ellipse,line,closed);
        Point eyeKey={g.x+dir*z.x*g.w,g.y+z.y*g.h};
        Point dotKey={pupilX+dir*q.x*p.rx*g.w*g.sx,
                      pupilY+(q.y*pupilHeight+q.x*slant)*p.ry*g.h*g.sy};
        body.p[i]=blend(body.p[i],eyeKey,weight);
        pupil.p[i]=blend(pupil.p[i],dotKey,weight);
      }
    }
    paint(body,pupil,(1-ease((closed-.69f)/.16f))*(1-ease(p.smile/.8f)));
  }
public:
  float scale() const { return mix(1,.355f,p.chat); }
  // Pauses and millis() wrap are safe. Keep one instance alive across frames.
  // Emit left then right. Each outline is a closed chain of four cubic Beziers.
  template<class Paint>
  void paths(uint32_t ms,const Input& in,Paint paint) {
    uint32_t dt=started ? ms-previous : 0;
    previous=ms;
    age+=dt;
    const Mood effect=in.effects && !in.chat && !in.steer ? in.mood : Rest;
    if(accentMood!=effect) { accentMood=effect; accentStart=age; }
    float t=(age%200000u)*.001f;
    Pose goal=target(in,t);
    if(!started) { p=goal; started=true; }
    else p.follow(goal,float(dt>500?500:dt));
    float k=mix(blink(),recordedBlink(age%period),p.track);
    if(in.steer) k=0;
    eye(paint,t,k,1);
    eye(paint,t,k,-1);
  }
  // Call immediately after paths(). Emits at most four small, independent
  // outlines. The clock starts on expression entry, including after chat.
  template<class Paint>
  void accents(Paint paint) const {
    if(accentMood==Rest) return;
    const uint32_t elapsed=age-accentStart;
    const float fade=ease((float(elapsed)-85)/230);
    const float phase=(elapsed%3000u)/3000.f;
    const float wave=6.2831853f*phase;
    auto mark=[&](const Outline& shape,float x,float y,float w,float h,
                  uint32_t color,float alpha,float lean=0.f) {
      Outline path;
      for(int i=0;i<12;i++) {
        const Point v=shape.p[i];
        path.p[i]={x+w*v.x,y+h*v.y+w*v.x*lean};
      }
      paint(path,color,fade*alpha);
    };
    switch(accentMood) {
      case Happy:
        for(int i=0;i<3;i++) {
          float pulse=.5f+.5f*sinf(2*wave-2.1f*i);
          float r=(i==2?5.f:9.f)*(.45f+.55f*pulse);
          mark(sparkle,i==0?43:i==1?271:287,(i==0?86:i==1?80:95)-4*pulse,
               r,1.23f*r,0xFFDF86,.3f+.7f*pulse);
        }
        break;
      case Love: {
        float pulse=.5f+.5f*sinf(2*wave);
        for(int i=0;i<2;i++) {
          int side=i?1:-1;
          mark(roundPupil,160+side*103,192+2*pulse,12+pulse,3.6f,0xFF7692,.54f+.14f*pulse);
          float u=((elapsed+(i?0:610))%2400u)/2400.f;
          float a=ease(u/.18f)*(1-ease((u-.63f)/.35f));
          float r=(i?10.f:7.f)*(.6f+.4f*a);
          mark(heart,160+side*(99+5*sinf(u*5)),65-36*u,r,r,
               i?0xFF789B:0xFFB0C1,.95f*a,side*.23f);
        }
        break;
      }
      case Sad: {
        float grow=ease(phase/.27f);
        float fall=clamp((phase-.34f)/.38f,0,1);
        float alpha=grow*(1-ease((phase-.54f)/.18f));
        float x=53-2*fall,y=182+5*grow+26*fall*fall;
        mark(tear,x,y,5.4f*grow,(7+2*fall)*grow,0x76C8FF,.92f*alpha);
        mark(roundPupil,x-1.6f,y+1.4f,1.1f,1.6f,0xD6F5FF,alpha);
        break;
      }
      case Asleep:
        for(int i=0;i<2;i++) {
          float u=((elapsed+i*1500u)%3000u)/3000.f;
          float a=ease(u/.19f)*(1-ease((u-.64f)/.36f));
          float x=252+22*u+4*sinf(6.2831853f*u),y=137-59*u,r=3+5.5f*u;
          mark(roundPupil,x,y,r,r,0xBBC4FF,.88f*a);
          mark(roundPupil,x,y,r-1.8f,r-1.8f,0,1);
        }
        break;
      case Thinking:
        for(int i=0;i<3;i++) {
          float a=ease(.5f+.5f*sinf(2*wave-i*1.3f));
          float r=2.65f+1.15f*a;
          mark(roundPupil,239+i*15,66-5*a,r,r,0xCEC3FF,.4f+.55f*a);
        }
        break;
      default: break;
    }
  }
  void draw(uint16_t* buf,uint32_t ms,const Input& in) {
    for(int i=0;i<320*240;i++) buf[i]=0;
    paths(ms,in,[&](const Outline& body,const Outline& pupil,float visible){
      raster.paint(buf,body,pupil,Color(in.shell),Color(in.light),visible);
    });
    accents([&](const Outline& path,uint32_t rgb,float alpha){
      if(alpha<.005f) return;
      Color c(rgb);
      raster.paint<true>(buf,path,path,c,c,0,alpha);
    });
  }
};
} // namespace candle
