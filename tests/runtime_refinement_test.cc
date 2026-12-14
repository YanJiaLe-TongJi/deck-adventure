#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "canyon_shaders.h"
#include "scene/chapter1/Source/runtime/forge_environment.h"
#include "scene/chapter1/Source/runtime/intent_layout.h"
#include "scene/chapter1/Source/runtime/light_rig.h"
#include "scene/chapter1/Source/runtime/portal_palette.h"
#include "scene/chapter1/Source/runtime/spatial_batches.h"
#include "scene/chapter1/Source/runtime/town_ao.h"
#include "scene/chapter1/Source/runtime/town_surface.h"
#include "scene/chapter1/Source/runtime/town_manifest.h"
#include "third_party/rapidjson/document.h"
#include "scene/chapter1/Source/runtime/wartable_manifest.h"
#include "scene/chapter1/Source/runtime/wartable_routes.h"

namespace {
using namespace market;
using exploration::Vec3;
void Check(bool ok, const std::string& msg) {
  if (!ok) throw std::runtime_error(msg);
}
bool Near(float a, float b) { return std::abs(a - b) < .0001f; }
struct Point {
  float x, y;
};
using Grid = TownSurface<Point>;

void IntentLayout() {
  const auto packed = FitIntents({510, 533, 581}, 235, 332);
  Check(packed.y > 332 && packed.centers.size() == 3 &&
            packed.centers[0] + 154 < packed.centers[1] &&
            packed.centers[1] + 154 < packed.centers[2],
        "crowded upper stair standees need a clear, ordered intent row");
  Check(FitIntents({80, 721}, 201, 327).centers == std::vector<float>({82, 721}),
        "labels follow their own actors after a defeat");
  Check(FitIntents({}, 230, 320).centers.empty(), "last target removed");
  Check(FitIntents({511}, 292, 447).y + 61 < 292, "high formation clears top HUD");
  for (int n = 1; n <= 5; ++n) {
    for (int x = -48; x <= 1008; x += 6) {
      std::vector<float> heads;
      for (int i = 0; i < n; ++i) heads.push_back(float(x + i * i * 30));
      const auto row = FitIntents(heads, 241, 350);
      Check(row.y >= 350 && row.y + 61 < 490 && row.centers.front() >= 82 &&
                row.centers.back() <= 878,
            "intent off screen");
      for (int i = 1; i < n; ++i)
        Check(row.centers[i] - row.centers[i - 1] > 154, "crossed tethers or labels");
    }
  }
  std::cout << "PASS packed, edge, eliminated and high formation intent labels\n";
}

void Manifest() {
  const std::string source = R"({"nodes":[
  {"id":"a","name":"west","number":2,"pin":[2,1],"hub":[0,0],
   "ports":[{"edge":"ab","to":"b","at":[1,0],"arrival":[2,0],"half_width":1,
             "direction":[1,0],"route":[[0,0],[2,0]]}]},
  {"id":"b","name":"east","number":1,"pin":[3,1],"hub":[2,0],
   "ports":[{"edge":"ab","to":"a","at":[1,0],"arrival":[0,0],
             "direction":[-1,0],"route":[[2,0],[0,0]]}]}],
  "edges":[{"a":"a","b":"b","line":[[0,0],[2,0]]}]})";
  Check(ParseTownManifest(source)["nodes"].Size() == 2, "valid town survey");
  auto reject = [&](const std::string& token, const std::string& value) {
    auto s = source;
    s.replace(s.find(token), token.size(), value);
    try {
      ParseTownManifest(s);
    } catch (const std::invalid_argument&) {
      return;
    }
    throw std::runtime_error("accepted malformed " + token);
  };
  reject("\"nodes\"", "\"missing\"");
  reject("\"name\":\"west\"", "\"name\":5");
  reject("\"number\":2", "\"number\":1");
  reject("[2,1]", "[false]");
  reject("[2,1]", "[1e60,1]");
  reject("\"half_width\":1", "\"half_width\":-1");
  reject("\"direction\":[1,0]", "\"direction\":[0,0]");
  reject("\"route\"", "\"unknown\"");
  reject("\"to\":\"b\"", "\"to\":\"x\"");
  reject("\"line\":[[0,0],[2,0]]", "\"line\":null");
  std::cout << "PASS legacy route ordering and 10 rejected survey mutations\n";
}
void ReceiverCoverage(const std::string& source) {
  std::ifstream in(source + ".json");
  const std::string stamp(std::istreambuf_iterator<char>(in), {});
  rapidjson::Document doc;
  doc.Parse(stamp.c_str());
  TownAO whole, legacy;
  Check(!doc.HasParseError() && whole.Parse(doc) && !whole.north_first, "invalid town AO bounds");
  unsigned hero = 0, landmarks = 0, enemies = 0, covered = 0;
  for (const auto& node : exploration::TownChapterMap()->nodes) {
    const auto& s = *node.staging;
    const auto probe = [&](const auto& p, unsigned& old) {
      if (legacy.Covers(p.x, p.y)) ++old;
      Check(whole.Covers(p.x, p.y), "staging outside town AO: " + node.key);
      ++covered;
    };
    probe(s.hero_spot, hero);
    probe(s.landmark_spot, landmarks);
    for (const auto& p : s.enemy_spots) probe(p, enemies);
  }
  Check(hero == 5 && landmarks == 4 && enemies == 12 && covered == 125, "town coverage fixture");
  Check(!whole.Covers(whole.west - .1f, 0) && !whole.Covers(0, whole.south + whole.height + .1f),
        "off-map AO did not revert to neutral");
  const ReceiverStamp current{doc["stage_crc32"].GetUint(), doc["mesh_crc32"].GetUint(),
                              doc["samples_crc32"].GetUint(), doc["walk_crc32"].GetUint(),
                              doc["png_crc32"].GetUint()};
  Check(current.Matches(doc), "matching v3 receiver rejected");
  std::ifstream image(source + ".png", std::ios::binary);
  Check(bool(image), "missing town receiver");
  std::uint32_t crc = 0xffffffffu;
  for (char byte; image.get(byte);) {
    crc ^= static_cast<unsigned char>(byte);
    for (int j = 0; j < 8; ++j) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
  }
  Check(~crc == current.png, "wrong town AO image");
  for (const auto* key :
       {"stage_crc32", "mesh_crc32", "samples_crc32", "walk_crc32", "png_crc32"}) {
    const auto before = doc[key].GetUint();
    doc[key].SetUint(before ^ 1u);
    Check(!current.Matches(doc), "stale v3 receiver accepted");
    doc[key].SetUint(before);
  }
  rapidjson::Document packed;
  packed.Parse(
      R"({"floor_ao_bounds":[1,2,3,4],"floor_ao_channels":{"gb":"receiver metres = uint16_be * 64/65535 - 16"}})");
  TownAO rgb;
  Check(rgb.Parse(packed) && rgb.packed_height && !whole.packed_height,
        "native GB height not selected");
  for (const bool north : {false, true}) {
    rgb.north_first = north;
    for (int stride : {3, 4}) {
      std::vector<uint8_t> pixels(4 * stride, 77);
      const auto cell = [&](int k) { return (north ? k ^ 2 : k) * stride; };
      pixels[cell(2) + 1] = pixels[cell(2) + 2] = 0;
      auto expected = pixels;
      expected[cell(0) + 1] = 64;
      expected[cell(0) + 2] = 0;
      const std::vector<float> heights{0, 8, 5, -30};
      const std::vector<uint8_t> walk{1, 0, 1, 1};
      Check(!rgb.AlignWalkable(pixels.data(), pixels.size() - 1, stride, 2, 2, heights, walk) &&
                !rgb.AlignWalkable(pixels.data(), pixels.size(), stride, 2, 3, heights, walk) &&
                rgb.AlignWalkable(pixels.data(), pixels.size(), stride, 2, 2, heights, walk) == 1 &&
                pixels == expected &&
                !rgb.AlignWalkable(pixels.data(), pixels.size(), stride, 2, 2, heights, walk),
            "walkable alignment must preserve AO, unbaked space and non-walkable support");
    }
  }
  packed["floor_ao_channels"]["gb"].SetString("other");
  Check(rgb.Parse(packed) && !rgb.packed_height, "guessed unknown height encoding");
  packed["floor_ao_channels"]["gb"].SetInt(1);
  Check(!rgb.Parse(packed), "accepted invalid receiver encoding");
  doc["floor_ao_rows"].SetString("north_to_south");
  TownAO flipped;
  Check(flipped.Parse(doc) && flipped.north_first && flipped.SameExtent(whole), "north-first bake");
  doc["floor_ao_rows"].SetString("south?");
  Check(!flipped.Parse(doc), "invalid receiver row order");
  doc["floor_ao_rows"].SetString("south_to_north");
  for (double width : {0., -1., 1.e100}) {
    doc["floor_ao_bounds"][2].SetDouble(width);
    Check(!flipped.Parse(doc) && flipped.SameExtent(whole),
          "invalid AO extent changed active bounds");
  }
  std::cout
      << "PASS town AO 125/125 staging samples, legacy 5/25 heroes, version checks and row order\n";
}

