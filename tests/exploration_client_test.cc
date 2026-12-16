#include <iostream>
#include <set>

#include "chapter/model.h"
#include "chapter/valley.h"
#include "scene/chapter1/Source/runtime/canyon_obj.h"
#include "scene/chapter1/Source/runtime/canyon_walk_motion.h"
#include "scene/chapter1/Source/runtime/canyon_walk_surface.h"
#include "scene/chapter1/Source/runtime/chunk_streamer.h"
#include "scene/chapter1/Source/runtime/wartable_manifest.h"
#include "scene/chapter1/Source/runtime/wartable_routes.h"

namespace {
namespace ex = exploration;
using namespace market;

void Require(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}

void Movement() {
  for (float dt : {1.f / 144, 1.f / 60, .1f}) {
    const float normal = motion::WalkBudget(2.65f, dt, false);
    const float sprint = motion::WalkBudget(2.65f, dt, true);
    Require(sprint == normal * 2 && motion::WalkBudget(2.65f, dt, false) == normal,
            "Walk speed is not exactly 2x then 1x");
  }
  Require(motion::StrideScale(true) == 1.7f && motion::StrideScale(false) == 1.f,
          "Sprint cadence does not scale independently");
  const wartable::Position a{-1, .02f, -.6f}, b{1, .02f, .6f};
  const auto mid = motion::HopProgress(.175f);
  const auto walk = wartable::TravelerRoute(a, b, mid, false);
  const auto zip = wartable::TravelerRoute(a, b, mid, true, {{-.8f, .22f, -.4f}, {.8f, .16f, .4f}});
  Require(std::abs(mid - .5f) < 1e-5f && zip.y > walk.y &&
              wartable::TravelerRoute(a, b, 0, true).x == a.x &&
              wartable::TravelerRoute(a, b, motion::HopProgress(.35f), true).x == b.x,
          "Traveler did not take off, follow cable height and land in .35s");
  Require(wartable::IsGlacier(ex::SecondChapterMap()->id) &&
              !wartable::IsGlacier(ex::TownChapterMap()->id), "Weather must stay chapter-local");
}

void Ground() {
  canyon_mesh::WalkSurface ground(std::vector<wartable::Position>{{0, 0, 0}});
  ground.MarkAuthored(0);
  const auto add = [&](wartable::Position a, wartable::Position b, wartable::Position c) {
    ground.Add({wartable::Corner{a}, wartable::Corner{b}, wartable::Corner{c}});
  };
  add({-2, 0, -1}, {-2, 0, 1}, {2, .18f, -1});
  add({2, .18f, -1}, {-2, 0, 1}, {2, .18f, 1});
  add({.7f, 0, -1}, {.7f, 0, 1}, {.7f, 2, -1});
  add({.7f, 2, -1}, {.7f, 0, 1}, {.7f, 2, 1});
  const auto p = ground.Step(0, {0, 0, 0}, {.25f, 99, 0});
  Require(p && p->foot.y > .09f && p->foot.y < .13f, "Local height was not sampled from the slope");
  Require(!ground.Step(0, p->foot, {.60f, 0, 0}), "Actor radius passed through an authored wall");
  Require(!ground.Step(0, p->foot, {.25f, 0, 1.22f}), "Unsupported ledge allowed");
}

void ContinuousGround() {
  const auto config=ex::SecondChapterMap();
  canyon_mesh::WalkSurface corridors(*config);
  for (const auto& edge : config->edges) {
    if (edge.IsCable()) continue;
    for (const int first : {edge.from,edge.to}) {
      const int last=first==edge.from ? edge.to : edge.from;
      const auto path=canyon_mesh::WalkSurface::Road(*config,first,last);
      auto foot=path.front();
      bool crossed=false;
      for (size_t k=1;k<path.size();++k) {
        const auto a=path[k-1],b=path[k];
        const int n=std::max(1,int(std::ceil(wartable::PlanarDistance(a,b)/.05f)));
        for (int i=1;i<=n;++i) {
          const float t=float(i)/n;
          const auto step=corridors.Step(crossed ? last : first,foot,{a.x+t*(b.x-a.x),0,a.z+t*(b.z-a.z)});
          if (!step)
            throw std::runtime_error("Fallback road " + config->nodes[first].key + " -> " +
                config->nodes[last].key + " blocked at segment " + std::to_string(k) +
                " xy " + std::to_string(foot.x) + "," + std::to_string(foot.z) +
                " y " + std::to_string(foot.y) + " next survey y " + std::to_string(a.y+t*(b.y-a.y)));
          foot=step->foot;
          if (step->region==last) crossed=true;
        }
      }
      Require(crossed && wartable::PlanarDistance(foot,path.back())<.02f &&
                  std::abs(foot.y-path.back().y)<.02f,
              "Fallback road never reached its new district and surveyed height");
    }
  }
  auto run=act::StartValley(3,0,config);
  auto& rules=*run.exploration;
  const int start=rules.current(), next=rules.GetLegalMoves().front(), ap=rules.remaining_ap();
  const auto folder=std::filesystem::current_path()/"canyon-nav-test-fixture";
  std::filesystem::create_directories(folder);
  const auto bake=[&](bool raw_region, float height_step=.25f) {
    constexpr uint32_t w=65,h=7;
    const auto header=[&](std::ostream& out,float stride) {
      const uint32_t dims[]={w,h};
      const float grid[]={-1.f,-.75f,stride};
      out.write(reinterpret_cast<const char*>(dims),sizeof(dims));
      out.write(reinterpret_cast<const char*>(grid),sizeof(grid));
    };
    std::ofstream walk(folder/"walk.bin",std::ios::binary), height(folder/"height.bin",std::ios::binary),
        region(folder/"region.bin",std::ios::binary);
    header(walk,.25f); header(height,height_step);
    if (!raw_region) header(region,.25f);
    for (uint32_t j=0;j<h;++j) for (uint32_t i=0;i<w;++i) {
      const bool open=i>=1 && i<w-1 && j>=2 && j<=4 && !(i==23 && j==4);
      walk.put(char(open));
      const float y=i*.043f;
      height.write(reinterpret_cast<const char*>(&y),sizeof(y));
      region.put(char(!open || i==26 ? 0 : i<26 ? start+1 : next+1));
    }
  };
  bake(false,.5f);
  Require(!corridors.Load(folder),"Mismatched nav headers were accepted");
  bake(false);
  Require(corridors.Load(folder),"Three-file nav failed to load");
  const auto between=corridors.Bake().At({.125f,0,0});
  const auto pre=corridors.Bake().At({4.5f-.001f,0,0});
  const auto post=corridors.Bake().At({4.5f+.001f,0,0});
  Require(between && std::abs(between->height-.1935f)<.0001f && pre && post &&
              std::abs(pre->height-post->height)<.001f,
          "Bilinear bake sampling still snaps at a raster seam");
  wartable::Position p{0,.172f,0};
  float max_gap=0;
  for (int i=1;i<=184;++i) {
    const auto step=corridors.Step(rules.current(),p,{i*.05f,0,0});
    Require(step.has_value(),"Free movement stopped before the end of the corridor");
    if (step->region>=0 && step->region!=rules.current()) {
      Require(act::Travel(run,step->region),"Spatial seam failed to commit normal action");
      Require(rules.current()==next && rules.remaining_ap()==ap-1 &&
                  rules.visibility()[next]==ex::VisibilityState::kVisited,
              "Spatial seam did not update AP and fog");
    }
    max_gap=std::max(max_gap,std::abs(step->foot.y-p.y));
    p=step->foot;
  }
  Require(p.x>9.f && p.y>1.5f && max_gap<.05f && rules.remaining_ap()==ap-1,
          "Raster height / one continuous seamless crossing failed");
  Require(!corridors.Step(next,p,{p.x,0,.6f}),"Cliff outside mask was traversable");
  Require(!corridors.Step(start,{4.68f,.946f,-.23f},{4.72f,0,-.26f}),
          "Obstacle cell was traversable");
  bake(true);
  Require(corridors.Load(folder),"Headerless Chapter 1 region format was rejected");
  {
    constexpr uint32_t n=24;
    const uint32_t dims[]={n,n};
    const float grid[]={0,0,.09f};
    std::ofstream walk(folder/"walk.bin",std::ios::binary), height(folder/"height.bin",std::ios::binary),
        region(folder/"region.bin",std::ios::binary);
    for (auto* out : {&walk,&height,&region}) {
      out->write(reinterpret_cast<const char*>(dims),sizeof(dims));
      out->write(reinterpret_cast<const char*>(grid),sizeof(grid));
    }
    for (uint32_t j=0;j<n;++j) for (uint32_t i=0;i<n;++i) {
      const bool cliff=i==0 && j==1;
      const bool open=cliff || j==i || j+1==i;
      walk.put(char(open));
      const float y=cliff ? 3.f : .18f*i;
      height.write(reinterpret_cast<const char*>(&y),sizeof(y));
      region.put(char(cliff ? 2 : open ? 1 : 0));
    }
  }
  canyon_mesh::WalkSurface stairs(std::vector<wartable::Position>{{0,0,0},{0,3,-.09f}});
  Require(stairs.Load(folder),"Synthetic diagonal staircase did not load");
  const auto base=stairs.Bake().At({0,0,-.044f}), cliff=stairs.Bake().At({0,0,-.046f});
  Require(base && cliff && base->region==0 && base->height==0 &&
          cliff->region==1 && cliff->height==3.f && !stairs.Bake().At({0,0,-.18f}),
          "Height interpolation crossed a cliff, walk mask, or exact region boundary");
  const char* reason=nullptr;
  const auto feet=stairs.Bake().At({.307f,0,-.307f});
  Require(feet && !stairs.Step(0,{.307f,feet->height,-.307f},{.329f,0,-.329f},&reason) &&
              reason && std::string_view(reason)=="raster corner","Test must exercise a single raster corner");
  auto cursor=wartable::Position{.307f,feet->height,-.307f};
  ex::Vec3 tangent;
  const float rise_from=cursor.y;
  for (float sign : {1.f,-1.f}) {
    for (int i=0;i<60;++i) {
      Require(canyon_motion::Steer({sign*.018f,0,-sign*.018f},tangent,[&](ex::Vec3 d) {
        const auto next=stairs.Step(0,cursor,{cursor.x+d.x,0,cursor.z+d.z});
        if (!next) return false;
        Require(std::abs(next->foot.y-cursor.y)<.12f,"Steered stairs snapped in height");
        cursor=next->foot;
        return true;
      }),"Angled stair steering stalled");
    }
    Require(sign>0 ? cursor.y>rise_from+1.f : cursor.y<rise_from+.3f,
            "Stair steering did not preserve uphill/downhill progress");
  }
  canyon_motion::Footwork gait;
  gait.Reset(4.f);
  for (int i=0;i<12;++i) gait.Walk({.03f,.014f,0},.016f);
  Require(gait.Cadence()==.86f && gait.Lift(1)>.035f && gait.Lean(1)>3.f,
          "Uphill footwork was not activated");
  gait.Track(4.45f,.016f);
  Require(gait.visual_y>=4.21f && gait.visual_y<4.45f,"Visual height was not damped and bounded");
  for (int i=0;i<12;++i) gait.Walk({.03f,-.014f,0},.016f);
  Require(gait.Cadence()==1.08f && gait.Lift(1)<-.018f && gait.Lean(1)<-2.f,
          "Downhill footwork was not activated");
  gait.Stop(.06f);
  Require(gait.grade<0 && gait.Lift(1)<0,"Stopping should ease the gait out");
  gait.Stop(.06f);
  Require(gait.Cadence()==1.f && gait.grade==0 && gait.Lift(1)==0 && gait.Lean(1)==0,
          "Stopped footwork did not return to the original stance");
  std::filesystem::remove(folder/"walk.bin");
  std::filesystem::remove(folder/"height.bin");
  std::filesystem::remove(folder/"region.bin");
  std::filesystem::remove(folder);
}

void Travel() {
  const auto config = ex::SecondChapterMap();
  for (const auto& edge : config->edges) {
    if (!edge.IsCable()) continue;
    bool exercised = false;
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
      auto run = act::StartValley(seed, 0, config);
      auto& map = *run.exploration;
      const auto path = map.ShortestPath(map.current(), edge.from);
      if (path.empty() || map.blocked()[config->FindEdge(edge.from, edge.to)] ||
          std::find(path.begin(), path.end(), config->boss) != path.end()) continue;
      const auto settle = [&] {
        if (map.phase() == ex::Phase::kBattle) map.ResolveBattle(true);
        if (map.phase() == ex::Phase::kEvent) map.ResolveEvent();
        run.screen = act::Screen::Map;
      };
      for (size_t i = 1; i < path.size(); ++i) {
        Require(act::Travel(run, path[i]), "Unable to reach launch via real move commit");
        settle();
      }
      const int ap = map.remaining_ap();
      Require(ap > 0 && act::Travel(run, edge.to), "Fast cable did not use real move commit");
      streaming::ChunkStreamer streamer(streaming::CanyonFallback(*config), *config);
      streamer.UpdateForLocation(edge.to);
      Require(map.current() == edge.to && map.remaining_ap() == ap - 1 &&
                  map.visibility()[edge.to] == ex::VisibilityState::kVisited &&
                  streamer.State(streamer.ChunkFor(edge.to)) == streaming::ChunkState::kLoadedVisible,
              "Move did not commit location, AP, vision and destination residency");
      settle();
      Require(!act::Travel(run, edge.from) && map.current() == edge.to &&
                  map.remaining_ap() == ap - 1, "Reverse cable changed game state");
      exercised = true;
      break;
    }
    Require(exercised, "No seed exercised a directed cable");
  }
}

