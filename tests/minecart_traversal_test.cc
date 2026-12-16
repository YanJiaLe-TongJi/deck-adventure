#include "scene/chapter1/Source/runtime/minecart_traversal.h"
#include "scene/chapter1/Source/runtime/wartable_routes.h"

#include <iostream>
#include <iterator>

namespace {
using namespace market::cart;
constexpr char kFixture[] = R"({
 "version":1,"coordinate_space":"cocos","lines":[
   {"id":"powered_08_19","from_node":"steam_boiler_hub","to_node":"siege_cannon_foundry",
    "directed":false,"kind":"powered_two_way","cart_mesh":"anim/minecart_powered_08_19.obj",
    "travel_seconds":3.4,"board_radius_m":4.2,"rider_offset_local":[0,0.55,0],
    "dock_from_cocos":[0,4,0],"dock_to_cocos":[13,3,7],
    "rail_points_cocos":[[0,4,0],[1,4,0],[2,4,0],[5,9,1],[8,11,2],[11,3,5],[12,3,6],[13,3,7]]},
   {"id":"gravity_11_22","from_node":"golem_assembly_bay","to_node":"rune_charging_bay",
    "directed":true,"kind":"gravity_one_way","cart_mesh":"anim/minecart_gravity_11_22.obj",
    "travel_seconds":2.9,"board_radius_m":4.2,"rider_offset_local":[0,0.52,0],
    "dock_from_cocos":[1,20,3],"dock_to_cocos":[9,2,27],
    "rail_points_cocos":[[1,20,3],[1,20,4],[1,20,5],[3,16,12],[7,6,18],[9,2,25],[9,2,26],[9,2,27]]}
 ]})";

void Check(bool ok, const char* why) {
  if (!ok) throw std::runtime_error(why);
}

template <class F>
void Reject(F attempt) {
  try {
    attempt();
  } catch (const std::invalid_argument&) {
    return;
  }
  throw std::runtime_error("Accepted invalid minecart travel or data");
}

void CheckRide(const Line& line, int source) {
  const auto start = line.Dock(source), end = line.Dock(line.Other(source));
  const auto sample = [&](float t) {
    return line.Sample(source, Line::kStep + t * line.seconds, start, end);
  };
  const auto before = line.Sample(source, 0, start, end);
  const auto after = line.Sample(source, line.Duration(), start, end);
  Check(Distance(before.foot, start) < .0001f && Distance(after.foot, end) < .0001f &&
            Distance(sample(0).origin, start) < .0001f && Distance(sample(1).origin, end) < .0001f,
        "Boarding or landing missed the authored dock");
  Check(Distance(sample(0).foot, start) > .5f && Distance(sample(1).foot, end) > .5f,
        "Hero did not climb into the car");
  Check(line.Within(source, Offset(start, {1, 0, 0}, 4.19f)) &&
            !line.Within(source, Offset(start, {1, 0, 0}, 4.21f)) &&
            !line.Within(source, Offset(start, {0, 1, 0}, 6.f)),
        "Boarding volume");
  // Resolve the short easing spans on each side of a rack joint, so the
  // straight-line difference measures arc speed even on the steepest bends.
  constexpr int n = 7200;
  auto last = sample(0);
  double metres = 0;
  for (int i = 1; i <= n; ++i) {
    const auto f = sample(float(i) / n);
    Check(std::abs(Dot(f.right, f.up)) < .00001f &&
              Dot(Cross(f.right, f.up), f.forward) > .99999f &&
              Dot(last.forward, f.forward) > .99f &&
              Dot(f.tangent, Sub(f.origin, last.origin)) > -1e-5f,
          "Flipped chassis or invalid travel tangent");
    Check(Distance(f.foot, f.Local(line.rider)) < .0001f, "Rider slipped off the deck");
    const float stride = Distance(f.origin, last.origin);
    if (line.directed) {
      Check(f.origin.y <= last.origin.y + .00001f, "Uphill gravity segment");
    } else {
      Check(std::abs(stride - line.Length() / n) < .00015f, "Motor changed speed on a slope");
      const auto reverse = line.Sample(line.Other(source),
                                       Line::kStep + (1 - float(i) / n) * line.seconds, end, start);
      Check(Distance(f.origin, reverse.origin) < .0001f &&
                Dot(f.tangent, reverse.tangent) < -.999f && Dot(f.forward, reverse.forward) > .999f,
            "Return ride diverged or spun around");
    }
    last = f;
    metres += stride;
  }
  Check(std::abs(metres - line.Length()) < .005f, "Incorrect integrated arc length");
  if (line.directed)
    Check(sample(.75f).speed > sample(.15f).speed && sample(.99f).speed < sample(.75f).speed &&
              sample(.99f).brake > .9f && sample(1).speed == 0,
          "Gravity acceleration or hydraulic brake");
}

