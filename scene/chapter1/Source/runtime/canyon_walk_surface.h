#pragma once

#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <queue>

#include "wartable_obj.h"

namespace market::canyon_mesh {
namespace fs = std::filesystem;
using wartable::Position;
struct SurveyRoad { int from,to; float width; std::vector<Position> points; };
struct SurveyParcel { int node; std::vector<Position> ring; };
#include "canyon_survey.inc"

// Town bake coordinates are (east, north), whereas the OBJ is Y-up with -Z north.
// Cells are centred on the coordinates in the little-endian <2i3f> header.
class WalkBake {
 public:
  struct Cell { float height; int region; };
  bool Load(const fs::path& dir, size_t nodes) {
    const auto read = [&](const char* name) {
      std::ifstream in(dir / name, std::ios::binary | std::ios::ate);
      if (!in || in.tellg() < 0 || in.tellg() > 64 * 1024 * 1024) return std::vector<uint8_t>{};
      std::vector<uint8_t> bytes(static_cast<size_t>(in.tellg()));
      in.seekg(0);
      if (!in.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) bytes.clear();
      return bytes;
    };
    const auto walk = read("walk.bin"), height = read("height.bin"), region = read("region.bin");
    if (walk.size() < 20 || height.size() < 20 ||
        !std::equal(walk.begin(), walk.begin() + 20, height.begin())) return false;
    const auto word = [](const uint8_t* p) {
      return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    };
    const auto real = [&](const uint8_t* p) {
      const auto bits = word(p);
      float v;
      static_assert(sizeof(v) == sizeof(bits) && std::numeric_limits<float>::is_iec559);
      std::memcpy(&v, &bits, sizeof(v));
      return v;
    };
    const auto w = word(walk.data()), h = word(walk.data() + 4);
    const float west = real(walk.data()+8), south = real(walk.data()+12), step = real(walk.data()+16);
    if (!w || !h || w > 8192 || h > 8192 || !std::isfinite(west) || !std::isfinite(south) ||
        !(step >= .01f && step <= 2.f)) return false;
    const size_t count = size_t(w) * h;
    // Chapter 1 shipped headerless region.bin. Accept that and the self-describing export.
    const size_t ro = region.size() == count ? 0 : 20;
    if (walk.size() != count+20 || height.size() != count*4+20 || region.size() != count+ro ||
        (ro && !std::equal(walk.begin(), walk.begin()+20, region.begin()))) return false;
    std::vector<float> depths(count);
    bool any = false;
    for (size_t i = 0; i < count; ++i) {
      depths[i] = real(height.data()+20+4*i);
      if (walk[i + 20] > 1) return false;
      if (walk[i+20]) {
        any = true;
        if (!std::isfinite(depths[i]) || region[i+ro] > nodes) return false;
      }
    }
    if (!any) return false;
    w_ = int(w); h_ = int(h); west_ = west; south_ = south; step_ = step;
    walk_.assign(walk.begin()+20, walk.end());
    region_.assign(region.begin()+ro, region.end());
    height_ = std::move(depths);
    return true;
  }
  std::optional<Cell> At(Position p) const {
    if (!Loaded()) return {};
    const float x = (p.x-west_)/step_, y = (-p.z-south_)/step_;
    if (!(x >= -.5f && y >= -.5f && x < w_-.5f && y < h_-.5f)) return {};
    const int i = int(std::floor(x+.5f)) + int(std::floor(y+.5f))*w_;
    if (walk_[i] != 1) return {};
    const auto x0=int(std::floor(x)), y0=int(std::floor(y));
    const float tx=x-x0, ty=y-y0;
    float sum=0, weight=0;
    for (int dy=0;dy<2;++dy) for (int dx=0;dx<2;++dx) {
      const int ix=x0+dx, iy=y0+dy;
      if (ix<0 || ix>=w_ || iy<0 || iy>=h_) continue;
      const int at=ix+iy*w_;
      if (walk_[at]!=1 || std::abs(height_[at]-height_[i])>.48f) continue;
      const float w=(dx ? tx : 1-tx)*(dy ? ty : 1-ty);
      sum+=w*height_[at];
      weight+=w;
    }
    return Cell{weight>0 ? sum/weight : height_[i], int(region_[i])-1};
  }
  bool Loaded() const { return !walk_.empty(); }
  float Step() const { return step_; }
  std::array<float, 4> Bounds() const {
    return {west_, south_, w_*step_, h_*step_};
  }

