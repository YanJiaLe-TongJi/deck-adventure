#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "scene/chapter1/Source/runtime/traversal_plan.h"

namespace {
using namespace market;
namespace ex = exploration;
using ex::EdgeTraversal;
using ex::TravelMode;

void Check(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

void Profiles() {
  using C = ChapterKind;
  std::istringstream config(
      "\xef\xbb\xbf"
      "D:/decks/../河谷镇\r\n\r\nD:/冰关\nD:/熔炉\r\n");
  const auto roots = PackageRoots(config);
  Check(roots.size() == 3 && roots[0].generic_u8string() == "D:/河谷镇" &&
            roots[1].filename().u8string() == "冰关" && roots[2].filename().u8string() == "熔炉",
        "Windows build tree paths retained CRLF or BOM");
  Check(ChapterFromName(L"TownWalk_北关") == C::kRiverTown &&
            ChapterFromName(L"GlacierWalk_TEST") == C::kGlacierCanyon &&
            ChapterFromName(L"fOrGeWalk_试玩") == C::kForgeDepths,
        "chapter names");
  for (int i : {1, 2, 3}) {
    auto p = Profile(ChapterArgument(std::to_wstring(i)));
    Check(int(p.kind) == i && p.Mode(true) == TravelMode::kCampaign, "combat selection");
    Check(p.Chunked() && p.Mode(false) == TravelMode::kScenicRoam && p.yaw == 0 &&
              p.near_plane == 2.5f && p.focus_distance == 34.f, "unified roam");
    if (i==1)
      Check(p.Map()==ex::TownV5ChapterMap() && !LegacyTownProfile().Chunked() &&
                LegacyTownProfile().Map()==ex::TownChapterMap() &&
                LegacyTownProfile().Mode(false)==TravelMode::kCampaign,"town profile isolation");
    Check(p.Map()->nodes.size() == (i == 3 ? 26 : 25), "map selection");
    Check((std::string(p.table_theme) == "molten_forge") == p.Forge(), "table theme");
  }
  travel::PortalTransition fade;
  Check(fade.Begin() && !fade.Begin() && !fade.Advance(.24f), "early portal commit");
  Check(fade.Advance(.01f) && fade.Cover() == 1 && fade.Arriving(), "covered cut");
  fade.Land({1, 2, 3});
  Check(!fade.Advance(.5f) && !fade.Active() && !fade.Begin(), "held key bounced");
  fade.StepAway({1.1f, 2, 3});
  Check(!fade.Begin(), "landing drift rearmed key");
  fade.Release();
  Check(fade.Begin() && fade.Advance(.5f) && fade.Cover() == 1, "large frame skipped cut");
  fade.Land({1, 2, 3});
  fade.Advance(.5f);
  fade.StepAway({1.31f, 2, 3});
  Check(fade.Begin(), "walking off pad should rearm after landing");
}

void Settle(act::Run& r) {
  if (r.screen == act::Screen::Fight) r.exploration->ResolveBattle(true);
  if (r.screen == act::Screen::Event) r.exploration->ResolveEvent();
  r.screen = act::Screen::Map;
}
act::Run AtNode(const ChapterProfile& profile, int id, TravelMode mode, int seed) {
  auto run = act::StartValley(seed, 0, profile.Map(), mode);
  const auto path = run.exploration->ShortestPath(run.exploration->current(), id);
  for (size_t i = 1; i < path.size(); ++i) {
    if (!act::Travel(run, path[i])) break;
    Settle(run);
  }
  return run;
}

void TestPackage(ChapterProfile profile) {
  const auto map = profile.Map();
  const auto rails = cart::Network::Load(".",*map);
  const auto loaded = streaming::LoadCanyonManifest(
      profile.Town() ? "chunks/chunks.json" : "chunks/chunks_manifest.json", *map);
  Check(loaded.external, "invalid package " + loaded.diagnostic);
  const auto& manifest = loaded.manifest;
  canyon_mesh::WalkSurface surface(*map);
  Check(surface.Load("nav"), "cannot load nav");
  for (int id = 0; id < int(map->nodes.size()); ++id) {
    const auto hero = surface.Anchor(id);
    for (float turn : {-30.f, 0.f, 30.f}) {
      const float yaw = (profile.yaw + turn) * .01745329252f;
      const wartable::Position right{std::cos(yaw), 0, -std::sin(yaw)};
      for (int enemies : {1, 2, 3}) {
        const auto where = " at " + std::to_string(id + 1) + ", yaw " +
                           std::to_string(profile.yaw + turn) + ", count " +
                           std::to_string(enemies);
        const auto line = surface.BattleLine(id, hero, right, enemies);
        for (size_t i = 0; i < line.size(); ++i) {
          const auto hit = surface.Bake().At(line[i]);
          Check(hit && hit->region == id && std::abs(hit->height - line[i].y) < .001f,
                "floating foe");
          const auto clear = [&](wartable::Position p) {
            auto d = wartable::Sub(line[i], p);
            return std::hypot(wartable::Dot(d, right),
                              (right.z * d.x - right.x * d.z) * .41f + d.y * .91f) > 1.18f;
          };
          Check(clear(hero), "foe on top of traveler" + where);
          for (size_t j = 0; j < i; ++j) Check(clear(line[j]), "stacked foes" + where);
        }
      }
    }
  }
  int roads = 0, cables = 0, portals = 0, carts = 0, failed = 0;
  size_t samples = 0, stairs = 0, grades = 0;
  std::string why;
  for (const auto& edge : map->edges) {
    for (const bool reverse : {false, true}) {
      if (reverse && edge.directed) continue;
      const int from = reverse ? edge.to : edge.from, to = reverse ? edge.from : edge.to;
      const auto label = std::to_string(from + 1) + "->" + std::to_string(to + 1);
      auto run = AtNode(profile, from, TravelMode::kScenicRoam, 1);
      const auto before = act::Fingerprint(run);
      auto feet = surface.Anchor(from);
      auto plan = travel::Prepare(run, surface, manifest, feet, to, why, &rails);
      Check(act::Fingerprint(run) == before, "preflight had side effects");
      if (!plan) {
        std::cerr << "preflight " << label << " " << why << '\n';
        ++failed;
        continue;
      }
      Check(plan->from == from && plan->to == to && plan->traversal == edge.traversal, label);
      auto cursor = feet;
      for (const auto& step : plan->steps) {
        const auto foot = surface.Bake().At(step);
        Check(foot && std::abs(foot->height - step.y) < .001f &&
                  wartable::PlanarDistance(cursor, step) <= surface.MaxStride() + .00002f,
              "unsupported arc sample " + label);
        cursor = step;
      }
      for (const auto& goal : plan->walk) {
        const auto hit = surface.Trace(from, edge.IsRoad() ? to : from, feet, goal);
        Check(hit && std::abs(hit->y - goal.y) <= .05f, "unsupported playback " + label);
        // Sample at a different cadence from Trace and include the interior
        // of each tread. At least one segment must deviate from a straight ramp.
        const int frames =
            std::max(3, int(std::ceil(wartable::PlanarDistance(feet, goal) / .037f)));
        for (int j = 1; j < frames; ++j) {
          const float t = float(j) / frames;
          const auto p = surface.Along(from, feet, goal, t);
          Check(bool(p), "playback left navigation " + label);
          const auto floor = surface.Bake().At(*p);
          Check(floor && std::abs(p->y - floor->height) < .001f, "stair support mismatch " + label);
          if (std::abs(p->y - feet.y - (goal.y - feet.y) * t) > .07f) ++stairs;
          if (std::abs(p->y-feet.y)>.005f) ++grades;
          ++samples;
        }
        feet = goal;
      }
      Check(wartable::PlanarDistance(cursor, feet) < .001f && std::abs(cursor.y - feet.y) < .001f,
            "route lost its landing " + label);
      switch (edge.traversal) {
        case EdgeTraversal::kRoad:
          ++roads;
          break;
        case EdgeTraversal::kZipline:
          Check(plan->cable.surveyed && !travel::Prepare(run, surface, manifest,
                                                         {feet.x, feet.y + 10, feet.z}, to, why),
                "cable wrong level");
          ++cables;
          break;
        case EdgeTraversal::kMinecart: {
          ++carts;
          const auto* line=rails.Find(from,to);
          Check(line && line->Within(from,feet) && line->Within(to,plan->landing) &&
                    !travel::Prepare(run,surface,manifest,feet,to,why) &&
                    canyon_mesh::WalkSurface::Road(*map,from,to).empty() &&
                    surface.Boundary(plan->edge,reverse).half_width==0,
                "cart dock, missing rail or synthetic road");
          bool paid=false;
          for (int seed=0;seed<200 && !paid;++seed) {
            auto campaign=AtNode(profile,from,TravelMode::kCampaign,seed);
            if (campaign.exploration->current()!=from || campaign.exploration->blocked_nodes()[to])
              continue;
            const int ap=campaign.exploration->remaining_ap();
            auto trip=travel::Prepare(campaign,surface,manifest,feet,to,why,&rails);
            Check(trip && travel::Commit(campaign,*trip) && !travel::Commit(campaign,*trip) &&
                      campaign.exploration->remaining_ap()==ap-1, "cart campaign AP");
            paid=true;
          }
          Check(paid,"no accessible cart found");
          break;
        }
        case EdgeTraversal::kTeleport: {
          ++portals;
          Check(canyon_mesh::WalkSurface::Road(*map, from, to).empty() &&
                    surface.Boundary(plan->edge, reverse).half_width == 0,
                "synthetic teleport road");
          Check(travel::Within(manifest.portal_pads.at(from), feet) &&
                    travel::Within(manifest.portal_pads.at(to), plan->landing) &&
                    !travel::Within(manifest.portal_pads.at(from), {feet.x, feet.y + 3, feet.z}),
                "pad or height mismatch");
          auto invalid = manifest;
          invalid.portal_pads[to].center.y += 3;
          Check(!travel::Prepare(run, surface, invalid, feet, to, why) &&
                    before == act::Fingerprint(run),
                "missing destination support spent AP");
          break;
        }
      }
      const auto ap = run.exploration->remaining_ap();
      Check(travel::Commit(run, *plan) && run.exploration->current() == to &&
                run.exploration->remaining_ap() == ap && !travel::Commit(run, *plan),
            "roam commit or stale replay " + label);
    }
  }
  std::cout << "Preflight and playback: roads=" << roads << " cables=" << cables
            << " cart directions=" << carts << " portal directions=" << portals << " supported samples=" << samples
            << " non-linear steps=" << stairs << " failed=" << failed << '\n';
  // V5 stores dense ~10cm samples. Unlike sparse stair chords, a single
  // such segment cannot contain a whole flight with a >7cm deviation.
  Check(samples > 10000 && (profile.Town() ? grades > 1000 : stairs > 0),
        "trivial playback coverage");
  Check(failed == 0 && roads == (profile.Town() ? 70 : 80) &&
            cables == (profile.kind == ChapterKind::kGlacierCanyon ? 2 : 0) &&
            portals == (profile.Forge() ? 4 : 0) && carts == (profile.Forge() ? 3 : 0),
        "physical path checks failed");
  auto r = act::StartValley(15, 0, map);
  const int start = r.exploration->current(), to = r.exploration->GetLegalMoves().front();
  auto foot = surface.Anchor(start);
  const auto old = act::Fingerprint(r);
  foot.y += 3;
  Check(!travel::Prepare(r, surface, manifest, foot, to, why) && old == act::Fingerprint(r) &&
            !why.empty(),
        "bad physical path changed campaign");
  auto plan = travel::Prepare(r, surface, manifest, surface.Anchor(start), to, why);
  Check(plan && act::Fingerprint(r) == old, "failed read-only physical check");
  const auto ap = r.exploration->remaining_ap();
  Check(travel::Commit(r, *plan) && r.exploration->remaining_ap() == ap - 1 &&
            !travel::Commit(r, *plan),
        "AP not charged exactly once");

  if (!profile.Forge()) return;
  Check(manifest.portal_pads.size() == 3, "forge pad count");
  bool single = false, both = false;
  for (int seed = 1; seed <= 200 && !(single && both); ++seed) {
    auto vault = AtNode(profile, 25, TravelMode::kCampaign, seed);
    if (vault.exploration->current() != 25) continue;
    const auto choices = travel::Exits(*vault.exploration);
    single |= choices.size() == 1;
    both |= choices == std::vector<int>{4, 13};
    for (int exit : {4, 13}) {
      auto copy = vault;
      auto go = travel::Prepare(copy, surface, manifest, surface.Anchor(25), exit, why);
      if (copy.exploration->blocked_nodes()[exit]) {
        Check(!go && act::Fingerprint(copy) == act::Fingerprint(vault),
              "sealed altar was traversable");
      } else {
        const int before = copy.exploration->remaining_ap();
        Check(go && travel::Commit(copy, *go) && copy.exploration->current() == exit &&
                  copy.exploration->remaining_ap() == before - 1,
              "vault campaign AP");
      }
    }
  }
  Check(single && both, "vault single and dual exits not exercised");
}
}  // namespace

int main(int argc, char** argv) {
  try {
    Profiles();
    if (argc == 2)
      TestPackage(Profile(std::string(argv[1]) == "town" ? ChapterKind::kRiverTown :
                          std::string(argv[1]) == "forge" ? ChapterKind::kForgeDepths
                                                          : ChapterKind::kGlacierCanyon));
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