void TownSurvey() {
  std::ifstream in("chapter.json", std::ios::binary);
  const std::string text(std::istreambuf_iterator<char>(in), {});
  const auto doc = ParseTownManifest(text);
  const Grid nav("nodes/town");
  const auto point = [](const auto& v) { return Point{v[0].GetFloat(), v[1].GetFloat()}; };
  std::map<std::string, std::pair<int, Point>> places;
  int id = 0;
  for (const auto& n : doc["nodes"].GetArray()) {
    auto hub = point(n["hub"]);
    places.emplace(n["id"].GetString(), std::make_pair(++id, hub));
    Check(nav.Free(hub) && nav.District(hub) == id, "wrong district at town hub");
  }
  size_t directions = 0, samples = 0, obstacles = 0;
  for (const auto& n : doc["nodes"].GetArray()) {
    const auto& here = places.at(n["id"].GetString());
    const int a = here.first;
    const auto from = here.second;
    for (const auto& e : n["ports"].GetArray()) {
      const auto& next_hub = places.at(e["to"].GetString());
      const int b = next_hub.first;
      const auto to = next_hub.second;
      const auto lane = [&](Point p) {
        const auto d = nav.District(p);
        return !d || d == a || d == b;
      };
      std::vector<Point> bends;
      for (const auto& v : e["route"].GetArray()) {
        bends.push_back(point(v));
        if (!nav.Free(bends.back())) ++obstacles;
      }
      const auto route = nav.LanePath(from, to, bends, a, b, lane);
      const auto name = std::string(n["id"].GetString()) + " -> " + e["to"].GetString();
      Check(!route.empty() && nav.SingleCrossing(from, route, a, b), "town detour failed " + name);
      auto cursor = from;
      for (auto p : route) {
        Check(nav.Clear(cursor, p, lane), "invalid town segment " + name);
        const float d = std::hypot(p.x - cursor.x, p.y - cursor.y);
        const auto start = cursor;
        const int count = std::max(1, int(std::ceil(d / .03f)));
        for (int j = 1; j <= count; ++j) {
          const float t = float(j) / count;
          const Point next =
              j == count ? p : Point{start.x + (p.x - start.x) * t, start.y + (p.y - start.y) * t};
          Check(nav.Step(cursor, next, lane) &&
                    std::abs(nav.Ground(cursor) - nav.Ground(next)) <= Grid::kRiser + .001f,
                "town foot lost support " + name);
          cursor = next;
          ++samples;
        }
      }
      Check(cursor.x == to.x && cursor.y == to.y, "did not reach exact hub " + name);
      ++directions;
    }
  }
  Check(id == 25 && directions == 72, "town survey incomplete");
  std::cout << "PASS 25 hubs, " << directions << " paths with one crossing, " << samples
            << " supported footsteps, " << obstacles << " obstructed bends avoided\n";
}

