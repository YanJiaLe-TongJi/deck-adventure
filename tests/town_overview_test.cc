#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>

#include "chapter/valley.h"
#include "scene/chapter1/Source/runtime/map_transition.h"
#include "scene/chapter1/Source/runtime/wartable_manifest.h"
#include "scene/chapter1/Source/runtime/wartable_obj.h"
#include "scene/chapter1/Source/runtime/wartable_routes.h"
#include "third_party/rapidjson/document.h"
#include "view/zipline_presentation.h"

namespace {
using namespace market::wartable;
void Need(bool value, const char* message) {
  if (!value) {
    std::fprintf(stderr, "%s\n", message);
    std::exit(1);
  }
}
Bounds Box(Position p, float r = .05f) {
  return {{p.x - r, p.y, p.z - r}, {p.x + r, p.y + .18f, p.z + r}};
}
void Picking() {
  const auto top_left = World({0, 0}), bottom_right = World({1536, 1024});
  Need(top_left.x == -1.95f && bottom_right.x == 1.95f && top_left.z == -1.30f &&
           bottom_right.z == 1.30f && top_left.y == .014f,
       "Asset coordinate contract");
  const Position a{-.17f, kGround, 0}, b{.17f, kGround, 0}, c{1.1f, kGround, .7f};
  const std::vector<NodePick> nodes{{a, Box(a)}, {b, Box(b)}, {c, Box(c), true}};
  const std::vector<ZonePick> zones{{7, c, .29f, .24f, Box(c, .15f)}};
  const auto at = [](float x, float z) { return Ray{{x, 3, z}, {x, -3, z}}; };
  Need(Pick(nodes, zones, at(.045f, 0)).node == 1, "Nearest pin within tolerance");
  Need(Pick(nodes, zones, at(0, 0)).node == 0, "Stable equal-distance order");
  Need(Pick(nodes, zones, at(c.x, c.z)).zone == 7 && Pick(nodes, zones, at(c.x, c.z)).node == -1,
       "Closed node yields only the 3D disaster");
  Need(Pick(nodes, zones, at(1.52f, .73f)).zone < 0, "No former polygon hover fallback");
  Need(Pick(nodes, zones, at(a.x, -.24f)).node == 0 && Pick(nodes, zones, at(a.x, -.241f)).node < 0,
       "0.24m ground tolerance");
  Need(Pick(nodes, {}, {{.17f, 2, 3.f}, {.17f, -.01f, -.30f}}).node == 1,
       "Model body beats a ray whose ground intersection misses the radius");
  Need(Pick(nodes, zones, at(2.1f, 0)).node < 0 &&
           Pick(nodes, zones, {{0, 1, 0}, {1, 1, 0}}).node < 0,
       "Outside or parallel ray can't pick paper");
}
void Film() {
  CameraSequence shots;
  shots.Open("river-town");
  auto previous = shots.Current();
  Need(shots.Intro() && previous.angle == 45 && previous.LeftX() == -2.02f &&
           previous.RightX() == -1.78f && previous.UnrollX() == previous.RightX(),
       "Intro starts next to a stationary left axle");
  constexpr float radius = .094f;
  for (int frame = 1; frame <= 95; ++frame) {
    shots.Advance(.01f);
    const auto now = shots.Current();
    Need(now.LeftX() == previous.LeftX() && now.RightX() > previous.RightX() &&
             now.UnrollX() == now.RightX() && now.angle < 45.001f,
         "Paper contact follows the monotonically advancing right roller before the camera tilt");
    const float distance = now.RightX() - previous.RightX();
    const float arc = (previous.RollDegrees(radius) - now.RollDegrees(radius)) * kPi / 180 * radius;
    Need(std::abs(distance - arc) < .000002f, "Clockwise rotation follows travel without slipping");
    Need(now.Reveal(-.65f) >= previous.Reveal(-.65f) && now.Reveal(-.65f) >= now.Reveal(.65f),
         "Fixed landmarks are revealed from left to right");
    if (frame == 44)
      Need(std::abs(now.unfold - .45f) < .015f && now.Reveal(-1.24f) == 1 && now.Reveal(.4f) == 0,
           "Mid-frame leaves right-hand models below the paper");
    previous = now;
  }
  shots.Advance(.001f);
  Need(shots.Current().unfold == 1 && shots.Current().RightX() == 2.02f &&
           shots.Current().Reveal(1.95f) > .9999f && shots.Current().angle < 45.001f,
       "Full sheet before the tilt");
  shots.Advance(.499f);
  Need(shots.Intro() && shots.Current().angle > 56 && shots.Current().angle < 59, "Arc midpoint");
  shots.Advance(.51f);
  Need(!shots.Intro() && shots.Current().angle == 70, "Final operation position");
  shots.Toggle();
  shots.Advance(.32f);
  const float midpoint = shots.Current().angle;
  shots.Toggle();
  Need(shots.Current().angle == midpoint, "Interrupting R is continuous");
  shots.Advance(.66f);
  Need(shots.Current().angle == 70, "R smoothly reverses");
  shots.Open("river-town");
  Need(!shots.Intro() && shots.Current().angle == 70, "No replay on second opening");
  shots.Open("next-chapter");
  Need(shots.Intro(), "A new chapter has its own opening");
  shots.Skip();
  Need(!shots.Intro() && shots.Current().angle == 70 && shots.Current().unfold == 1,
       "Immediate skip");
  shots.Open("river-town");
  Need(!shots.Intro(), "Returning to a previously opened chapter does not replay");
}
void MapHandoff() {
  using market::MapTransition;
  using Phase = MapTransition::Phase;
  using Cut = MapTransition::Cut;
  MapTransition map;
  CameraSequence film;
  const auto near = [](float a, float b) { return std::abs(a - b) < .00001f; };
  Need(map.Open() && !map.Open() && !map.Close() && !map.Desk() && map.Active(),
       "Opening is atomic and starts on the town side");
  map.Advance(.05f);
  Need(near(map.Curtain(), .0625f) && near(map.TownLift(), .0625f) && near(map.Hud(), .9375f),
       "Open cover uses cubic ease-in-out for curtain, town lift and HUD");
  const auto cut = map.Advance(.18f);
  Need(cut.cut == Cut::kToDesk && near(cut.seconds, .15f) && map.Desk() && map.Curtain() == 1 &&
           map.Hud() == 0 && map.TownLift() == 0 && !map.Close("barn"),
       "Midpoint is opaque and consumes only its share of an uneven tick");
  film.Open("river-town");
  Need(film.Intro() && film.Current().unfold == 0 && film.Current().angle == 45 &&
           map.DeskLanding() == 0, "The first cut hands off to the existing folded shot");
  for (float dt : {.03f, .08f}) {
    const auto reveal = map.Advance(dt);
    Need(reveal.cut == Cut::kNone, "The reveal must not cut twice");
    film.Advance(reveal.seconds);
  }
  Need(near(map.Curtain(), .125f) && near(map.Hud(), .875f) && film.Current().unfold > 0 &&
           film.Current().angle == 45 && map.Active(), "Roll starts moving under EaseOutCubic reveal");
  film.Advance(map.Advance(.11f).seconds);
  Need(map.Current() == Phase::kDesk && !map.Active() && map.Curtain() == 0 && film.Intro(),
       "Map input unlocks after 0.42s while the first film continues");

  Need(map.Close(), "Close accepted on an unlocked desk");
  Need(map.Advance(.15f).cut == Cut::kToTown && map.TakeDestination().empty(),
       "Ordinary closing returns without starting a road");
  map.Advance(.17f);
  Need(map.Open() && map.Advance(.20f).cut == Cut::kToDesk, "Return unlocks after 0.32s");
  film.Open("river-town");
  map.LandOnDesk();
  Need(!film.Intro() && film.Current().angle == 70 && map.DeskLanding() == 1,
       "Reopening starts at full lift with a flat scroll at 70 degrees");
  map.Advance(.12f);
  Need(near(map.DeskLanding(), .125f), "Reopen lift eases down rather than cutting");
  map.Advance(.10f);
  Need(!map.Active() && map.DeskLanding() > 0, "Landing can finish its last 20ms after reveal");
  map.Advance(.021f);
  Need(map.DeskLanding() == 0, "Reopen landing reaches the original pose in 0.24s");

  Need(map.Close("bridge") && !map.Close("barn") && !map.Open(), "Departure cannot be overwritten");
  map.Advance(.075f);
  Need(near(map.DeskDeparture(), .5f) && map.Desk() && near(map.Hud(), .5f),
       "The desk focuses during the closing cover");
  Need(map.Advance(.075f).cut == Cut::kToTown && !map.Desk() && map.TownLift() == 1 &&
           map.TakeDestination() == "bridge" && map.TakeDestination().empty(),
       "Selected road is delivered only once, at the opaque cut back to town");
  map.Advance(.085f);
  Need(near(map.TownLift(), .125f) && map.Active() && !map.Open() && !map.Close(),
       "The exploring camera settles while closing input stays locked");
  map.Advance(.085f);
  Need(!map.Active() && map.TownLift() == 0 && map.Hud() == 1 && map.Open(),
       "Normal input, HUD and camera are restored at the end of the close");
}
void LayoutAndInk() {
  rapidjson::Document doc;
  doc.Parse(R"([
    {"id":"bridge", "model":"landmarks/west_bridge.obj", "table_pos":[-0.52,0.31],
      "base_radius":0.18, "yaw_degrees":240, "texture":"bridge_atlas.png"},
    {"id":"start", "landmark":"../bad.obj", "table_pos":[99,0], "base_radius":-0.2},
    {"id":"barn", "pin":[100,200], "landmark":"barn"},
    {"id":"northgate", "obj":"Assets/wartable/landmarks/northgate.obj"}
  ])");
  Need(!doc.HasParseError(), "Valid manifest fixture");
  const auto art = ReadLandmarks(doc);
  const auto& bridge = art.at("bridge");
  Need(bridge.position && bridge.position->x == -.52f && bridge.position->z == .31f &&
           bridge.position->y == kGround && bridge.radius == .18f && bridge.yaw == 180.f &&
           bridge.model == "west_bridge" && bridge.texture == "bridge_atlas",
       "Optional manifest metre layout, radius, variant and rotation");
  Need(!art.at("start").position && !art.at("start").radius && art.at("start").model.empty() &&
           !art.at("barn").position && art.at("barn").model == "barn" &&
           art.at("northgate").model == "northgate",
       "Invalid overrides fall back and legacy pixel pins cannot replace the spacious layout");