 private:
  int w_ = 0, h_ = 0;
  float west_ = 0, south_ = 0, step_ = 1;
  std::vector<uint8_t> walk_, region_;
  std::vector<float> height_;
};

class WalkSurface {
 public:
  struct Sample { Position foot; int region; };
  struct Gate { Position foot, direction; float half_width; };
  static constexpr float kMaxStep = .40f;
  explicit WalkSurface(std::vector<Position> anchors) : anchors_(std::move(anchors)) {
    for (size_t i = 0; i < anchors_.size(); ++i) AddLane({anchors_[i], anchors_[i], 0, 0, int(i), int(i), 4.f});
  }
  explicit WalkSurface(const exploration::ChapterMapConfig& map) : anchors_(Anchors(map)) {
    if (HasSurvey(map)) {
      for (const auto& p : kParcels) {
        auto lo=p.ring.front(), hi=lo;
        for (const auto& v : p.ring) {
          lo.x=std::min(lo.x,v.x); lo.z=std::min(lo.z,v.z);
          hi.x=std::max(hi.x,v.x); hi.z=std::max(hi.z,v.z);
        }
        Bins(lo.x,lo.z,hi.x,hi.z,[&](uint64_t k){ bins_[k].parcels.push_back(&p); });
      }
    } else
      for (size_t i = 0; i < anchors_.size(); ++i)
        AddLane({anchors_[i], anchors_[i], 0, 0, int(i), int(i), 4.f});
    roads_.resize(map.edges.size());
    for (size_t i = 0; i < map.edges.size(); ++i) {
      const auto& e = map.edges[i];
      if (!e.IsRoad()) continue;
      auto& road = roads_[i];
      road = Road(map,e.from,e.to);
      const float width = CorridorWidth(map, e);
      float length = 0;
      for (size_t j = 1; j < road.size(); ++j) length += wartable::PlanarDistance(road[j-1], road[j]);
      float progress = 0;
      for (size_t j = 1; j < road.size(); ++j) {
        const float next = progress + wartable::PlanarDistance(road[j-1], road[j]);
        AddLane({road[j-1], road[j], progress-length*.5f, next-length*.5f, e.from, e.to, width});
        progress = next;
      }
    }
  }
  static bool HasSurvey(const exploration::ChapterMapConfig& map) {
    return map.id=="glacier_canyon_citadel" && map.nodes.size()==std::size(kParcels);
  }
  static const SurveyRoad* Survey(const exploration::ChapterMapConfig& map, int from, int to) {
    if (!HasSurvey(map)) return nullptr;
    for (const auto& r : kRoads)
      if ((r.from==from+1 && r.to==to+1) || (r.to==from+1 && r.from==to+1)) return &r;
    return nullptr;
  }
  static std::vector<Position> Road(const exploration::ChapterMapConfig& map, int from, int to) {
    const int edge = map.FindEdge(from, to);
    if (edge < 0 || !map.edges[edge].IsRoad()) return {};
    if (const auto* r=Survey(map,from,to)) {
      auto path=r->points;
      if (r->from!=from+1) std::reverse(path.begin(),path.end());
      return path;
    }
    return map.Road(from,to);
  }
  static float CorridorWidth(const exploration::ChapterMapConfig& map, const exploration::MapEdge& e) {
    if (const auto* road=Survey(map,e.from,e.to)) return road->width-.16f;
    const auto narrow = [&](int i) {
      const auto& k = map.nodes[i].key;
      return k.find("trestle") != k.npos || k.find("bridge") != k.npos || k == "rock_gallery" ||
             k == "chasm_viaduct";
    };
    return narrow(e.from) || narrow(e.to) ? 1.02f : 1.42f;
  }
  bool Load(const fs::path& dir) { return bake_.Load(dir, anchors_.size()); }
  const WalkBake& Bake() const { return bake_; }

