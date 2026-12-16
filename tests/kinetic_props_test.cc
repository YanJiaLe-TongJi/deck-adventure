#include "scene/chapter1/Source/runtime/kinetic_props.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

#include "scene/chapter1/Source/runtime/canyon_obj.h"
#include "scene/chapter1/Source/runtime/canyon_walk_surface.h"

namespace {
using namespace market::kinetic;
void Check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}
bool Near(double x, double y) { return std::abs(x - y) < 1e-5; }

void CheckManifest() {
  Check(Load("nonexistent-kinetic-fixture").empty(), "legacy package");
  auto props = Parse(R"({"props":[
    {"id":"cog","mesh":"anim/cog.obj","chunk":2,"motion":"rotate",
     "pivot":[4,2,1],"axis":[0,0,2],"speed_deg_per_sec":-90,"phase_deg":15},
    {"id":"hammer","mesh":"anim/hammer.obj","chunk":1,"motion":"hammer_strike",
     "pivot":[0,1,0],"period_sec":2,"phase":0.2,"amplitude_m":1.25,
     "strike_spark_cocos":[4,3,2]},
    {"id":"rod","mesh":"anim/rod.obj","chunk":2,"motion":"crank_translate",
     "pivot":[4,2,1],"axis":[1,0,0],"axis2":[0,1,0],"radius_m":0.4,
     "speed_deg_per_sec":-90,"phase_deg":15},
    {"id":"chain","mesh":"anim/chain.obj","chunk":3,"motion":"pendulum",
     "pivot":[0,2,0],"axis":[1,0,0],"period_sec":4,"amplitude_deg":5},
    {"id":"crystal","mesh":"anim/crystal.obj","chunk":4,"motion":"bob_rotate",
     "pivot":[1,2,0],"period_sec":2,"amplitude_m":0.25,"speed_deg_per_sec":20}
  ]})");
  Check(props.size() == 5 && props[0].chunk == "2" && props[0].pivot.x == 4, "props");
  const auto gear = Sample(props[0], .8);
  Check(Near(gear.degrees, -57) && gear.axis.z == 1, "reverse rotation");
  for (int j = 0; j < 400; ++j) {
    const double t = j * .04;
    const auto rod = Sample(props[2], t);
    const double a = Sample(props[0], t).degrees * kTau / 360;
    Check(Near(std::hypot(rod.offset.x, rod.offset.y), .4) &&
              Near(rod.offset.x, .4 * std::cos(a)) && Near(rod.offset.y, .4 * std::sin(a)) &&
              rod.degrees == 0,
          "crank pin detached");
  }
  Check(Near(Sample(props[3], 1).degrees, 5) && Near(Sample(props[3], 3).degrees, -5), "pendulum");
  Check(!props[3].bridge_span && Sample(props[3], 1, {1, 6, .5f}).offset.y == 0 &&
            Near(Sample(props[3], 1, {1, 6, .5f}).degrees, 5),
        "legacy pendulum acquired a bridge response");
  const auto crystal = Sample(props[4], .5);
  Check(Near(crystal.offset.y, .25) && Near(crystal.degrees, 10) && crystal.axis.y == 1,
        "bob and spin");
  Check(Near(HammerHeight(0), 0) && Near(HammerHeight(.28), .5) && Near(HammerHeight(.56), 1) &&
            Near(HammerHeight(.64), 1) && Near(HammerHeight(.68), 1) &&
            Near(HammerHeight(.73), .875) && Near(HammerHeight(.78), 0) &&
            Near(HammerHeight(.815), .06) && Near(HammerHeight(.85), 0) &&
            Near(HammerHeight(.99), 0),
        "hammer envelope");
  const auto& hammer = props[1];
  Check(Near(Sample(hammer, .8).offset.y, 1.25) && Near(Sample(hammer, 1.16).offset.y, 0),
        "phase and amplitude");
  std::vector<double> times;
  const auto hit = [&](Vec3 point, double t) {
    Check(point.x == 4 && point.y == 3 && point.z == 2, "spark origin");
    times.push_back(t);
  };
  Impacts(hammer, 0, 1.15, hit);
  Check(times.empty(), "early impact");
  Impacts(hammer, 1.15, 1.16, hit);
  Impacts(hammer, 1.16, 1.16, hit);
  Impacts(hammer, 1.16, 1.8, hit);
  Check(times.size() == 1 && Near(times[0], 1.16), "missed or repeated impact");
  Impacts(hammer, 1.8, 5.17, hit);
  Impacts(hammer, 5.17, 0, hit);
  Check(times.size() == 3 && Near(times[1], 3.16) && Near(times[2], 5.16), "cycle wrap");
  Check(kSparks >= 24 && kSparks <= 36 && Flash(0) == 1 && Flash(.17f) > 0 && Flash(.18f) == 0 &&
            Flash(-.01f) == 0,
        "strike pulse");
  for (
      const auto* bad :
      {R"({"props":[{"id":"a","chunk":1,"mesh":"../a.obj","motion":"rotate","pivot":[0,0,0],"speed_deg_per_sec":1}]})",
       R"({"props":[{"id":"a","chunk":1,"mesh":"a.obj","motion":"hammer_strike","pivot":[0,0,0],"period_sec":0,"amplitude_m":1}]})"}) {
    bool rejected = false;
    try {
      Parse(bad);
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    Check(rejected, "invalid manifest accepted");
  }
}