void Terrain() {
  const Grid ramp(2, 2, -2, -1, .25f, {0, .08f, .06f, .16f}, {1, 1, 1, 1}, {1, 1, 2, 2});
  Check(Near(ramp.Ground({-1.875f, -.875f}), .075f), "bilinear weights");
  Check(Near(ramp.Ground({-1.9375f, -.8125f}), .06875f), "asymmetric slope");
  Check(Near(ramp.Ground({-1.75f, -.75f}), .16f), "last support at NE corner");
  float last = 0;
  for (int i = 1; i <= 100; ++i) {
    const float level = ramp.Ground({-2.f + i * .0025f, -1.f + i * .0025f});
    Check(level > last && level - last < .002f, "staircase pop");
    last = level;
  }
  Check(Grid::Follow(0, .16f, 1.f / 60) > .1f && Grid::Follow(0, .16f, 1.f / 60) < .16f &&
            Near(Grid::Follow(.05f, .09f, 1.f / 30),
                 Grid::Follow(Grid::Follow(.05f, .09f, 1.f / 60), .09f, 1.f / 60)),
        "foot lag and timestep");
  const Grid cliff(2, 1, 0, 0, 1, {1, 3}, {1, 1}, {1, 2});
  Check(Near(cliff.Ground({.45f, 0}), 1) && Near(cliff.Ground({.55f, 0}), 3) &&
            !cliff.Step({0, 0}, {1, 0}) && cliff.Path({0, 0}, {1, 0}).empty(),
        "cross-cliff interpolation");
  const Grid edge(2, 2, 0, 0, 1, {0, 0, 0, .18f}, {1, 1, 0, 1}, {1, 1, 0, 1});
  Check(std::abs(edge.Ground({.4999f, .38f}) - edge.Ground({.5001f, .38f})) < .0001f &&
            !edge.Step({0, 0}, {1, 1}),
        "discontinuous support or diagonal shortcut at an open stair edge");
  const Grid corner(2, 2, 0, 0, 1, {0, .1f, .1f, .12f}, {1, 0, 0, 1}, {1, 1, 2, 2});
  Check(!corner.Step({0, 0}, {1, 1}) && !corner.Clear({1, 1}, {0, 0}) &&
            corner.Path({0, 0}, {1, 1}).empty() && Near(corner.Ground({.49f, .49f}), 0),
        "blocked diagonal corner");
  const Grid grid(5, 3, 0, 0, 1, std::vector<float>(15), std::vector<uint8_t>(15, 1),
                  {1, 1, 0, 2, 2, 1, 1, 0, 2, 2, 1, 1, 0, 2, 2});
  const Point start{0, 0}, goal{4, 0};
  const auto gate = [](Point p) { return p.x != 2 || p.y > 1.5f; };
  const auto closed = [](Point p) { return p.x != 2; };
  Check(!grid.Step(start, goal, gate) && !grid.Clear(start, goal, gate) &&
            grid.Path(start, goal, closed).empty() && grid.Path(start, {5, 2}).empty(),
        "barrier must apply to keys, ray and BFS");
  const std::vector<Point> bends = {start, {2, 0}, goal};
  const auto lane = grid.LanePath(start, goal, bends, 1, 2, gate);
  Check(!lane.empty() && grid.SingleCrossing(start, lane, 1, 2) &&
            grid.LanePath(start, goal, bends, 1, 2, closed).empty(),
        "detour bypassed a closed gate");
  const Grid tread(3, 1, 0, 0, .25f, {.14f, .14f, .28f}, {1, 0, 1}, {1, 0, 1});
  const auto inside = tread.SurveyFoot({.25f, 0}, 1, .14f, .3f);
  Check(inside && inside->x == 0 && !tread.SurveyFoot({.25f, 0}, 1, .15f, .2f) &&
            !tread.SurveyFoot({.25f, 0}, 2, .14f, .3f),
        "wrong district or tread");
  const auto path = grid.Path(start, goal, gate);
  Check(path.size() > 1 && grid.SingleCrossing(start, path, 1, 2), "detour with one AP boundary");
  Point p = start;
  for (auto end : path) {
    Check(grid.Clear(p, end, gate), "smoothed line clipped gate");
    const auto origin = p;
    for (int j = 1; j <= 31; ++j) {
      const Point q{origin.x + (end.x - origin.x) * j / 31.f,
                    origin.y + (end.y - origin.y) * j / 31.f};
      Check(grid.Step(p, q, gate), "split path disagrees with click preflight");
      p = q;
    }
  }
  Check(!grid.SingleCrossing(start, {goal, start, goal}, 1, 2), "crossing back charges twice");
  const Grid third(3, 1, 0, 0, 1, {0, 0, 0}, {1, 1, 1}, {1, 3, 2});
  Check(!third.SingleCrossing(start, {{2, 0}}, 1, 2), "third district was crossed");
  std::cout << "PASS support interpolation, foot damping and shared manual/click preflight\n";
}