  void Add(const wartable::Triangle& tri) {
    if (bake_.Loaded()) return;
    using namespace wartable;
    const auto p = tri[0].p, q = tri[1].p, r = tri[2].p;
    const auto raw = Cross(Sub(q,p), Sub(r,p));
    const float ny = Normal(raw).y;
    if (ny < -.55f) return;
    const bool floor = ny > .56f;
    const auto minx = std::min({p.x,q.x,r.x}), maxx = std::max({p.x,q.x,r.x});
    const auto minz = std::min({p.z,q.z,r.z}), maxz = std::max({p.z,q.z,r.z});
    const auto id = uint32_t(faces_.size());
    bool used = false;
    Bins(minx-.42f, minz-.42f, maxx+.42f, maxz+.42f, [&](uint64_t key) {
      auto it = bins_.find(key);
      if (it == bins_.end()) return;
      (floor ? it->second.floors : it->second.walls).push_back(id);
      used = true;
    });
    if (used) faces_.push_back({p,q,r});
  }
  void MarkAuthored(int node) { authored_.at(node) = true; }
  float MaxStride() const { return bake_.Loaded() ? std::min(.055f, bake_.Step()*.30f) : .055f; }

  // Resolve support first, then let the exploration rules authorize the district seam.
  std::optional<Sample> Step(int node, Position from, Position target, const char** why = nullptr) const {
    const auto reject=[&](const char* reason) {
      if (why) *why=reason;
      return std::optional<Sample>{};
    };
    if (bake_.Loaded()) {
      const auto c = bake_.At(target);
      if (!c || std::abs(c->height-from.y) > kMaxStep) return reject("baked ground or step height");
      // Keep true obstacle corners solid. Manual steering can reach the
      // valid face via a smaller angled/axis stride, then try forward again.
      if (target.x != from.x && target.z != from.z) {
        const auto supported = [&](Position p) {
          const auto side = bake_.At(p);
          return side && std::abs(side->height - from.y) <= kMaxStep &&
                 std::abs(side->height - c->height) <= kMaxStep;
        };
        if (!supported({target.x, 0, from.z}) || !supported({from.x, 0, target.z}))
          return reject("raster corner");
      }
      target.y = c->height;
      return Sample{target,c->region};
    }
    const auto it = bins_.find(Key(target.x,target.z));
    if (it == bins_.end()) return reject("outside surveyed footprint");
    const auto course = Course(it->second, target, from.y, node);
    if (!course) return reject("outside surveyed height or width");
    target.y = course->foot.y;
    const bool authored = authored_[node] || authored_[course->region];
    if (authored) {
      // Permit a survey line to bridge tiny cracks between exported stair treads,
      // but require a rendered floor for off-centre exploration.
      const float tolerance = course->line_gap < .45f ? .92f : .54f;
      auto y = Floor(it->second, target, from.y, tolerance);
      if (y) target.y = *y;
      else if (course->line_gap > .45f || Floor(it->second, target, target.y, .92f))
        return reject("no reachable mesh floor");
      if (const char* wall=HitsWall(it->second, from, target)) return reject(wall);
    }
    if (std::abs(target.y-from.y) > kMaxStep) return reject("step too high or deep");
    return Sample{target,course->region};
  }
  Position Anchor(int node) const {
    auto p = anchors_.at(node);
    if (auto c = bake_.At(p)) p.y = c->height;
    else if (!bake_.Loaded() && authored_[node]) {
      const auto it = bins_.find(Key(p.x,p.z));
      if (it != bins_.end()) if (auto floor = Floor(it->second,p,p.y,.5f)) p.y = *floor;
    }
    return p;
  }
  // Pick supported feet in camera space once on entering a fight. A fixed
  // world offset can project the entire enemy behind the traveler at some yaws.
  std::vector<Position> BattleLine(int node, Position hero, Position right, size_t count) const {
    const Position forward{right.z, 0, -right.x};
    std::vector<Position> line;
    for (size_t i = 0; i < count; ++i) {
      const float side =
          count == 1 ? -2.45f : (float(i) - .5f * (count - 1)) * (count == 2 ? 4.35f : 2.55f);
      const float ahead = std::abs(side) < 1.4f ? 3.7f : 1.4f;
      float best = std::numeric_limits<float>::max();
      Position chosen = hero;
      for (int x = -16; x <= 16; ++x)
        for (int z = -12; z <= 16; ++z) {
          const float u = .3f * x, v = .3f * z;
          const Position p{hero.x + right.x * u + forward.x * v, hero.y,
                           hero.z + right.z * u + forward.z * v};
          float cost = (u - side) * (u - side) + (v - ahead) * (v - ahead);
          if (cost >= best) continue;
          // On a sloping bridge the other side of a fight can be several
          // legal risers above the traveler. Check the continuous slope.
          const auto spot = Step(node, p, p);
          if (spot && spot->region != node) continue;
          const auto hit = spot ? std::optional<Position>(spot->foot) : Trace(node, node, hero, p);
          if (!hit || std::abs(hit->y - hero.y) > 1.8f) continue;
          const auto q = *hit;
          cost += 2.f * std::abs(q.y - hero.y);
          const auto separate = [&](Position other) {
            const auto delta = wartable::Sub(q, other);
            const float dx = wartable::Dot(delta, right);
            const float dy = wartable::Dot(delta, forward) * .41f + delta.y * .91f;
            return 180.f * std::max(0.f, 1.f - dx * dx / 3.24f - dy * dy / 3.61f);
          };
          cost += separate(hero);
          for (const auto& other : line) cost += separate(other);
          if (cost < best) {
            best = cost;
            chosen = q;
          }
        }
      line.push_back(chosen);
    }
    return line;
  }