void CheckBridges() {
  const std::string json = R"({"props":[
    {"id":"rope","chunk":2,"mesh":"anim/span.obj","motion":"pendulum",
     "pivot_cocos":[5,8,3],"axis_cocos":[2,0,0],"period_seconds":4,"phase":0.31,
     "amplitude_deg":4,"amplitude_m":0.1,"bridge_span":{
      "start_cocos":[0,8,3],"end_cocos":[10,8,3],"half_width_m":1.5,"edge_id":"a_b"}},
    {"id":"chain","chunk":2,"mesh":"anim/chain.obj","motion":"pendulum",
     "pivot":[20,4,0],"period_sec":2,"amplitude_deg":2,"bridge_span":{
      "start_cocos":[20,4,-4],"end_cocos":[20,4,4],"half_width_m":1,"edge_id":"b_c"}}
  ]})";
  const auto props = Parse(json);
  const auto& p = props.front();
  const auto& span = p.bridge_span.value();
  Check(p.axis.x == 1 && span.edge_id == "a_b" && props[1].axis.z == 1 &&
            Sample(props[1], .3).offset.y == 0,
        "optional bridge fields");
  Check(span.Contains({0, -2, 1}) && span.Contains({10, 30, 5}) &&
            !span.Contains({10.001f, 8, 3}) && !span.Contains({-.001f, 8, 3}) &&
            !span.Contains({5, 8, 5.001f}),
        "XZ bridge occupancy or margin");

  const Vec3 centre{5, 8, 3};
  const double time = 1 - .31 * 4 / kTau;
  const double heave = .055 * std::sin(kTau * time / 2.88 + .31 * 1.7);
  const auto wind = Sample(p, time);
  Check(Near(wind.degrees, 4) && Near(Sample(p, time + 2).degrees, -4) &&
            Near(wind.offset.y, heave) && wind.sag == 0,
        "wind phase and heave");
  BridgeLoadState state;
  Check(Near(BridgeVerticalOffset(props, time, centre, state), heave), "unloaded heave");
  AdvanceBridges(props, state, centre, .175f, 0, 0);
  Check(Near(state[0].Load(), .5) && state[1].Load() == 0, "independent load ramp");
  AdvanceBridges(props, state, centre, .175f, 0, 0);
  const auto loaded = Sample(p, time, state[0]);
  Check(Near(state[0].Load(), 1) && Near(loaded.degrees, 5.8) && Near(loaded.sag, -.085),
        "loaded swing and sag");
  const auto offset = [&](Vec3 foot) { return BridgeVerticalOffset(props, time, foot, state); };
  Check(Near(offset(centre), heave - .085) &&
            Near(offset({2.5f, 8, 3}), heave - .085 * std::sin(kTau / 8)),
        "span sag profile");
  const double angle = 5.8 * kTau / 360.;
  Check(Near(offset({5, 8, 4}), heave - .085 - std::sin(angle)) &&
            Near(offset({5, 7.5f, 2}), heave - .085 + std::sin(angle) + .5 * (1 - std::cos(angle))),
        "roll lever arm and static deck bow");
  for (float x : {0.f, .00001f, 9.99999f, 10.f})
    Check(Near(offset({x, 8, 4}), 0), "detached bridgehead");
  Check(offset({5, 8, 5.1f}) == 0 && offset({-1, 8, 3}) == 0, "off-span visual displacement");
  AdvanceBridges(props, state, centre, 1, 6, .5f);
  const auto ripple = Sample(p, time, state[0]);
  Check(Near(ripple.degrees, 5.8 + .035 * 6) &&
            Near(ripple.degrees, Sample(p, time, state[0]).degrees),
        "step ripple or render drift");
  AdvanceBridges(props, state, Vec3{20, 4, 0}, .175f, 0, 0);
  Check(Near(state[0].Load(), .5) && Near(state[1].Load(), .5), "leaving and entering spans");
  AdvanceBridges(props, state, std::nullopt, .4f, 0, 0);
  Check(state[0].Load() == 0 && state[1].Load() == 0, "airborne load release");

  const auto invalid = [&](std::string field, std::string replacement) {
    std::string bad = json;
    bad.replace(bad.find(field), field.size(), replacement);
    try {
      Parse(bad);
    } catch (const std::invalid_argument&) {
      return;
    }
    throw std::runtime_error("Accepted invalid bridge " + field);
  };
  invalid("[10,8,3]", "[0,9,3]");
  invalid("1.5", "-1");
  invalid("a_b", "");
  invalid("0.1,", "-0.1,");
}