  const auto cfg = exploration::TownChapterMap();
  std::vector<NodePick> nodes;
  std::unordered_set<std::string_view> unique;
  for (const auto& node : cfg->nodes) {
    const auto* layout = DefaultLandmark(node.key);
    Need(layout && unique.insert(layout->preferred).second,
         "Each node gets an independent OBJ key");
    const Position p{layout->x, kGround, layout->z};
    nodes.push_back({p, Box(p, layout->radius), false, layout->radius});
  }
  Need(unique.size() == 25, "Full chapter miniature layout");
  for (size_t i = 0; i < nodes.size(); ++i)
    for (size_t j = i + 1; j < nodes.size(); ++j)
      Need(PlanarDistance(nodes[i].pin, nodes[j].pin) >= .37f, "Fallback positions may not crowd");

  const auto routes = Routes(*cfg, nodes, nullptr, cfg->start, {}, {});
  const auto ink = RouteLines(routes, nodes);
  std::vector<Position> drawn;
  for (size_t i = 0; i < ink.size(); ++i) {
    const auto& from = nodes[routes[i].from];
    const auto& to = nodes[routes[i].to];
    const auto& line = ink[i];
    Need(!line.curve.empty() && !line.dots.empty(), "Every default open edge has visible dots");
    Need(std::abs(PlanarDistance(from.pin, line.curve.front()) - from.base_radius -
                  kRouteClearance) < .00001f &&
             std::abs(PlanarDistance(to.pin, line.curve.back()) - to.base_radius -
                      kRouteClearance) < .00001f,
         "Curve sockets lie on base_radius plus 4cm rings");
    for (auto dot : line.dots) {
      for (const auto& node : nodes)
        Need(PlanarDistance(dot, node.pin) + .00001f >=
                 node.base_radius + kRouteClearance + kMaxDotRadius,
             "No circle enters a miniature clearance ring even when highlighted");
      for (const auto used : drawn)
        Need(DotDistance(used, dot) >= kProjectedDotGap, "Dots cannot stack in the shallow view");
      drawn.push_back(dot);
    }
  }
  const std::vector<NodePick> junction{
      {{0, kGround, 0}, {}, false, .16f},
      {{.9f, kGround, -.04f}, {}, false, .14f},
      {{.94f, kGround, .09f}, {}, false, .14f},
  };
  const auto fork = RouteLines({{0, 1, true, false}, {0, 2, false, false}}, junction);
  Need(!fork[0].dots.empty() && !fork[1].dots.empty() &&
           PlanarDistance(fork[0].curve.front(), fork[1].curve.front()) > .105f,
       "Nearly collinear edges fan out at their sockets instead of becoming one line");
}
void Obj() {
  std::istringstream concave(
      "v 0 0 0\nv 2 0 0\nv 2 2 0\nv 1 1 0\nv 0 2 0\n"
      "vt .2 .9\nvn 0 0 3\ns 1\nf -5/1/1 -4/1/1 -3/1/1 -2/1/1 -1/1/1 # notch\n");
  const auto mesh = ReadObj(concave);
  Need(mesh.size() == 3 && mesh[0][0].n.z == 1 && std::abs(mesh[0][0].uv.y - .1f) < .00001f,
       "Concave triangulation, UV, explicit normals, negative indices");
  float area = 0;
  for (const auto& t : mesh) area += Cross(Sub(t[1].p, t[0].p), Sub(t[2].p, t[0].p)).z * .5f;
  Need(std::abs(area - 3) < .0001f, "Triangulation must not fill the notch");
  std::istringstream smooth("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 2 3\nf 1 4 2\n");
  const auto joined = ReadObj(smooth);
  Need(joined.size() == 2 && joined[0][0].n.y > .69f && joined[0][0].n.z > .69f,
       "Missing normals are smoothed across the shared vertex");
  std::istringstream bad("v 1 0 0\nf 1/8 1/8 1/8\n");
  Need(ReadObj(bad).empty(), "Invalid optional mesh falls back");
}
void Privacy() {
  using V = exploration::VisibilityState;
  auto run = act::StartTown(3);
  int hidden = -1, shown = -1;
  for (size_t i = 0; i < run.exploration->visibility().size(); ++i) {
    if (run.exploration->blocked_nodes()[i]) continue;
    if (run.exploration->visibility()[i] == V::kUnseen && run.exploration->plans()[i].Guarded())
      hidden = static_cast<int>(i);
    const auto intel = act::TownNodeIntel(run, int(i));
    if (intel && (intel->has_enemy || intel->has_event_or_chest)) shown = static_cast<int>(i);
  }
  Need(hidden >= 0 && shown >= 0, "Both intel fixtures must exist");
  const auto basic = Intel(&run, shown, true, "visible");
  Need(!basic.full, "BasicIntel must not contain FullIntel");
  run.player.relics.push_back(act::Relic::ScoutGlass);
  const auto unseen = Intel(&run, hidden, false, "DO NOT LEAK");
  Need(unseen.title == "迷雾笼罩" && unseen.rows == std::vector<std::string>{"未探明区域"} &&
           !unseen.full,
       "Hidden guarded node exposes only generic fog even with ScoutGlass");
  const auto full = Intel(&run, shown, true, "visible");
  Need(full.full && full.rows.size() > basic.rows.size(),
       "ScoutGlass shows detail only on revealed nodes");
}