void ScenicRoam() {
  const auto config = ex::SecondChapterMap();
  auto run = act::StartValley(3, 0, config, ex::TravelMode::kScenicRoam);
  auto& map = *run.exploration;
  Require(map.selected_zones().empty() && map.blocked_boundary_portals().empty() &&
              std::none_of(map.blocked().begin(), map.blocked().end(), [](bool b) { return b; }) &&
              std::none_of(map.blocked_nodes().begin(), map.blocked_nodes().end(), [](bool b) { return b; }),
          "Scenic roam generated a blockade");
  Require(std::none_of(map.visibility().begin(), map.visibility().end(), [](auto v) {
            return v == ex::VisibilityState::kUnseen;
          }), "Scenic roam hid part of the map");
  const int ap = map.remaining_ap(), hp = run.player.hp;
  const auto step = [&](int to) {
    const int from = map.current();
    Require(act::Travel(run, to) && map.current() == to && run.screen == act::Screen::Map &&
                map.phase() == ex::Phase::kExploring && !map.battle() && !run.encounter &&
                map.remaining_ap() == ap && map.overtime_steps() == 0 && run.player.hp == hp,
            "Scenic travel changed AP, HP or entered an encounter");
    const auto events = map.TakeEvents();
    const auto* move = events.size() == 1 ? std::get_if<ex::PlayerMovedEvent>(&events.front()) : nullptr;
    Require(move && move->from == from && move->to == to &&
                move->traversal == config->edges.at(config->FindEdge(from, to)).traversal,
            "Scenic travel must emit only its original traversal event");
  };
  for (const auto& edge : config->edges) {
    const auto path = map.ShortestPath(map.current(), edge.from);
    Require(!path.empty(), "Scenic route inaccessible");
    for (size_t i = 1; i < path.size(); ++i) step(path[i]);
    step(edge.to);
    if (edge.directed) {
      Require(!act::Travel(run, edge.from), "Scenic mode permits reverse zipline travel");
    } else {
      step(edge.from);
    }
  }
  Require(std::all_of(map.visibility().begin(), map.visibility().end(), [](auto v) {
            return v == ex::VisibilityState::kVisited;
          }) && map.visibility().size() == 25 && run.path.size() > static_cast<size_t>(ap + 3),
          "Scenic tour did not visit all 25 nodes past the campaign's AP limit");
}