void CheckCanyon(const fs::path& assets) {
  auto props = Load(assets);
  Check(props.size() == 20, "V5 kinetic prop count");
  market::canyon_mesh::WalkBake nav;
  Check(nav.Load(assets / "nav", 25), "missing V5 walking surface");
  std::unordered_set<std::string> edges{"06_12", "12_07", "14_15", "15_11"};
  for (auto& prop : props) {
    Check(fs::is_regular_file(assets / fs::u8path(prop.mesh)), "missing kinetic mesh");
    if (!prop.bridge_span) continue;
    auto& span = *prop.bridge_span;
    Check(edges.erase(span.edge_id) && prop.id == "bridge_sway_" + span.edge_id &&
              prop.motion == Motion::Pendulum && prop.amplitude_m > 0 && prop.amplitude_deg > 0 &&
              Near(span.U(prop.pivot), .5) && span.Contains(prop.pivot),
          "V5 bridge contract");
    BridgeLoadState state;
    AdvanceBridges(props, state, prop.pivot, .35f, 0, 0);
    const auto pose = Sample(prop, 1.23);
    Check(Near(BridgeVerticalOffset(props, 1.23, prop.pivot, state), pose.offset.y - .085) &&
              Near(BridgeVerticalOffset(props, 1.23, span.start, state), 0) &&
              Near(BridgeVerticalOffset(props, 1.23, span.end, state), 0),
          "V5 deck contact");
    for (const auto& batch : market::canyon_mesh::Read(assets / fs::u8path(prop.mesh)))
      for (const auto& tri : batch.tris) span.AddBoard(tri, prop.pivot);
    Check(span.hinge > 0 && span.hinge < .12f, "V5 oblique hinge not found");
    // Project a point inside each moving board, then independently recover
    // its Y from XZ and a rest height. Check both signs of roll.
    for (double phase : {.25, .75}) {
      const double time = prop.period * (phase - prop.phase / kTau);
      const BridgeMotion motion(Sample(prop, time, {1, 0, 0}));
      size_t contacts = 0;
      for (const auto& face : span.boards) {
        Vec3 rest{}, moving{};
        for (const auto& v : face) {
          const auto m = motion.Transform(prop, v);
          rest.x += v.x / 3;
          rest.y += v.y / 3;
          rest.z += v.z / 3;
          moving.x += m.x / 3;
          moving.y += m.y / 3;
          moving.z += m.z / 3;
          if (span.U(v) <= span.hinge || span.U(v) >= 1 - span.hinge)
            Check(m.x == v.x && m.y == v.y && m.z == v.z, "hinge vertex detached");
        }
        if (span.U(moving) <= span.hinge || span.U(moving) >= 1 - span.hinge ||
            !span.Contains(moving))
          continue;
        // The OBJ also includes the planks' undersides and crossbeams.
        // Only the baked walkable layer can receive the character.
        const auto support = nav.At(rest), step = nav.At(moving);
        if (!support || !step || std::abs(support->height - rest.y) > .025f) continue;
        rest.y = step->height;
        rest.x = moving.x;
        rest.z = moving.z;
        const float y = rest.y + BridgeVerticalOffset(props, time, rest, state);
        if (std::abs(y - moving.y) >= .0001f) {
          std::cerr << prop.id << " u=" << span.U(moving) << " y=" << y << " expected=" << moving.y
                    << " rest=" << rest.y << " at";
          for (const auto& v : face) std::cerr << " (" << v.x << "," << v.y << "," << v.z << ")";
          throw std::runtime_error("V5 deformed deck height mismatch");
        }
        ++contacts;
      }
      Check(contacts > 20, "insufficient V5 board contact samples");
      std::cout << prop.id << " phase=" << phase << " hinge=" << span.hinge
                << " contacts=" << contacts << '\n';
    }
  }
  Check(edges.empty(), "missing V5 bridge");
  std::cout << "PASS V5: 20 props, four anchored suspension bridges\n";
}
}  // namespace

int main(int argc, char** argv) try {
  CheckManifest();
  CheckBridges();
  if (argc == 2) CheckCanyon(argv[1]);
  std::cout << "PASS five motions, phase lock, impact boundaries, legacy and malformed data\n";
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
