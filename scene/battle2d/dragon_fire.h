#pragma once

#include "impact.h"

// Fire is anchored to the actual painted joints in each 192 px cell. The
// arena owns one emitter only in the final encounter. Its clock is visual,
// independent of the host's RNG, actions and turn order.
namespace duel {
class DragonFire {
  using V = cocos2d::Vec2;
  using C = cocos2d::Color4F;
  using Brush = cocos2d::DrawNode;
  struct Jet {
    V target;
    float age;
  };
  std::vector<Jet> jets_;
  Brush *sky_ = nullptr, *floor_ = nullptr, *fire_ = nullptr, *glow_ = nullptr;
  float time_ = 0, heat_ = 0, broken_ = 5;
  bool loaded_ = false, inhale_ = false, ready_ = false, silenced_ = false;
  static constexpr float pi = 3.14159265f;
  static float Sat(float u) { return std::clamp(u, 0.f, 1.f); }
  static float Loop(float f) { return f - std::floor(f); }
  static V Unit(float a) { return {std::cos(a), std::sin(a)}; }
  static V Snap(V v) { return {std::round(v.x / 2) * 2, std::round(v.y / 2) * 2}; }
  static V Joint(V pivot, const int (&offset)[2], float scale) {
    return pivot + V(offset[0] - 96.f, 160.f - offset[1]) * scale;
  }
  static void Pixel(Brush* pen, V p, float x, float y, C tint) {
    p = Snap(p);
    pen->drawSolidRect(p - V(x,y), p + V(x,y), tint);
  }
  static void Halo(Brush* b, V p, float w, float h, float alpha, float green = .24f) {
    if (alpha < .004f) return;
    for (int i = 1; i <= 10; ++i) {
      const float r = float(i) / 10;
      b->drawSolidCircle(p, r, 0, 28, w, h, C(1.f,green,.045f,alpha * (1 - r) * .225f));
    }
  }

  void Cinders(V foot, float power) {
    // Backlit smoke in the forge and shallow reflected lava at the feet.
    const float pulse = std::sin(4.6f * time_);
    Halo(floor_, foot + V(5,122), 277,225,.77f + .12f * pulse + power * .27f);
    Halo(floor_, foot + V(-17,0), 228,28,.94f + .11f * pulse);
    for (int i = 0; i < 75; ++i) {
      const float t = Loop(i * .619f + time_ * (.20f + (i % 9) * .038f));
      const float x = (Loop(i * .3713f) - .5f) * 450.f;
      const float y = t * (43.f + (i * 31 % 247));
      V p = foot + V(x - t * (25 + i%51) + 11 * std::sin(i + 10*t), y - 4.f);
      const float a = std::sin(pi*t) * (.78f + power * .2f);
      if (i % 5 == 0) Halo(glow_, p, 9, 12, a * .53f);
      Pixel(i%4 ? floor_ : fire_, p, i%3 ? 1.f : 2.f, i%4 ? 2.f : 3.f,
            {1.f,i%3 ? .49f : .83f,.15f,a});
    }
    for (int i = 0; i < 32; ++i) {
      const float u = Loop(i * .631f + time_ * (.87f + .15f * (i % 6)));
      V p = foot + V((Loop(i * .381f) - .5f) * 390.f, -4 + u * (19 + i % 8));
      p.x -= 6 * std::sin(u * 5.f + i);
      Pixel(floor_, p, 4 * (1-u) + 1, 5, {1,.32f,.05f,.9f*(1-u)});
    }
  }