void Lights() {
  struct PointLight {
    float x, y, z, w;
  };
  std::vector<PointLight> lights(23, {0, 0, 0, 1});
  lights.push_back({-5, 0, 0, 2});
  lights.push_back({5.05f, 0, 0, 3});
  LightRig rig;
  Check(rig.Update(lights, Vec3{}, 0) && rig.Count() == 24 && rig.Index(23) == 23,
        "nearest light set");
  for (int i = 1; i <= 20; ++i) {
    const Vec3 pos{i % 2 ? .20f : -.20f, 0, 0};
    Check(!rig.Update(lights, pos, i * .01f) && rig.Index(23) == 23 && rig.Power(23) == 1,
          "bisector shimmer");
  }
  float power = 1;
  int changes = 0;
  for (int i = 1; i <= 40; ++i) {
    const size_t previous = rig.Index(23);
    rig.Update(lights, Vec3{.5f, 0, 0}, .2f + i * .01f);
    const auto s = rig.Sample(lights, 23);
    const float weight = rig.Power(23);
    Check(std::abs(weight - power) < .14f && Near(s.w, lights[rig.Index(23)].w * weight),
          "light handoff was discontinuous");
    if (rig.Index(23) != previous) {
      Check(weight == 0 && previous == 23 && rig.Index(23) == 24, "position switched under power");
      ++changes;
    }
    power = weight;
  }
  Check(changes == 1 && power == 1 && rig.Sample(lights, 24).w == 0, "handoff incomplete");
  rig.Reset();
  Check(rig.Update(lights, Vec3{-3, 0, 0}, .6f) && rig.Index(0) == 23,
        "nearest light after camera cut");
  std::set<size_t> slots;
  for (size_t i = 0; i < rig.Count(); ++i)
    Check(rig.Index(i) != 24 && rig.Power(i) == 1 && slots.insert(rig.Index(i)).second,
          "portal cut carried old lamps");
  lights.clear();
  Check(rig.Update(lights, Vec3{}, 1) && rig.Count() == 0 && !rig.Sample(lights, 0).w,
        "empty rig retained stale slot");
}