  // Find a district-owned pad with clearance and a traversable exit. The
  // cable tip itself can be over a railing, a post, or an unbaked plank.
  std::optional<Position> StationFoot(int node, Position preferred) const {
    const auto anchor=Anchor(node);
    std::vector<Position> candidates;
    constexpr float gap=.18f;
    for (int z=-17;z<=17;++z) for (int x=-17;x<=17;++x) {
      if (x*x+z*z>17*17) continue;
      const Position p{preferred.x+x*gap,preferred.y,preferred.z+z*gap};
      const auto hit=Step(node,p,p);
      if (!hit || hit->region!=node) continue;
      const auto q=hit->foot;
      if (std::abs(q.y-preferred.y)>.38f) continue;
      bool clear=true;
      for (const auto& offset : {Position{.22f,0,0},Position{-.22f,0,0},
                                 Position{0,0,.22f},Position{0,0,-.22f}}) {
        const auto side=Step(node,q,{q.x+offset.x,q.y,q.z+offset.z});
        if (!side || side->region!=node || std::abs(side->foot.y-q.y)>.19f) {
          clear=false;
          break;
        }
      }
      if (clear) candidates.push_back(q);
    }
    auto score=[&](Position p) {
      const float d=wartable::PlanarDistance(preferred,p);
      return d*d+2.f*(p.y-preferred.y)*(p.y-preferred.y);
    };
    std::stable_sort(candidates.begin(),candidates.end(),
                     [&](Position a, Position b) { return score(a)<score(b); });
    for (const auto& p : candidates) if (Trace(node,node,p,anchor)) return p;
    // If the station approach is bent, find a connected pad near the tip.
    for (size_t i=0;i<std::min<size_t>(candidates.size(),3);++i)
      if (!Path(node,node,candidates[i],anchor).empty()) return candidates[i];
    return {};
  }
  // Route endpoints are timing anchors, not a ramp over the intervening
  // stairs. Read the same support as a manual foot at this exact XZ.
  std::optional<Position> Along(int node, Position a, Position b, float t) const {
    t = std::clamp(t, 0.f, 1.f);
    Position p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
    if (bake_.Loaded()) {
      if (const auto hit = bake_.At(p)) {
        p.y = hit->height;
        return p;
      }
      return {};
    }
    // A pre-bake survey may have overlapping floors. The interpolated Y is
    // a hint only. Follow the validated steps if the hint is off by a riser.
    if (const auto hit = Step(node, p, p)) return hit->foot;
    const int steps = std::max(1, int(std::ceil(wartable::PlanarDistance(a, p) / MaxStride())));
    auto prev = a;
    for (int i = 1; i <= steps; ++i) {
      const auto hit =
          Step(node, prev, {a.x + (p.x - a.x) * i / steps, 0, a.z + (p.z - a.z) * i / steps});
      if (!hit) return {};
      prev = hit->foot;
    }
    return prev;
  }
  // Motion for map shortcuts uses the same sampler as WASD. Route around a
  // post or a stair return when the survey's centreline is not itself clear.
  std::optional<Position> Trace(int current, int arrival, Position from, Position to,
                                std::vector<Position>* steps = nullptr) const {
    const auto a=from;
    const int n=std::max(1,int(std::ceil(wartable::PlanarDistance(from,to)/MaxStride())));
    for (int i=1;i<=n;++i) {
      const float t=float(i)/n;
      auto next=Step(current,from,{a.x+(to.x-a.x)*t,0,a.z+(to.z-a.z)*t});
      if (!next || (next->region>=0 && next->region!=current && next->region!=arrival)) return {};
      from=next->foot;
      if (steps) steps->push_back(from);
    }
    return from;
  }
  std::vector<Position> Path(int current, int arrival, Position from, Position to) const {
    constexpr float gap=.19f;
    constexpr float final_height=.45f;
    const auto reaches=[&](Position p) {
      const auto q=Trace(current,arrival,p,to);
      return q && std::abs(q->y-to.y)<final_height ? q : std::optional<Position>{};
    };
    if (const auto end=reaches(from)) return {*end};
    struct Visit { Position p; float cost; int parent; };
    struct Open {
      float score;
      int id, x, z;
      bool operator<(const Open& b) const { return score>b.score; }
    };
    const auto key=[](int x,int z,float y) {
      return uint64_t(uint32_t(x)&0x1fffff)<<43 | uint64_t(uint32_t(z)&0x1fffff)<<22 |
             uint64_t(uint32_t(std::lround(y*5.f))&0x3fffff);
    };
    std::priority_queue<Open> open;
    std::unordered_map<uint64_t,int> best;
    std::vector<Visit> visits{{from,0,-1}};
    best.emplace(key(0,0,from.y),0);
    open.push({wartable::PlanarDistance(from,to),0,0,0});
    constexpr int steps[][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    while (!open.empty() && visits.size()<38000) {
      const auto node=open.top(); open.pop();
      const auto v=visits[node.id];
      if (best.at(key(node.x,node.z,v.p.y))!=node.id) continue;
      if (wartable::PlanarDistance(v.p,to)<gap*1.6f) if (const auto end=reaches(v.p)) {
        std::vector<Position> result{*end};
        for (int i=node.id;i>0;i=visits[i].parent) result.push_back(visits[i].p);
        std::reverse(result.begin(),result.end());
        return result;
      }
      for (const auto& d : steps) {
        const int x=node.x+d[0], z=node.z+d[1];
        const auto p=Trace(current,arrival,v.p,{from.x+x*gap,0,from.z+z*gap});
        if (!p) continue;
        const auto id=key(x,z,p->y);
        const auto old=best.find(id);
        const float cost=v.cost+wartable::PlanarDistance(v.p,*p)+std::abs(v.p.y-p->y)*.55f;
        if (old!=best.end() && visits[old->second].cost<=cost+.0001f) continue;
        const int next=int(visits.size());
        best[id]=next;
        visits.push_back({*p,cost,node.id});
        open.push({cost+wartable::PlanarDistance(*p,to)+.55f*std::abs(p->y-to.y),next,x,z});
      }
    }
    return {};
  }
  // Locate the actual authored region seam along the survey road where available.
  Gate Boundary(size_t edge, bool reverse) const {
    const auto& road = roads_.at(edge);
    if (road.size() < 2) return {};
    float length = 0;
    for (size_t j = 1; j < road.size(); ++j) length += wartable::PlanarDistance(road[j-1],road[j]);
    const auto point = [&](float d) {
      for (size_t i = 1; i < road.size(); ++i) {
        const auto a = road[reverse ? road.size()-i : i-1], b = road[reverse ? road.size()-i-1 : i];
        const float len = wartable::PlanarDistance(a,b);
        if (len <= .0001f) continue;
        if (d <= len || i+1 == road.size()) {
          const float t = std::clamp(d/len,0.f,1.f);
          return Gate{{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t},
                      {(b.x-a.x)/len,0,(b.z-a.z)/len},1.7f};
        }
        d -= len;
      }
      return Gate{};
    };
    auto gate = point(length*.5f);
    if (bake_.Loaded()) {
      const int dst = NearestAnchor(road[reverse ? 0 : road.size()-1]);
      for (float d = 0; d < length; d += std::min(.08f, bake_.Step()*.4f)) {
        auto sample = point(d);
        const auto c = bake_.At(sample.foot);
        if (c && c->region == dst) { gate = point(std::max(0.f,d-.10f)); break; }
      }
      if (auto c = bake_.At(gate.foot)) gate.foot.y = c->height;
    } else if (const auto it = bins_.find(Key(gate.foot.x,gate.foot.z)); it != bins_.end()) {
      if (auto y = Floor(it->second, gate.foot, gate.foot.y, .65f)) gate.foot.y = *y;
    }
    return gate;
  }

 private:
  struct Lane { Position a,b; float t0,t1; int from,to; float width; };
  struct Bin {
    std::vector<uint32_t> lanes, floors, walls;
    std::vector<const SurveyParcel*> parcels;
  };
  struct RouteSample : Sample { float line_gap; };
  using Face = std::array<Position,3>;
  static constexpr float kBin = 2.f;
  static std::vector<Position> Anchors(const exploration::ChapterMapConfig& map) {
    std::vector<Position> out;
    for (const auto& n : map.nodes) out.push_back(n.Anchor());
    return out;
  }
  static uint64_t Key(int x,int z) { return uint64_t(uint32_t(x)) << 32 | uint32_t(z); }
  static uint64_t Key(float x,float z) { return Key(int(std::floor(x/kBin)),int(std::floor(z/kBin))); }
  template <class F>
  static void Bins(float x,float z,float xx,float zz,F add) {
    if (!(x >= -10000 && xx <= 10000 && z >= -10000 && zz <= 10000 && xx >= x && zz >= z &&
          (xx - x + 2) * (zz - z + 2) <= 250000))
      throw std::invalid_argument("Invalid navigation footprint");
    for (int i=int(std::floor(x/kBin)); i<=int(std::floor(xx/kBin)); ++i)
      for (int j=int(std::floor(z/kBin)); j<=int(std::floor(zz/kBin)); ++j) add(Key(i,j));
  }
  void AddLane(Lane lane) {
    const auto id = uint32_t(lanes_.size());
    const auto& [a,b,t0,t1,from,to,r] = lane;
    Bins(std::min(a.x,b.x)-r,std::min(a.z,b.z)-r,std::max(a.x,b.x)+r,std::max(a.z,b.z)+r,
         [&](uint64_t k) { bins_[k].lanes.push_back(id); });
    lanes_.push_back(lane);
  }
  int NearestAnchor(Position p) const {
    float best = std::numeric_limits<float>::infinity();
    int n = 0;
    for (size_t i=0;i<anchors_.size();++i) {
      const auto d = wartable::Sub(anchors_[i],p);
      if (float q=wartable::Dot(d,d); q<best) best=q,n=int(i);
    }
    return n;
  }
  std::optional<RouteSample> Course(const Bin& bin, Position p, float height, int current) const {
    float best = std::numeric_limits<float>::infinity();
    std::optional<RouteSample> answer;
    for (auto id : bin.lanes) {
      const auto& l = lanes_[id];
      const auto a=l.a,b=l.b;
      const float dx=b.x-a.x,dz=b.z-a.z, denom=dx*dx+dz*dz;
      const float t=denom>.00001f ? std::clamp(((p.x-a.x)*dx+(p.z-a.z)*dz)/denom,0.f,1.f) : 0.f;
      const float gap=std::hypot(a.x+dx*t-p.x,a.z+dz*t-p.z), y=a.y+(b.y-a.y)*t;
      if (gap>l.width || std::abs(y-height)>1.45f) continue;
      // Rank the survey's actual cross-section, not the preceding segment's
      // rounded end cap. A dominant vertical term pins walkers at stair bends.
      const float vertical=std::max(0.f,std::abs(y-height)-.14f);
      const float score=gap*gap+.75f*vertical*vertical;
      if (score >= best) continue;
      const float seam=l.t0+(l.t1-l.t0)*t;
      // A short neutral band keeps a shared line at a seam from oscillating.
      const int region=std::abs(seam)<.12f && (current==l.from || current==l.to)
                           ? current : seam<=0 ? l.from : l.to;
      best=score;
      answer=RouteSample{{{p.x,y,p.z},region},l.from==l.to ? 99.f : gap};
    }
    for (const auto* parcel : bin.parcels) {
      const int node=parcel->node-1;
      const float y=anchors_[node].y, gap=std::abs(y-height);
      if (gap>1.0f || (node!=current && answer && answer->region!=node)) continue;
      bool inside=false;
      for (size_t i=0,j=parcel->ring.size()-1;i<parcel->ring.size();j=i++) {
        const auto a=parcel->ring[i],b=parcel->ring[j];
        if ((a.z>p.z)!=(b.z>p.z) && p.x<(b.x-a.x)*(p.z-a.z)/(b.z-a.z)+a.x) inside=!inside;
      }
      if (inside && (!answer || node==current))
        return RouteSample{{{p.x,answer ? answer->foot.y : y,p.z},node},
                           answer ? answer->line_gap : 99.f};
    }
    return answer;
  }
  std::optional<float> Floor(const Bin& bin, Position p,float reference,float limit) const {
    using namespace wartable;
    std::optional<float> best;
    for (auto id : bin.floors) {
      const auto& f=faces_[id];
      const auto q=Sub(f[1],f[0]), r=Sub(f[2],f[0]);
      const float dx=p.x-f[0].x,dz=p.z-f[0].z;
      const float det = q.x * r.z - q.z * r.x;
      if (std::abs(det) < 1e-8f) continue;
      const float inv = 1.f / det;
      const float u=(dx*r.z-dz*r.x)*inv,v=(q.x*dz-q.z*dx)*inv;
      if (u<-.00005f || v<-.00005f || u+v>1.00005f) continue;
      const float y=f[0].y+u*q.y+v*r.y, gap=std::abs(y-reference);
      if (gap<limit) limit=gap,best=y;
    }
    return best;
  }
  const char* HitsWall(const Bin& bin, Position from, Position target) const {
    using namespace wartable;
    const float dx=target.x-from.x,dz=target.z-from.z,len=std::hypot(dx,dz);
    if (len<.00001f) return nullptr;
    for (auto id : bin.walls) {
      const auto& f=faces_[id];
      const auto e=Sub(f[1],f[0]),g=Sub(f[2],f[0]);
      for (float h : {.45f,.88f,1.38f})
        for (float side : {-.19f,0.f,.19f}) {
          const Position a{from.x-side*dz/len,from.y+h,from.z+side*dx/len};
          // Don't reach a second uphill riser with the ankles while the foot
          // is still landing on the first. Upper-body clearance stays wider.
          const float radius=h<.5f ? .10f : .20f;
          const Position d{dx*(1+radius/len),target.y-from.y,dz*(1+radius/len)};
          const auto p=Cross(d,g),s=Sub(a,f[0]),q=Cross(s,e);
          const float det=Dot(e,p);
          if (std::abs(det)<.000001f) continue;
          const float u=Dot(s,p)/det,v=Dot(d,q)/det,t=Dot(g,q)/det;
          if (u>=0 && v>=0 && u+v<=1 && t>=0 && t<=1)
            return h<.5f ? "lower body wall" : h<1.f ? "torso wall" : "head wall";
        }
    }
    return nullptr;
  }
  std::vector<Position> anchors_;
  std::vector<bool> authored_ = std::vector<bool>(anchors_.size());
  std::vector<Lane> lanes_;
  std::vector<std::vector<Position>> roads_;
  std::unordered_map<uint64_t,Bin> bins_;
  std::vector<Face> faces_;
  WalkBake bake_;
};
}  // namespace market::canyon_mesh