void CampaignLayout() {
  using D = Disaster;
  const std::map<std::string, D> expected{
      {"C2_bridge_fire", D::kFire},       {"U2_plaza_ruins", D::kFire},
      {"W1_river_flood", D::kFlood},      {"W1b_dock_mill", D::kFlood},
      {"U1_viaduct_collapse", D::kFlood}, {"W2_west_slide", D::kRubble},
      {"E1_orchard_wall", D::kRubble},    {"E1b_orchard_gate", D::kRubble},
      {"C1_south_barricade", D::kRaid},   {"E2_store_curfew", D::kRaid},
  };
  const std::array<std::string_view, 4> assets{"fire_ruin", "flood_bridge", "rubble_wall",
                                               "raider_fort"};
  std::array<bool, 4> observed{};
  const auto cfg = exploration::TownChapterMap();
  Need(cfg->blockade_zones.size() == expected.size(), "Update the disaster coverage for new zones");
  for (const auto& z : cfg->blockade_zones) {
    const auto theme = DisasterTheme(z);
    const auto p = BlockadeAnchor(*cfg, z);
    Need(theme.effect == expected.at(z.id) &&
             theme.mesh == assets[static_cast<int>(theme.effect)] && *theme.caption &&
             std::abs(p.x) < kWidth / 2 && std::abs(p.z) < kDepth / 2,
         "Wrong disaster effect, asset, centroid or caption");
  }
  for (int seed = 0; seed < 24; ++seed) {
    const auto run = act::StartTown(seed);
    const auto& rules = *run.exploration;
    auto legal = rules.GetLegalMoves();
    std::vector<NodePick> regions(cfg->nodes.size());
    for (size_t i = 0; i < regions.size(); ++i) {
      regions[i].closed = rules.blocked_nodes()[i];
      regions[i].pin = World({50.f + float(i % 5) * 320.f, 55.f + float(i / 5) * 225.f});
      regions[i].box = Box(regions[i].pin);
    }
    for (int id : rules.selected_zones()) {
      const auto& zone = cfg->blockade_zones[id];
      observed[static_cast<int>(DisasterTheme(zone).effect)] = true;
      for (int node : zone.nodes) {
        Need(regions[node].closed, "Active disaster must hide all member nodes");
        const auto p = regions[node].pin;
        Need(Pick(regions, {}, {{p.x, 4, p.z}, {p.x, -2, p.z}}).node < 0,
             "Closed node has no pickable miniature");
      }
    }
    Need(!legal.empty(), "Missing test route from start");
    const auto routes = Routes(*cfg, regions, &rules, rules.current(), legal, {legal.front()});
    size_t expected_count = 0, next_count = 0, history_count = 0;
    for (size_t i = 0; i < cfg->edges.size(); ++i) {
      const auto& e = cfg->edges[i];
      if (!regions[e.from].closed && !regions[e.to].closed && !rules.blocked()[i]) ++expected_count;
    }
    for (const auto& route : routes) {
      Need(!regions[route.from].closed && !regions[route.to].closed,
           "Route must never have a closed endpoint");
      next_count += route.next;
      history_count += route.history;
    }
    Need(routes.size() == expected_count && next_count == legal.size() && history_count == 1,
         "Open edge filtering, reachable emphasis, or first travelled edge is wrong");
  }
  for (bool used : observed) Need(used, "Seeds must exercise all four active disaster themes");
}
void CanyonCableGeometry() {
  namespace ex = exploration;
  const auto cfg = ex::SecondChapterMap();
  std::vector<NodePick> nodes(cfg->nodes.size());
  for (size_t i = 0; i < nodes.size(); ++i) {
    nodes[i].pin = World(*cfg->nodes[i].map_pin);
    nodes[i].box = Box(nodes[i].pin);
  }
  const auto cfg_edge = std::find_if(cfg->edges.begin(), cfg->edges.end(), [](const auto& e) {
    return e.traversal == ex::EdgeTraversal::kZipline;
  });
  Need(cfg_edge != cfg->edges.end(), "canyon routes include zipline");
  const int launch = cfg_edge->from, landing = cfg_edge->to;
  const auto forward = Routes(*cfg, nodes, nullptr, launch, {landing}, {launch, landing});
  const auto reverse = Routes(*cfg, nodes, nullptr, landing, {launch}, {landing, launch});
  auto route_index = [&](const auto& routes) {
    return std::find_if(routes.begin(), routes.end(), [&](const auto& r) {
      return r.from == launch && r.to == landing;
    }) - routes.begin();
  };
  const auto i = route_index(forward), j = route_index(reverse);
  Need(size_t(i) < forward.size() && size_t(j) < reverse.size() && forward[i].next &&
           forward[i].history && forward[i].cable && !reverse[j].next && !reverse[j].history,
       "picked landing can be highlighted but the reverse never creates a selectable route");
  const auto inks = RouteLines(forward, nodes);
  const auto& ink = inks[i];
  Need(!ink.cable.empty() && !ink.arrows.empty() && ink.dots.empty() &&
           ink.curve.front().y > ink.curve.back().y && ink.curve.back().y > kRoute,
       "zipline geometry is an elevated downhill cable, not a dotted road");
  const auto a = nodes[launch].pin, b = nodes[landing].pin;
  const auto along = [=](Position p) { return (p.x - a.x) * (b.x - a.x) + (p.z - a.z) * (b.z - a.z); };
  float last = -1;
  for (const auto& arrow : ink.arrows) {
    Need(along(arrow[0]) > last && along(arrow[0]) > along(arrow[1]) &&
             along(arrow[0]) > along(arrow[2]), "arrow tips point from launch toward landing");
    last = along(arrow[0]);
  }
  const auto p = cfg->nodes[launch].Anchor(), q = cfg->nodes[landing].Anchor();
  const auto start = ex::presentation::SampleZipline(p, q, 0),
             mid = ex::presentation::SampleZipline(p, q, .5f),
             end = ex::presentation::SampleZipline(p, q, 1);
  Need(start.foot.y == p.y && end.foot.y == q.y && start.lean == 0 && end.lean == 0 &&
           mid.foot.y < (p.y + q.y) / 2 && mid.foot.y > q.y && mid.lean > 0 &&
           ex::presentation::kZiplineSeconds == 2.65f, "sag, suspended pose and exact landing");

  using namespace ex::presentation;
  const auto same=[](ex::Vec3 a,ex::Vec3 b) {
    return std::hypot(a.x-b.x,a.z-b.z)<.0001f && std::abs(a.y-b.y)<.0001f;
  };
  for (const auto& e : cfg->edges) if (e.IsCable()) {
    const auto cable=CableFor(*cfg,e.from,e.to);
    const auto a=cfg->nodes[e.from].Anchor(), b=cfg->nodes[e.to].Anchor();
    const bool upper=cfg->nodes[e.from].key=="upper_trestle";
    Need(cable.surveyed && same(cable.launch,upper ? ex::Vec3{23.90f,28.32f,-19.35f}
                                                : ex::Vec3{29.25f,22.82f,4.85f}) &&
         same(cable.arrival,upper ? ex::Vec3{-23.45f,13.66f,-18.65f}
                                 : ex::Vec3{-26.75f,5.16f,21.15f}),"surveyed cable endpoints");
    ex::Vec3 raised=cable.launch;
    raised.y+=.6f;
    Need(std::hypot(raised.x-a.x,raised.z-a.z)>5.f && InLaunchArea(raised,a,cable) &&
             InLaunchArea(a,a,cable) && !InLaunchArea({a.x+30,a.y,a.z},a,cable),
         "elevated launch platform must be reachable, but not a distant district");
    const auto hook=SampleZipline(cable,a,b,.08f);
    const auto rear=SampleZipline(cable,a,b,.17f);
    const auto fast=SampleZipline(cable,a,b,(kHookEnd+kBrakeEnd)*.5f);
    const auto brake=SampleZipline(cable,a,b,.83f);
    const auto drop=SampleZipline(cable,a,b,.93f);
    const auto landed=SampleZipline(cable,a,b,1.f);
    Need(hook.phase==SlidePhase::Hook && same(hook.pulley,cable.launch) &&
             hook.foot.y>a.y && rear.phase==SlidePhase::Ride && rear.lean<0 && rear.gripping,
         "takeoff, hook and initial counter-swing");
    Need(fast.phase==SlidePhase::Ride && fast.gripping && fast.speed_norm>.99f &&
             rear.speed_norm<fast.speed_norm && brake.speed_norm<.1f &&
             fast.lean>9.f && fast.lean<14.f &&
             std::abs(fast.pulley.y-(cable.launch.y+cable.arrival.y)*.5f+cable.sag)<.001f &&
             fast.foot.y<fast.pulley.y-1.5f,
         "accelerate, track surveyed sag, and brake smoothly");
    Need(drop.phase==SlidePhase::Land && !drop.gripping && drop.speed_norm==0 &&
             same(drop.pulley,cable.arrival) && drop.landing>0 && drop.foot.y>b.y &&
             same(landed.foot,b) && same(landed.pulley,cable.arrival) && landed.lean==0,
         "release, cushion and land at exact target");
    float previous=0;
    for (int i=0;i<=200;++i) {
      const auto f=SampleZipline(cable,a,b,i/200.f);
      Need(f.progress>=previous && f.speed_norm>=0 && f.speed_norm<=1 &&
               same(f.pulley,CablePoint(cable,f.progress)) && std::abs(f.lean)<=14.f,
           "wheel contact and monotone bounded motion throughout");
      previous=f.progress;
    }
  }
  const auto synthetic=SyntheticCable(p,q);
  Need(!synthetic.surveyed && synthetic.launch.y==p.y+2.15f &&
       synthetic.arrival.y==q.y+2.15f,"synthetic station height");
  const ZipCable long_station{{12,2,0},{18,1,0},.2f};
  Need(InLaunchArea({6,44,4},{0,0,0},long_station) &&
           !InLaunchArea({6,44,4.3f},{0,0,0},long_station),"station connector capsule");
  for (bool right : {false,true}) {
    for (int i=0;i<4;++i) {
      const float u=(i+.5f)/4.f;
      const auto hook=ZiplineAtlas(SampleZipline(p,q,kHookEnd*u),right);
      const auto land=ZiplineAtlas(SampleZipline(p,q,kBrakeEnd+(1-kBrakeEnd)*u),right);
      Need(hook.row==0 && land.row==3 && hook.column==i && land.column==i &&
           hook.mirror==right && land.mirror==right,"ordered hook/release frames and direction");
    }
    int last=0, changes=0;
    for (int i=0;i<500;++i) {
      const float t=kHookEnd+(kBrakeEnd-kHookEnd)*i/500.f;
      const auto ride=ZiplineAtlas(SampleZipline(p,q,t),right);
      Need(ride.row==(right ? 2 : 1) && !ride.mirror,"dedicated left/right ride rows");
      if (ride.column!=last) {
        Need(ride.column==(last+1)%4,"flight animation skipped or reversed a frame");
        ++changes;
      }
      last=ride.column;
    }
    Need(changes>=19 && changes<=23,"ride did not cycle at approximately 10–12 fps");
  }
}
}  // namespace

int main() {
  Picking();
  Film();
  MapHandoff();
  LayoutAndInk();
  Obj();
  Privacy();
  CampaignLayout();
  CanyonCableGeometry();
}