void CheckNetwork(const Network& network, float motor_seconds, float drop_seconds) {
  const auto* motor = network.Find(7, 18);
  const auto* drop = network.Find(10, 21);
  Check(motor && drop && network.Find(18, 7) == motor && !network.Find(21, 10) &&
            network.At(21) == drop && !network.Find(7, 21) && !network.At(25),
        "Expected motor 08 <-> 19 and gravity 11 -> 22 only");
  Check(motor->seconds == motor_seconds && drop->seconds == drop_seconds && motor->radius == 4.2f &&
            drop->radius == 4.2f,
        "Unexpected ride duration or radius");
  CheckRide(*motor, motor->from);
  CheckRide(*motor, motor->to);
  CheckRide(*drop, drop->from);
  Reject([&] { drop->Sample(drop->to, .5f, {}, {}); });
  std::cout << "PASS motor " << motor->Length() << " m, gravity " << drop->Length()
            << " m, boarding, return, slope speed and braking\n";
}

// Check every exported segment as well as the interpolated chassis. Sampling
// only the car can miss a short, steep joint between two gentle tangents.
struct PitchRange {
  double low = 90, high = -90;
  void Include(Vec3 dir) {
    const double pitch = std::atan2(dir.y, std::hypot(dir.x, dir.z)) * 180. / std::acos(-1.);
    low = std::min(low, pitch);
    high = std::max(high, pitch);
  }
  bool Gentle(bool gravity) const {
    return gravity ? low >= -26 && high <= 0 : low >= -20 && high <= 20;
  }
};

void CheckTableGuides(const fs::path& assets, const Network& network) {
  namespace table = market::wartable;
  std::ifstream file(assets / "wartable/wartable_manifest.json", std::ios::binary);
  const std::string data(std::istreambuf_iterator<char>(file), {});
  rapidjson::Document doc;
  doc.Parse(data.data(), data.size());
  const auto guides = table::ReadRailGuides(doc);
  Check(guides.size() == 2 && doc.HasMember("nodes"), "V7 table rail guides");
  const auto pins = table::ReadLandmarks(doc["nodes"]);
  const auto map = exploration::ThirdChapterMap();
  std::vector<table::NodePick> nodes(map->nodes.size());
  for (size_t i = 0; i < nodes.size(); ++i)
    nodes[i].pin = pins.at(map->nodes[i].key).position.value();
  for (const auto& line : network.Lines()) {
    table::Route route{line.from, line.to, true, false, false, 0, {}, true, line.directed};
    const auto ink = table::RouteLines({route}, nodes, {}, guides).front();
    Check(ink.printed_rail && ink.curve.size() == (line.directed ? 89 : 104) &&
              ink.cable.size() == 2 * (ink.curve.size() - 1) && ink.arrows.empty(),
          "V7 highlights must follow the printed rails");
    const auto a = nodes.at(line.from).pin, b = nodes.at(line.to).pin;
    Check(std::abs(table::PlanarDistance(a, ink.curve.front()) - .2f) < .001f &&
              std::abs(table::PlanarDistance(b, ink.curve.back()) - .2f) < .001f,
          "Scroll raster or endpoint trim mismatch");
    const auto i = ink.curve.size() / 2;
    const auto pawn = table::PortalTraveler(a, b, float(i) / (ink.curve.size() - 1), ink.curve);
    Check(table::PlanarDistance(pawn, ink.curve[i]) < .0001f, "Table pawn left printed rails");
    const auto legacy = table::RouteLines({route}, nodes).front();
    Check(!legacy.printed_rail && !legacy.cable.empty(), "Missing legacy table fallback");
  }
  doc["map"]["raster_size"][0].SetInt(0);
  Check(table::ReadRailGuides(doc).empty(), "Accepted zero-width scroll");
  std::cout << "PASS V7 printed rails, highlights, pawn and legacy fallback\n";
}