  void Kindle(V mouth, V chest, V eye, float power) {
    const float pulse = .5f + .5f * std::sin(5.24f * time_);
    Halo(glow_, chest, 53+15*power, 50+15*power, .15f+.13f*pulse+.34f*power);
    Halo(glow_, eye, 14, 9, .47f+.25f*pulse+.34f*power,.47f);
    if (power > .16f) {
      Halo(glow_, eye, 67*power, 3, .86f*power,.47f);
      Pixel(glow_,eye,7,1,{1,.82f,.39f,power});
    }
    if (silenced_) return;
    const float h = Sat(power);
    Halo(glow_, mouth, 27+58*h, 21+59*h, .34f+.15f*pulse+h*.64f);
    for (int i = 0; i < 13; ++i) {
      const float t = Loop(time_ * (1.31f + .13f * (i%4)) + .523f*i);
      auto p = mouth + V(-t*(23+2*(i%9)), t*t*(22+i%17)+3*std::sin(i+t*9));
      Pixel(fire_,p,1.5f,1.5f,{1,.57f,.12f,.84f*(1-t)});
    }
    if (h < .02f) return;
    // Whirl inwards during the counter window. No projectile is shown
    // until a real three-hit fire attack has been committed.
    const int n = 24;
    for (int i = 0; i < n; ++i) {
      const float t = Loop(i*.638f + time_*(.86f + i%6*.086f));
      const float a = i*2.41f + t*1.2f;
      V p = mouth + Unit(a)*((1-t)*(60 + i%5*13)+6);
      V q = mouth + Unit(a-.102f)*((1-t)*(60+i%5*13)+16);
      const float alpha = h*std::sin(pi*t);
      glow_->drawSegment(Snap(p),Snap(q),1.f,{1,.39f,.06f,alpha*.84f});
      Pixel(fire_,p,2,2,{1,.83f,.33f,alpha});
    }
    for(int i=0; i<14; ++i) {
      V d = Unit(pi*2.f*i/14.f + time_*3.5f);
      V p = mouth+d*((9+4*std::sin(i*5+13*time_))*h);
      Pixel(fire_,p,5*h,5*h,{1,.32f,.035f,.8f*h});
    }
    Pixel(fire_,mouth,10*h,7*h,{1,.78f,.1f,h});
    Pixel(fire_,mouth,7*h,10*h,{1,.89f,.33f,h});
    Halo(glow_,mouth,20*h,20*h,1,.65f);
  }

  void Breath(V start, const Jet& jet) {
    const float t = jet.age;
    if (t < .025f || t > .43f) return;
    const V stop = jet.target;
    const float front = Sat((t-.032f)/.119f), rear = Sat((t-.206f)/.15f);
    const float life = Sat((t-.024f)*22.f)*Sat((.389f-t)*9.f);
    Halo(glow_,start,76,60,life);
    // Three nested tongues. Quantize to the same grid as the sprite.
    for (int layer=0; layer<3; ++layer) {
      for(int i=0; i<=75; ++i) {
        const float u = float(i)/75.f;
        if(u>front || u<rear) continue;
        const float phase = u*23.f - t*65.f;
        const float beat = std::sin(phase)+.61f*std::sin(2.42f*phase+.72f);
        float radius=(12+29*u)*(1-layer*.344f)*(1+.21f*beat);
        radius *= .47f+.53f*Sat((front-u)*8)*Sat((u-rear)*7);
        V p = start+(stop-start)*u;
        p.y += 5.f*std::sin(phase*.62f)*u+9*std::sin(u*pi);
        if(layer==0 && i%5==0) Halo(glow_,p,58,radius*2.8f,.29f*life);
        C pigment = layer==0 ? C(.91f,.09f,.015f,.88f*life)
                     : layer==1 ? C(1,.48f,.015f,life) : C(1,.96f,.55f,life);
        Pixel(fire_,p,4.f,std::max(2.f,2.f*std::round(radius*.5f)),pigment);
        if (layer==2) {
          Pixel(glow_,p,4.f,2.f+radius*.48f,{1,.86f,.54f,life*.83f});
          if(i%4==0) {
            const V ash = p+V(3.f*beat,(i%8 ? 1.f : -1.f)*(31+32*u+11*beat));
            Pixel(fire_,ash,4.f,2.f,{1,.71f,.19f,life});
            Pixel(glow_,ash,6.f,3.f,{1,.33f,.08f,life*.36f});
          }
        }
        if (i%3==0) {
          V tip = p + V(9+6*beat, radius*(1.4f+.6f*std::cos(phase*2)));
          fire_->drawTriangle(Snap(p-V(12,0)),Snap(p+V(6,0)),Snap(tip),pigment);
        }
      }
    }
    if(t>=kContact) {
      const float f=(t-kContact)/.279f;
      Halo(glow_,stop,106,96,.91f*(1-f));
      for(int j=0;j<28;++j) {
        V p = stop+Unit(j*2.39f)*((13+f*85)*(j%2?.69f:1.f));
        p.y+=f*(21-15*f);
        Pixel(fire_,p,3.f-2*f,4.f-2*f,{1,.32f+.52f*Loop(float(j)*.42f),.02f,1-f});
      }
    }
  }