void ExportedAssets() {
  const auto& map = *ex::SecondChapterMap();
  const auto loaded = streaming::LoadCanyonManifest("chunks/chunks_manifest.json", map);
  Require(loaded.external && loaded.manifest.chunks.size() == 5, "Export schema rejected");
  const auto inspect = [](const streaming::ChunkAsset& asset, std::set<std::string>& textures) {
    const auto mesh = canyon_mesh::Read(canyon_mesh::fs::u8path("chunks/" + asset.mesh));
    size_t triangles = 0;
    for (const auto& batch : mesh) {
      triangles += batch.tris.size();
      const auto& t = batch.material.texture;
      if (!t.empty() && !batch.tris.empty()) {
        textures.insert(t);
        Require(canyon_mesh::fs::is_regular_file(canyon_mesh::fs::u8path("textures/" + t)),
                "Missing OBJ material texture");
      }
      if (t.find("pine_card") == 0)
        Require(batch.material.alpha == canyon_mesh::Alpha::Cutout, "Pine is not alpha cutout");
      if (t.find("mist") != t.npos)
        Require(batch.material.alpha == canyon_mesh::Alpha::Mist, "Mist is not in transparent pass");
    }
    Require(triangles == asset.triangles, "Actual OBJ face count differs from export");
    return triangles;
  };
  std::set<std::string> textures;
  size_t count = 0;
  for (const auto& chunk : loaded.manifest.chunks) count += inspect(chunk.asset, textures);
  Require(count>100000 && inspect(loaded.manifest.backdrop_cards,textures)>0,
          "Missing the near-field chunks or their independently loaded backdrop");
  for (const char* key : {"pine_card0.png","snow_drift.png","window_glow.png","glacier_water.png",
                          "frozen_falls.png","ch2_valley_horizon.png"})
    Require(textures.count(key)==1,"A core canyon material is missing");
  Require(canyon_mesh::fs::is_regular_file("textures/pine_foliage.png"),"Missing shared foliage swatch");
}

