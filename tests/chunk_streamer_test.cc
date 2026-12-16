#include "scene/chapter1/Source/runtime/chunk_streamer.h"
#include "scene/chapter1/Source/runtime/canyon_walk_surface.h"

#include <iostream>
#include <iterator>
#include <set>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

namespace {
using namespace market::streaming;
using Slots = std::set<size_t>;

void Check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

Slots Loaded(const ChunkStreamer& streamer) {
  Slots visible;
  for (size_t i = 0; i < streamer.Manifest().chunks.size(); ++i)
    if (streamer.State(i) == ChunkState::kLoadedVisible) visible.insert(i);
  return visible;
}

void Schedule(const ChapterMapConfig& map, ChunkManifest manifest) {
  constexpr std::array<size_t, 25> owner{0,0,1,0,0,1,1,0,0,0,2,1,2,2,2,3,3,3,4,3,4,4,4,4,4};
  Check(map.nodes.size() == owner.size() && manifest.chunks.size() == 5, "wrong canyon size");
  Check(std::count_if(map.edges.begin(), map.edges.end(), [](const auto& e) { return !e.directed; }) == 40 &&
            map.edges.size() == 42, "canyon edge contract changed");
  std::array<Slots, 25> neighbors;
  std::array<Slots, 5> chunk_neighbors;
  const auto link = [&](NodeId from, NodeId to) {
    neighbors[from].insert(owner[to]);
    if (owner[from] != owner[to]) chunk_neighbors[owner[from]].insert(owner[to]);
  };
  for (const auto& edge : map.edges) {
    link(edge.from, edge.to);
    if (!edge.directed) link(edge.to, edge.from);
  }
  ChunkStreamer s(std::move(manifest), map);
  for (size_t i = 0; i < chunk_neighbors.size(); ++i) {
    std::vector<std::string> ids;
    for (const auto j : chunk_neighbors[i]) ids.push_back(s.Manifest().chunks[j].id);
    Check(s.Manifest().chunks[i].adjacent_chunks == ids, "graph-derived adjacency mismatch");
    if (!s.Manifest().chunks[i].asset.triangles) s.SetChunkTriangleCount(i, 700 + 100 * i);
  }
  if (!s.BackdropTriangleCount()) s.SetBackdropTriangleCount(32);
  Check(s.ActiveChunkCount() == 0 && s.ActiveTriangleCount() == s.BackdropTriangleCount(),
        "backdrop has to be resident without chunks");
  size_t count_sum = 0, max_chunks = 0;
  std::uint64_t tri_sum = 0;
  for (NodeId i = 0; i < static_cast<int>(owner.size()); ++i) {
    Check(s.ChunkFor(i) == owner[i], "wrong preset ownership");
    neighbors[i].insert(owner[i]);
    s.UpdateForLocation(i);
    Check(Loaded(s) == neighbors[i] && s.ActiveChunkCount() < 5, "non-local chunks left visible");
    Check(s.ActiveChunkCount() == s.LoadedChunkIds().size(), "bad active count");
    std::uint64_t expected = s.BackdropTriangleCount();
    for (const auto j : neighbors[i]) expected += s.Manifest().chunks[j].asset.triangles;
    Check(s.ActiveTriangleCount() == expected && expected < s.TotalTriangleCount(),
          "wrong triangle savings or missing backdrop");
    count_sum += s.ActiveChunkCount();
    max_chunks = std::max(max_chunks, s.ActiveChunkCount());
    tri_sum += s.ActiveTriangleCount();
  }
  Check(count_sum == 50 && count_sum <= 3 * owner.size() && max_chunks == 4, "canyon residency regressed");
  // Rock gallery -> chain gate drops lower cliff and ice dam after landing.
  // Upper trestle -> ice dam is intra-chunk and its endpoint neighborhoods coincide.
  for (const auto [from, to] : {std::pair{10, 8}, std::pair{15, 17}}) {
    const auto edge = map.FindEdge(from, to);
    Check(edge >= 0 && map.edges[edge].directed && map.FindEdge(to, from) < 0, "zipline direction");
    s.UpdateForLocation(from, to);
    const auto before = Loaded(s);
    auto expected = neighbors[from];
    expected.insert(owner[to]);
    Check(before == expected && before.count(owner[to]), "zipline destination not preloaded");
    s.UpdateForLocation(to);
    const auto after = Loaded(s);
    Check(after == neighbors[to], "zipline landing left remote chunks behind");
    Check(from == 10 ? before.size() - after.size() == 2 : before == after,
          "zipline landing released the wrong chunks");
  }
  s.UpdateForLocation(map.start, 24);  // Explicit prefetch beyond the current one-hop set.
  Check(Loaded(s) == Slots{0,4}, "explicit cross-chunk target prefetch did not add precisely one chunk");
  s.UpdateForLocation(map.start);
  Check(Loaded(s) == Slots{0}, "previous prefetch survived cancellation");
  std::cout << "25 stops, avg_chunks=" << count_sum / 25. << ", max_chunks=" << max_chunks
            << ", avg_triangles=" << tri_sum / 25. << '/' << s.TotalTriangleCount() << '\n';
}

void ContinuousView(const ChapterMapConfig& map, ChunkManifest manifest) {
  ChunkViewCoverage view(manifest,map);
  ChunkStreamer graph(std::move(manifest),map);
  size_t extra_at_boundary=0, roads=0, stops=0;
  for (const auto& edge : map.edges) {
    if (edge.IsCable()) continue;
    ++roads;
    const auto path=market::canyon_mesh::WalkSurface::Road(map,edge.from,edge.to);
    for (const auto node : {edge.from,edge.to}) {
      graph.UpdateForLocation(node);
      const auto resident=Loaded(graph);
      for (size_t j=1;j<path.size();++j) {
        for (float t : {0.f,.25f,.49f,.5f,.51f,.75f,1.f}) {
          const auto a=path[j-1], b=path[j];
          const Vec3 p{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
          for (const auto offset : {Vec3{-2,1.35f,0},Vec3{0,1.35f,0},Vec3{2,1.35f,0}}) {
            const Vec3 target{p.x+offset.x,p.y+offset.y,p.z+offset.z};
            for (const auto endpoint : {edge.from,edge.to}) {
              const auto slot=graph.ChunkFor(endpoint);
              Check(resident.count(slot) || view.Contains(slot,p,target),"road lost one end's terrain");
            }
            if (t==.5f) {
              for (size_t k=0;k<graph.Manifest().chunks.size();++k)
                if (!resident.count(k) && view.Contains(k,p,target)) ++extra_at_boundary;
            }
          }
        }
      }
      Check(Loaded(graph)==resident,"view coverage mutated graph residency");
    }
  }
  for (const auto& n : map.nodes) {
    const auto p=n.Anchor();
    const Vec3 target{p.x,p.y+1.35f,p.z};
    Check(view.Contains(graph.ChunkFor(stops),p,target),"standing chunk not covered");
    ++stops;
  }
  const auto valley=map.nodes[map.start].Anchor(), summit=map.nodes[map.boss].Anchor();
  Check(!view.Contains(graph.ChunkFor(map.boss),valley,valley),"far summit no longer culled at the valley");
  // Summit's rectangular coverage extends to West Shrine; some valley
  // geometry can overlap the conservative envelope even at the far end.
  Check(!view.Contains(graph.ChunkFor(map.start),{summit.x,summit.y,summit.z-40.f},
                      {summit.x,summit.y,summit.z-40.f}),"distant valley no longer culled");
  Check(roads==40 && stops==25 && extra_at_boundary>0,
        "boundary sampling did not exercise a chunk missed by the graph");
  std::cout << "View coverage: " << stops << " stops, " << roads << " roads, "
            << extra_at_boundary << " midpoint supplements outside the graph\n";
}

void CoverageThresholds() {
  ChapterMapConfig map;
  map.nodes.resize(1);
  ChunkManifest manifest;
  manifest.chunks.resize(1);
  manifest.chunks.front().nodes={0};
  const ChunkViewCoverage view(manifest,map);
  Check(view.Contains(0,{54,200,0},{100,0,0}) && !view.Contains(0,{54.01f,0,0},{100,0,0}),
        "54m hero reach is not horizontal and inclusive");
  Check(view.Contains(0,{100,0,0},{74,200,0}) && !view.Contains(0,{100,0,0},{74.01f,0,0}),
        "48m view envelope did not intersect the 26m padded node bounds");
  Check(!view.Contains(0,{100,0,0},{65,0,65}),"view envelope was not circular");
}

void ParseAndRelease(const ChapterMapConfig& map, const std::string& json) {
  auto parsed = ParseChunkManifest(json, map);
  Check(parsed.chunks[2].asset.mesh == "chunk_03_mid_chasm.obj" &&
        parsed.chunks[2].aabb_min.x == -50 && parsed.chunks[2].aabb_max.y == 25 &&
        parsed.chunks[2].asset.triangles == 1400 && parsed.backdrop_cards.triangles == 64,
        "external fields not parsed");
  auto bad = json;
  bad.replace(bad.find("\"ice_floes\""), 11, "\"start\"");
  try {
    ParseChunkManifest(bad, map);
    throw std::runtime_error("duplicate node accepted");
  } catch (const std::invalid_argument&) {}
  try {
    ParseChunkManifest("{bad JSON", map);
    throw std::runtime_error("malformed JSON accepted");
  } catch (const std::invalid_argument&) {}
  bad = json;
  bad.insert(bad.find("backdrop_cards.obj"), "../");
  try {
    ParseChunkManifest(bad, map);
    throw std::runtime_error("mesh escapes its asset directory");
  } catch (const std::invalid_argument&) {}
}
}  // namespace

int main(int argc, char** argv) try {
  Check(argc == 2, "expected a manifest fixture path");
  const auto& map = *exploration::SecondChapterMap();
  const auto fixture = std::filesystem::u8path(argv[1]);
  const auto missing = fixture / "unavailable.json";
  auto external = LoadCanyonManifest(fixture, map);
  auto fallback = LoadCanyonManifest(missing, map);
  Check(external.external && external.diagnostic.empty(), "valid manifest not used");
  Check(!fallback.external && !fallback.diagnostic.empty(), "missing manifest did not fall back");
  Check(!LoadCanyonManifest(fixture.parent_path() / "../chunk_streamer_test.cc", map).external,
        "malformed manifest did not fall back");
  ContinuousView(map, external.manifest);
  ContinuousView(map, fallback.manifest);
  CoverageThresholds();
  Schedule(map, std::move(external.manifest));
  Schedule(map, std::move(fallback.manifest));
  std::ifstream in(fixture, std::ios::binary);
  const std::string json{std::istreambuf_iterator<char>(in), {}};
  ParseAndRelease(map, json);
#if defined(_MSC_VER) && defined(_DEBUG)
  _CrtMemState before{}, after{}, delta{};
  _CrtMemCheckpoint(&before);
#endif
  for (int i = 0; i < 300; ++i) {
    ParseAndRelease(map, json);
    auto result = LoadCanyonManifest(i % 2 ? fixture : missing, map);
    ChunkStreamer s(std::move(result.manifest), map);
    s.UpdateForLocation(10, 8);
    s.UpdateForLocation(8);
  }
#if defined(_MSC_VER) && defined(_DEBUG)
  _CrtMemCheckpoint(&after);
  Check(!_CrtMemDifference(&delta, &before, &after), "manifest/streamer leaked CRT heap allocations");
  std::cout << "MSVC debug CRT leak check passed\n";
#endif
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
