#pragma once

#include <algorithm>
#include <cmath>

#include "core/exploration/exploration.h"

namespace exploration::presentation {
inline constexpr float kZiplineSeconds = 2.65f;
inline constexpr float kHookEnd = .13f, kBrakeEnd = .86f;
inline constexpr float kReleaseStart = .77f, kGripDrop = .24f, kHandHeight = .90f*1.90f-.076f;
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr char kZiplineLabel[] = "[单向滑索 ↓]";

inline bool IsOneWayZipline(const ChapterMapConfig& map, NodeId from, NodeId to) {
  const int i = map.FindEdge(from, to);
  return i >= 0 && map.edges[i].directed && map.edges[i].traversal == EdgeTraversal::kZipline;
}

struct ZipCable {
  Vec3 launch, arrival;
  float sag;
  bool surveyed = false;
};
inline Vec3 Mix(Vec3 a, Vec3 b, float u) {
  if (u<=0) return a;
  if (u>=1) return b;
  return {a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u};
}
inline ZipCable SyntheticCable(Vec3 from,Vec3 to) {
  from.y+=2.15f;
  to.y+=2.15f;
  return {from,to,std::clamp(.045f*(from.y-to.y),.12f,.65f)};
}
inline ZipCable CableFor(const ChapterMapConfig& map, NodeId from, NodeId to) {
  if (map.id=="glacier_canyon_citadel") {
    const auto& a=map.nodes.at(from).key;
    const auto& b=map.nodes.at(to).key;
    if (a=="rock_gallery" && b=="chain_gate")
      return {{29.25f,22.82f,4.85f},{-26.75f,5.16f,21.15f},.43f,true};
    if (a=="upper_trestle" && b=="ice_dam")
      return {{23.90f,28.32f,-19.35f},{-23.45f,13.66f,-18.65f},.36f,true};
  }
  return SyntheticCable(map.nodes.at(from).Anchor(),map.nodes.at(to).Anchor());
}
inline bool InLaunchArea(Vec3 player, Vec3 anchor, const ZipCable& cable) {
  const auto tip=cable.launch;
  const auto distance2=[&](Vec3 p) {
    const float dx=player.x-p.x,dz=player.z-p.z;
    return dx*dx+dz*dz;
  };
  if (distance2(tip)<=5.2f*5.2f || distance2(anchor)<=36.f) return true;
  const float dx=tip.x-anchor.x,dz=tip.z-anchor.z, d2=dx*dx+dz*dz;
  if (d2<=.00001f) return false;
  const float t=std::clamp(((player.x-anchor.x)*dx+(player.z-anchor.z)*dz)/d2,0.f,1.f);
  return distance2(Mix(anchor,tip,t))<=4.2f*4.2f;
}
inline Vec3 CablePoint(const ZipCable& cable,float u) {
  auto p=Mix(cable.launch,cable.arrival,u);
  p.y-=4.f*cable.sag*u*(1-u);
  return p;
}
inline Vec3 CableTangent(const ZipCable& cable,float u) {
  return {cable.arrival.x-cable.launch.x,
          cable.arrival.y-cable.launch.y-4.f*cable.sag*(1-2*u),
          cable.arrival.z-cable.launch.z};
}
enum class SlidePhase { Hook, Ride, Land };
struct SlideFrame {
  Vec3 foot, pulley, tangent;
  float lean, speed_norm, landing, progress;
  SlidePhase phase;
  bool gripping;
  float time_fraction;
};

struct ZipAtlasFrame { int row, column; bool mirror; };
inline ZipAtlasFrame ZiplineAtlas(const SlideFrame& slide, bool right) {
  const float t = slide.time_fraction;
  const auto four = [](float u) { return std::clamp(int(4.f*u),0,3); };
  if (slide.phase==SlidePhase::Hook) return {0,four(t/kHookEnd),right};
  if (slide.phase==SlidePhase::Land) return {3,four((t-kBrakeEnd)/(1-kBrakeEnd)),right};
  const float s = std::clamp((t-kHookEnd)/(kBrakeEnd-kHookEnd),0.f,1.f);
  // Integrate 10 + 2*speed_norm FPS. Matching the speed curve's integral
  // keeps the strip moving forward during braking and independent of report rate.
  const float ticks = kZiplineSeconds*(kBrakeEnd-kHookEnd)*(10.f*s+(16.f/15.f)*slide.progress);
  return {right ? 2 : 1,int(ticks)%4,false};
}
inline float SlideProgress(float t) {
  const float s=std::clamp((t-kHookEnd)/(kBrakeEnd-kHookEnd),0.f,1.f);
  return s*s*s*(10.f+s*(-15.f+6.f*s));
}
inline float ZipEase(float t) { return t*t*(3-2*t); }
inline SlideFrame SampleZipline(const ZipCable& cable,Vec3 from,Vec3 to,float fraction) {
  const float t = std::clamp(fraction, 0.f, 1.f);
  const float s=std::clamp((t-kHookEnd)/(kBrakeEnd-kHookEnd),0.f,1.f);
  const float u=SlideProgress(t);
  const float speed=16.f*s*s*(1-s)*(1-s);
  const auto hanger=[&](float p,float roll) {
    const auto contact=CablePoint(cable,p);
    const auto axis=CableTangent(cable,p);
    const float angle=roll*kPi/180, len=std::max(.001f,std::hypot(axis.x,axis.z));
    const float swing=(kHandHeight+kGripDrop)*std::sin(angle)/len;
    return Vec3{contact.x+axis.x*swing,contact.y-(kHandHeight+kGripDrop)*std::cos(angle),
                contact.z+axis.z*swing};
  };
  const auto swing=[](float v) {
    return 11.5f*std::sin(kPi*v)-11.f*std::sin(4.4f*kPi*v)*std::exp(-5.3f*v);
  };
  SlideFrame f{{},CablePoint(cable,u),CableTangent(cable,u),0,speed,0,u,SlidePhase::Ride,true,t};
  if (t<kHookEnd) {
    const float h=t/kHookEnd;
    f.phase=SlidePhase::Hook;
    f.foot=Mix(from,hanger(0,0),ZipEase(h));
    f.foot.y+=.15f*std::sin(kPi*h);
    f.lean=-7.f*std::sin(kPi*h);
    f.gripping=false;
    return f;
  }
  f.lean=swing(s);
  f.foot=hanger(u,f.lean);
  // The low return sheave is only .66 m above the dock. Release during
  // terminal braking so a full-height hanging sprite cannot enter the deck.
  if (t>=kReleaseStart) {
    const float r=(t-kReleaseStart)/(1-kReleaseStart);
    const float release_s=(kReleaseStart-kHookEnd)/(kBrakeEnd-kHookEnd);
    const auto takeoff=hanger(SlideProgress(kReleaseStart),swing(release_s));
    f.gripping=false;
    f.foot=Mix(takeoff,to,ZipEase(r));
    if (t<1.f) f.foot.y+=4.f*r*(1-r)*std::max(.28f,.93f*(to.y-takeoff.y)+.20f);
    f.lean=swing(release_s)*(1-ZipEase(r))+7.f*std::sin(2*kPi*r)*(1-r);
  }
  if (t>=kBrakeEnd) {
    f.phase=SlidePhase::Land;
    const float land=(t-kBrakeEnd)/(1-kBrakeEnd);
    f.landing=.90f*std::pow(std::sin(kPi*land),2.f)*land;
  }
  if (t==1) { f.foot=to; f.lean=0; f.landing=0; }
  return f;
}
inline SlideFrame SampleZipline(Vec3 from,Vec3 to,float fraction) {
  return SampleZipline(SyntheticCable(from,to),from,to,fraction);
}
}  // namespace exploration::presentation