void ExportedNavSurvey(bool baked = false) {
  const auto& map=*ex::SecondChapterMap();
  const auto assets=streaming::LoadCanyonManifest("chunks/chunks_manifest.json",map);
  Require(assets.external,"No canyon assets for collision audit");
  canyon_mesh::WalkSurface nav(map);
  if (baked) Require(nav.Load("nav"), "Exported navigation failed to load");
  if (!baked) for (const auto& chunk : assets.manifest.chunks) {
    const auto batches=canyon_mesh::Read(canyon_mesh::fs::u8path("chunks/"+chunk.asset.mesh));
    for (const auto& b : batches)
      if (b.material.alpha==canyon_mesh::Alpha::Opaque && b.material.texture!="glacier_water.png")
        for (const auto& t : b.tris) nav.Add(t);
    for (int node : chunk.nodes) nav.MarkAuthored(node);
  }
  size_t tested=0, complete=0, steered=0;
  for (const auto& edge : map.edges) {
    if (edge.IsCable()) continue;
    for (int first : {edge.from,edge.to}) {
      ++tested;
      const int last=first==edge.from ? edge.to : edge.from;
      const auto path=canyon_mesh::WalkSurface::Road(map,first,last);
      auto p=nav.Anchor(first);
      int node=first;
      bool clear=true;
      for (size_t k=1;k<path.size() && clear;++k) {
        const auto a=path[k-1], b=path[k];
        const int count=std::max(1,int(std::ceil(wartable::PlanarDistance(a,b)/.05f)));
        for (int i=1;i<=count;++i) {
          const float t=float(i)/count;
          const wartable::Position q{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
          const char* reason="";
          const auto next=nav.Step(node,p,q,&reason);
          if (!next) {
            clear=false;
            std::cout<<map.nodes[first].key<<" -> "<<map.nodes[last].key<<" | "<<p.x<<","<<p.y<<","<<p.z
                     <<" | centreline at "<<q.x<<","<<q.y<<","<<q.z<<" | "<<reason<<"\n";
            break;
          }
          p=next->foot;
          if (next->region==last) node=last;
        }
      }
      if (clear && node==last) ++complete;
      else if (!nav.Path(first,last,nav.Anchor(first),nav.Anchor(last)).empty()) ++steered;
      else std::cout<<"No collision-safe steering path "<<map.nodes[first].key<<" -> "<<map.nodes[last].key<<"\n";
    }
  }
  std::cout<<"Survey centre lines: "<<complete<<"/"<<tested<<"; additional paths around props: "<<steered<<"\n";
  Require(tested==80 && complete+steered==tested,
          "An authored canyon road has no collision-safe route in at least one direction");
}
}  // namespace

int main(int argc, char** argv) try {
  if (argc == 2 && std::string_view(argv[1]) == "--export") {
    ExportedAssets();
  } else if (argc == 2 && std::string_view(argv[1]) == "--nav") {
    ContinuousGround();
  } else if (argc == 2 && std::string_view(argv[1]) == "--export-nav-audit") {
    ExportedNavSurvey();
  } else if (argc == 2 && std::string_view(argv[1]) == "--baked-nav-audit") {
    ExportedNavSurvey(true);
  } else {
    Movement();
    Ground();
    Travel();
    ScenicRoam();
  }
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