void View() {
  using namespace streaming;
  const ViewFrustum view({0, 0, 0}, {1, 0, 0}, {0, 0, 1}, 24, 16.f / 9, 2.5f, 240, 0);
  Check(!view.Intersects(WorldBounds{}) && !view.Intersects({{-1, -1, 1}, {1, 1, 2}}) &&
            !view.Intersects({{-1, -1, -300}, {1, 1, -250}}),
        "near and far planes");
  Check(view.Intersects({{-1, -1, -40}, {1, 1, -20}}) &&
            view.Intersects({{3.99f, 0, -10}, {100, 1, -9}}) &&
            !view.Intersects({{4.5f, 0, -10}, {100, 1, -9}}) &&
            !view.Intersects({{0, 2.5f, -10}, {1, 10, -9}}),
        "expanded side planes");
  const ViewFrustum turned({5, 5, 5}, {0, 0, 1}, {-1, 0, 0}, 24, 4.f / 3, 2.5f, 240);
  Check(turned.Intersects({{24, 3, 2}, {27, 7, 8}}) && !turned.Intersects({{-10, 3, 2}, {0, 7, 8}}),
        "rotated camera");
  VisibilityHold hold;
  Check(!hold.Test(false, 0) && hold.Test(true, 1) && hold.Test(false, 1.19f) &&
            !hold.Test(false, 1.21f),
        "exit hysteresis");
  const auto map = exploration::SecondChapterMap();
  ChunkStreamer stream(CanyonFallback(*map), *map);
  ChunkBatches source(stream.Manifest().chunks.size());
  source.front().resize(1);
  for (size_t i = 0; i < map->nodes.size(); ++i) {
    auto p = map->nodes[i].Anchor();
    wartable::Triangle tri{};
    for (int j = 0; j < 3; ++j) {
      tri[j].p = p;
      tri[j].n = {0, 1, 0};
      tri[j].uv = {float(i), float(j)};
    }
    source.front()[0].tris.push_back(tri);
  }
  const auto packed = PackForView(source, stream, *map);
  std::set<size_t> ids;
  for (size_t owner = 0; owner < packed.size(); ++owner) {
    for (const auto& batch : packed[owner])
      for (const auto& tri : batch.tris) {
        const int id = int(tri[0].uv.x);
        Check(stream.ChunkFor(id) == owner && tri[1].n.y == 1 && tri[2].uv.y == 2 &&
                  ids.insert(id).second,
              "spatial packing changed triangle ownership, attributes or multiplicity");
      }
  }
  Check(ids.size() == map->nodes.size(), "lost triangle");
  std::cout << "PASS light hysteresis, fade, camera planes, exit hold and world ownership\n";
}