void CheckGuideContact(const fs::path& assets, const Network& network) {
  std::ifstream file(assets / "anim/minecart_lines.json", std::ios::binary);
  const std::string data(std::istreambuf_iterator<char>(file), {});
  rapidjson::Document doc;
  doc.Parse(data.data(), data.size());
  const auto& lines = doc["lines"];
  for (size_t j = 0; j < network.Lines().size(); ++j) {
    const auto& line = network.Lines()[j];
    Check(line.id == (line.directed ? "gravity_11_22" : "powered_08_19"), "V7 rail ID");
    Check(std::abs(line.Length() - (line.directed ? 58.07f : 84.59f)) < .02f, "V7 arc length");
    PitchRange rail, chassis;
    std::vector<Vec3> guide;
    for (const auto& p : lines[unsigned(j)]["rail_points_cocos"].GetArray())
      guide.push_back(market::streaming::detail::Point(p));
    for (size_t k = 1; k < guide.size(); ++k) rail.Include(Sub(guide[k], guide[k - 1]));
    Check(rail.Gentle(line.directed), "V7 rail pitch outside limits");
    float worst = 0;
    for (int i = 0; i <= 4800; ++i) {
      const auto frame = line.Sample(line.from, Line::kStep + line.seconds * (i / 4800.f), {}, {});
      chassis.Include(frame.forward);
      const auto p = frame.origin;
      float nearest = line.Length();
      for (size_t k = 1; k < guide.size(); ++k) {
        const auto a = guide[k - 1], axis = Sub(guide[k], a);
        const float u = std::clamp(Dot(Sub(p, a), axis) / Dot(axis, axis), 0.f, 1.f);
        nearest = std::min(nearest, Distance(p, Offset(a, axis, u)));
      }
      worst = std::max(worst, nearest);
    }
    Check(chassis.Gentle(line.directed), "V7 chassis pitch outside limits");
    Check(worst < .005f, "Vehicle left the surveyed wheel guide");
    std::cout << "PASS " << line.id << " " << line.seconds << " s, rail pitch " << rail.low << ".."
              << rail.high << " deg, chassis " << chassis.low << ".." << chassis.high
              << " deg, maximum guide error " << worst * 1000 << " mm\n";
  }
}
}  // namespace

int main(int argc, char** argv) try {
  const auto config = exploration::ThirdChapterMap();
  CheckNetwork(Network::Parse(kFixture, *config), 3.4f, 2.9f);
  const auto invalid = [&](std::string match, std::string bad) {
    std::string edited(kFixture);
    edited.replace(edited.find(match), match.size(), bad);
    Reject([&] { Network::Parse(edited, *config); });
  };
  invalid("directed\":true", "directed\":false");
  invalid("anim/minecart", "../minecart");
  invalid("gravity_one_way", "powered_two_way");
  invalid("3.4", "0");
  invalid("[3,16,12]", "[3,21,12]");
  invalid("[9,2,27]", "[9,2,28]");
  invalid("[9,2,26]", "[9,2,25]");
  if (argc == 2) {
    const auto assets = fs::path(argv[1]);
    const auto network = Network::Load(assets, *config);
    CheckNetwork(network, 4.39f, 3.61f);
    CheckGuideContact(assets, network);
    CheckTableGuides(assets, network);
    for (const auto& line : network.Lines()) {
      Check(fs::is_regular_file(assets / line.mesh), "Missing minecart OBJ");
    }
  }
  return 0;
} catch (const std::exception& e) {
  std::cerr << "Minecart test failed: " << e.what() << '\n';
  return 1;
}