 public:
  void Load(cocos2d::Node* parent) {
    using namespace cocos2d;
    *this = DragonFire{};
    const auto layer = [parent](int z, bool add) {
      auto* pen = Brush::create();
      if (add) pen->setBlendFunc(BlendFunc::ADDITIVE);
      parent->addChild(pen,z);
      return pen;
    };
    sky_ = layer(-2,false);
    floor_ = layer(-2,true);
    fire_ = layer(457,false);
    glow_ = layer(459,true);
  }
  bool Breathing() const { return ready_; }
  void Emit(V target, float delay) { jets_.push_back({target,-delay}); }

  void Step(float dt, const act::Enemy& enemy, int frame, cocos2d::Sprite* body,
            V foot, Effects& fx) {
    static constexpr int mouth[][2] = {
      {24,88},{24,87},{25,86},{26,87},{27,89},{26,89},{25,91},{23,89},
      {29,81},{37,72},{45,74},{37,102},{33,106},{31,107},{26,98},{25,91},
      {32,78},{41,71},{40,80},{38,95},{33,102},{28,102},{25,95},{23,90}};
    static constexpr int chest[][2] = {
      {75,108},{76,107},{77,106},{76,106},{75,107},{74,108},{74,109},{74,109},
      {77,106},{80,102},{79,103},{68,112},{69,113},{71,112},{74,110},{75,109},
      {79,108},{85,109},{84,112},{81,114},{78,112},{76,110},{75,109},{74,108}};
    static constexpr int eye[][2] = {
      {41,68},{41,67},{42,66},{43,66},{43,68},{42,69},{41,71},{40,69},
      {46,61},{57,53},{63,52},{46,72},{41,76},{40,79},{40,74},{41,70},
      {52,60},{63,54},{60,61},{54,73},{46,79},{42,79},{41,74},{40,70}};
    sky_->clear(); floor_->clear(); fire_->clear(); glow_->clear();
    if(frame<0 || frame>=24 || !body->isVisible() || !enemy.Alive()) {
      jets_.clear();
      return;
    }
    time_ = std::fmod(time_+dt,600.f);
    broken_ += dt;
    const auto& intent = act::NextMove(enemy).id;
    if(!loaded_) {
      fx.BossCue(Sound::DragonRoar,foot.x,.86f);
      loaded_=true;
    }
    if(!inhale_ && intent=="DRAGON_INHALE") fx.BossCue(Sound::Inhale,foot.x,.78f);
    if(ready_ && intent=="DRAGON_CHOKE") {
      broken_=0;
      heat_=0;
      fx.BossCue(Sound::Break,foot.x,.67f);
    }
    inhale_=intent=="DRAGON_INHALE";
    ready_=intent=="DRAGON_BREATH";
    silenced_=intent=="DRAGON_CHOKE";
    const float target=ready_ ? 1.f : inhale_ ? .48f : 0;
    heat_ += (target-heat_)*Sat(dt*7);
    const float scale=body->getScale();
    const V pivot=body->getPosition();
    const V jaw=Joint(pivot,mouth[frame],scale);
    const V core=Joint(pivot,chest[frame],scale);
    const V iris=Joint(pivot,eye[frame],scale);
    sky_->drawSolidRect({-18,-18},{978,558},{.035f,.012f,.057f,.18f+.22f*heat_});
    Cinders(foot,heat_);
    Kindle(jaw,core,iris,heat_);
    if(broken_<.49f) {
      const float t=std::sqrt(broken_/.49f);
      for(int i=0;i<34;++i) {
        const V direction=Unit(2.4f*i);
        V p=jaw+direction*((52+i%17*3)*t)-V(0,36*t*t*t);
        glow_->drawSegment(Snap(p),Snap(p+direction*(13*(1-t))),1.7f,
                           {1,.75f,.35f,1-t*t});
        Pixel(fire_,p,3,2,{.84f,.25f,.04f,1-t*t});
      }
    }
    for(auto& jet:jets_) {
      jet.age += dt;
      Breath(jaw,jet);
    }
    jets_.erase(std::remove_if(jets_.begin(),jets_.end(),[](const Jet& jet){
      return jet.age>.43f;
    }),jets_.end());
  }
};
}  // namespace duel