void Forge() {
  using namespace canyon_mesh;
  using F = ForgeSurface;
  Material m;
  m.color = {1, .10f, .01f};
  m.emission = {1, .45f, .1f};
  for (const auto& [texture, sem] :
       std::vector<std::pair<std::string, F>>{{"ch3_red_rock.png", F::Rock},
                                              {"ch3_russet_scree.png", F::Rock},
                                              {"ch3_lava_surface.png", F::LavaSurface},
                                              {"molten_lava.png", F::LavaSurface},
                                              {"lava_chute.png", F::LavaSurface},
                                              {"ch3_magma_flow.png", F::LavaSurface},
                                              {"lava.png", F::LavaSurface},
                                              {"slag_crust.png", F::LavaSurface},
                                              {"spent_slag.png", F::Rock},
                                              {"lavatory.png", F::Rock},
                                              {"molten_lavatory.png", F::Rock},
                                              {"ch3_thin_tap.png", F::LavaSurface},
                                              {"ch3_furnace.png", F::Furnace},
                                              {"kiln_throat.png", F::Furnace},
                                              {"lamp_mica.png", F::Lantern},
                                              {"mine_lantern.png", F::Lantern},
                                              {"fire_strip.png", F::FlameCard},
                                              {"FireStrip.png", F::FlameCard},
                                              {"ch3_forged_panel.png", F::Metal},
                                              {"ch3_flame_card.png", F::FlameCard},
                                              {"ch3_portal_violet.png", F::PortalViolet},
                                              {"ch3_azurite_inlay.png", F::PortalAzure},
                                              {"ch3_amber_inlay.png", F::PortalAmber}}) {
    m.texture = texture;
    Check(ForgeSemantic(m) == sem, "misclassified " + texture);
    Material named;
    named.texture = "swatch.png";
    named.name = texture.substr(0, texture.find('.')) + "_0f3ab9";
    Check(ForgeSemantic(named) == sem, "misclassified material " + named.name);
  }
  using namespace wartable;
  const auto map = exploration::ThirdChapterMap();
  Check(IsForge(map->id) && ForgeTheme("molten_forge") && ForgeTheme("forge_depths") &&
            !ForgeTheme("alpine_winter"),
        "theme routing");
  std::vector<NodePick> nodes;
  for (const auto& n : map->nodes) {
    const auto a = n.Anchor();
    nodes.push_back({{a.x * .015f, kGround, a.z * .015f}, {}});
  }
  const auto routes = Routes(*map, nodes, nullptr, 25, {4, 13}, {});
  std::vector<Route> portals, carts;
  std::set<unsigned> colors;
  int vault = 0, roads = 0;
  for (const auto& r : routes) {
    if (r.minecart) {
      Check(!r.cable && !r.Teleport() && !r.next, "minecart rendered as a portal or zipline");
      carts.push_back(r);
    } else if (!r.Teleport()) {
      Check(!r.cable && !r.directed, "unexpected forge road traversal");
      ++roads;
    }
    if (!r.Teleport()) continue;
    Check(!r.cable && !r.directed && r.portal_group == "azure", "invalid portal on V6 desk");
    if (r.next) ++vault;
    colors.insert(NetworkColor(r.portal_group).hex);
    portals.push_back(r);
  }
  Check(portals.size() == 2 && vault == 2 && colors.size() == 1 &&
            colors.count(NetworkColor("azure").hex) && carts.size() == 2 && roads == 40,
        "V6 desk requires two vault arcs, two railways and 40 roads");
  const auto rails = RouteLines(carts, nodes);
  for (size_t i = 0; i < carts.size(); ++i) {
    const auto& r = carts[i];
    const auto& line = rails[i];
    Check((r.directed && r.from == 10 && r.to == 21) ||
              (!r.directed && r.from == 7 && r.to == 18),
          "minecart line direction on desk");
    Check(line.curve.size() > 2 && line.cable.size() >= 2 * (line.curve.size() - 1) &&
              line.dots.empty() && !line.arrows.empty() == r.directed,
          "two rails and downhill arrows only for the gravity line");
    for (auto [from, to] : {std::pair{r.from, r.to}, std::pair{r.to, r.from}}) {
      const auto at_station = Routes(*map, nodes, nullptr, from, {to}, {});
      const auto active = std::count_if(at_station.begin(), at_station.end(),
                                        [](const auto& x) { return x.minecart && x.next; });
      Check(active == int(!r.directed || r.from == from), "invalid return ticket on desk");
    }
  }
  const auto ink = RouteLines(portals, nodes);
  for (size_t i = 0; i < portals.size(); ++i) {
    const auto& r = portals[i];
    const auto& line = ink[i];
    const auto a = nodes[r.from].pin, b = nodes[r.to].pin;
    Check(line.dots.empty() && line.arrows.empty() && line.curve.size() > 10 &&
              line.curve[line.curve.size() / 2].y > kRoute + .2f,
          "portal arc geometry");
    auto reversed = r;
    std::swap(reversed.from, reversed.to);
    const auto reversed_ink = RouteLines({reversed}, nodes);
    const auto& back = reversed_ink.front().curve;
    Check(back.size() == line.curve.size(), "missing reciprocal portal arc");
    for (size_t j = 0; j < back.size(); ++j) {
      const auto point = line.curve[line.curve.size() - j - 1];
      Check(PlanarDistance(point, back[j]) < .0001f && Near(point.y, back[j].y),
            "reverse portal arc changed shape");
    }
    const auto p = PortalTraveler(a, b, .37f, line.curve);
    auto reverse = line.curve;
    std::reverse(reverse.begin(), reverse.end());
    const auto q = PortalTraveler(b, a, .63f, reverse);
    Check(PlanarDistance(p, q) < .0001f && Near(p.y, q.y) && p.y > kGround + .15f,
          "reverse trip left the arc");
  }
  nodes[25].closed = true;
  const auto closed = Routes(*map, nodes, nullptr, 4, {25}, {});
  for (const auto& r : closed) Check(r.from != 25 && r.to != 25, "sealed vault still selectable");
  std::cout << "PASS forge materials, two azure desk arcs and both minecart lines\n";
}
void ForgeEnvironment() {
  using namespace canyon_mesh;
  const auto phase = [](float x, float z, bool second) {
    wartable::Triangle t{};
    t[0].p = {x - .34f, 1, z + .27f};
    t[1].p = {x + .34f, 3, z - .27f};
    t[2].p = second ? wartable::Position{x - .34f, 3, z + .27f}
                    : wartable::Position{x + .34f, 1, z - .27f};
    return forge::FlamePhase(t);
  };
  Check(phase(7, -4, true) == phase(7, -4, false) && phase(7, -4, true) != phase(9, 5, true),
        "split or synchronized brazier frames");
  forge::FireSocket socket{{1, 4.8f, 2}};
  wartable::Triangle coals{};
  coals[0].p = {0, 4, 1};
  coals[1].p = {2, 4, 1};
  coals[2].p = {1, 4, 3};
  socket.SampleBed(coals);
  std::swap(coals[0], coals[2]);
  for (auto& v : coals) v.p.y -= .5f;
  socket.SampleBed(coals);
  for (auto& v : coals) {
    v.p.x += 5;
    v.p.y += .9f;
  }
  socket.SampleBed(coals);
  socket.SampleBed({});
  Check(Near(socket.Height(), 2) && Near(socket.Width(), 1.44f) &&
            Near(socket.Base().y, 3.84f) && Near(socket.Base().y + .48f * socket.Height(), 4.8f),
        "missing flame detached from its coal bed");
  const forge::FireSocket old_mouth{{1, 10.78f, 3}, true, true};
  Check(Near(old_mouth.Base().y, 10.78f) && Near(old_mouth.Height(), .88f),
        "legacy furnace socket moved");
  const auto map = exploration::ThirdChapterMap();
  streaming::ChunkManifest manifest;
  for (int i = 0; i < int(map->nodes.size()); ++i) {
    const auto& n = map->nodes[i];
    if (n.portal_group.empty()) continue;
    auto p = n.Anchor();
    p.x += 2.5f;
    manifest.portal_pads[i] = {p, 1.6f, n.portal_group};
  }
  const auto roam = act::StartValley(3, 0, map, exploration::TravelMode::kScenicRoam);
  const auto scenic = forge::Altars(*roam.exploration, manifest);
  Check(scenic.size() == 3, "V6 requires exactly three azure altars");
  for (const auto& a : scenic) {
    const auto& p = manifest.portal_pads.at(a.node);
    Check((a.node == 4 || a.node == 13 || a.node == 25) && a.live && p.group == "azure" &&
              Near(a.center.x, p.center.x) && Near(a.radius, p.radius) &&
              Near(a.color.z, NetworkColor(p.group).rgb.z),
          "altar must use authored pad and palette");
  }
  for (int seed = 1; seed <= 200; ++seed) {
    const auto campaign = act::StartValley(seed, 0, map);
    const auto& engine = *campaign.exploration;
    for (auto a : forge::Altars(engine, manifest)) {
      bool accessible = false;
      for (auto b : scenic) {
        const int edge = map->FindEdge(a.node, b.node);
        if (edge >= 0 && map->edges[edge].IsTeleport() && !engine.blocked()[edge])
          accessible = true;
      }
      Check(a.live == accessible, "sealed portal emitted light or live portal went dark");
      if (seed == 15 && a.node == 25)
        Check(a.live && engine.blocked_nodes()[4] && !engine.blocked_nodes()[13],
              "one remaining exit should light the vault");
    }
  }
  auto floor = [](float y, float z) {
    wartable::Triangle t{};
    t[0].p = {-6, y, z - 5};
    t[1].p = {6, y, z - 5};
    t[2].p = {0, y, z + 5};
    return t;
  };
  Batch old;
  old.material.texture = "spent_slag.png";
  old.tris = {floor(-7.05f, -7), floor(-1.45f, 32), floor(3, 0)};
  Batch pool;
  pool.material.texture = "molten_lava.png";
  pool.tris = {floor(-3.47f, -7)};
  std::vector<std::vector<Batch>> chunks{{old}, {pool}};
  Check(forge::LegacyBeds(chunks) == 1 && chunks[0][0].tris.size() == 2 &&
            Near(chunks[0][1].tris[0][0].p.y, -1.45f) && chunks[1].size() == 1 &&
            forge::LegacyBeds(chunks) == 0,
        "legacy bed duplicated waterline or touched cliffs");
  const auto tile = forge::CrustTile();
  size_t hot = 0, cold = 0;
  for (size_t i = 0; i < tile.size(); i += 4) {
    hot += tile[i] >= 199;
    cold += tile[i] < 95;
    Check(tile[i + 3] == 255, "fallback lava contains holes");
  }
  Check(tile.size() == 4 * forge::kTileSize * forge::kTileSize && hot > 1400 && cold > 24000 &&
            tile == forge::CrustTile(),
        "bad fallback crack tile");
  std::cout << "PASS 200 forge seeds, single-exit vault, sealed remote inlays, legacy beds, " << hot
            << " hot and " << cold << " cold texels\n";
}
void Shaders() {
  using namespace canyon_shaders;
  const auto verify = [](const char* name, const char* embedded) {
    std::ifstream in(name);
    Check(bool(in), name);
    const std::string text(std::istreambuf_iterator<char>(in), {});
    Check(!text.empty() && text == embedded, std::string("stale shader ") + name);
  };
  verify("winter.vert", winter_vert);
  verify("winter.frag", winter_frag);
  verify("market.vert", market_vert);
  verify("market.frag", market_frag);
  verify("lens.vert", lens_vert);
  verify("lens.frag", market_lens_frag);
  verify("canyon_lens.frag", lens_frag);
  verify("chapter_field.frag", chapter_field_frag);
  verify("forge_atmosphere.vert", atmosphere_vert);
  verify("forge_atmosphere.frag", atmosphere_frag);
  std::cout << "PASS 10 embedded shaders match source\n";
}
}  // namespace
int main(int argc, char** argv) {
  try {
    const std::string action = argc > 1 ? argv[1] : "";
    if (action == "manifest")
      Manifest();
    else if (action == "intents")
      IntentLayout();
    else if (action == "town")
      TownSurvey();
    else if (action == "ao") {
      ReceiverCoverage("town/receiver_ao");
      ReceiverCoverage("town/receiver_ao_original");
    } else if (action == "terrain")
      Terrain();
    else if (action == "view") {
      Lights();
      View();
    } else if (action == "forge")
      Forge();
    else if (action == "atmosphere")
      ForgeEnvironment();
    else if (action == "shaders")
      Shaders();
    else
      throw std::invalid_argument("unknown test");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
