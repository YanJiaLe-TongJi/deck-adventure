#pragma once
#include "blockade_obj.h"
#include "backdrop_card_layer.h"
#include "chapter_nav.h"
#include "canyon_walk_surface.h"
#include "chunk_streamer.h"
#include "view/zipline_presentation.h"
#include "wartable_render.h"

namespace market {
// Small native meshes write the same linear depth in alpha as the resident town.
class TownWorldProps {
 public:
  struct Foe {
    Vec2 foot;
    std::string species;
  };
  TownWorldProps(Node* root, const MarketModel& ground) : ground_(ground) {
    root_ = Node::create();
    root_->setCameraMask(kWorld);
    root->addChild(root_);
    const char* vert = R"GLSL(
attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix;
uniform vec3 u_origin, u_eye, u_forward, u_right;
uniform float u_mode, u_breath;
varying vec2 v_uv;
varying float v_depth, v_light;
void main() {
  gl_Position=u_MVPMatrix*a_position;
  vec3 p=a_position.xyz+u_origin;
  if(u_mode==1.) p=u_origin+u_right*a_position.x+vec3(0.,a_position.y*u_breath,0.);
  v_depth=dot(p-u_eye,u_forward);
  v_uv=a_texCoord;
  v_light=.62+.38*max(0.,dot(normalize(a_normal),normalize(vec3(-.5,.9,.5))));
}
)GLSL";
    const char* frag = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D u_texture;
uniform vec3 u_tint;
uniform float u_mode, u_opacity, u_clock;
varying vec2 v_uv;
varying float v_depth, v_light;
void main(){
  vec3 col=u_tint*v_light;
  float hash=fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453);
  if(u_mode==1.){
    vec4 pix=texture2D(u_texture,v_uv);
    if(pix.a<.44 || hash>u_opacity)discard;
    col=(pix.rgb/max(.45,pix.a))*u_tint;
  } else if(u_mode==2.){
    vec2 d=2.*v_uv-1.;
    float r=dot(d,d);
    if(hash>u_opacity*.47*(1.-smoothstep(.04,1.,r)))discard;
    col=u_tint;
  } else if(u_mode==3.){
    col=u_tint*(.9+.19*sin(u_clock*11.+v_depth*1.7));
  } else if(u_mode==4.){
    vec4 pix=texture2D(u_texture,v_uv);
    if(pix.a<.44)discard;
    col=(pix.rgb/max(.44,pix.a))*v_light;
  }
  gl_FragColor=vec4(col,clamp(v_depth/70.,.005,1.));
}
)GLSL";
    program_ = backend::Device::getInstance()->newProgram(vert, frag);
    if (!program_) throw std::runtime_error("Failed to create town props shader");
    solid_ = PixelTexture("stone");
  }
  ~TownWorldProps() {
    if (spider_) spider_->release();
    program_->release();
  }
  static const char* ModelPath(exploration::BlockadeKind kind) {
    using K = exploration::BlockadeKind;
    switch (kind) {
      case K::kBridgeCollapse:
        return "Assets/blockades/bridge_collapse.obj";
      case K::kRubbleSlide:
        return "Assets/blockades/rubble_slide.obj";
      case K::kSpikedBarricade:
        return "Assets/blockades/spiked_barricade.obj";
      case K::kSiegeWreckage:
        return "Assets/blockades/siege_wreckage.obj";
    }
    return "";
  }
  void AddBlockade(const Passage& p, exploration::BlockadeKind kind) {
    using K = exploration::BlockadeKind;
    Vec2 forward = p.outward.getNormalized(), across(forward.y, -forward.x);
    const Vec2 origin = p.end - forward * .22f;
    const float width = std::max(1.45f, p.half_width * 2.25f);
    const float base = ground_.Ground(origin);
    auto world = [&](Vec3 v) {
      Vec2 xy = origin + across * v.x + forward * v.z;
      return Vec3(xy.x, base + v.y, -xy.y);
    };
    auto mesh = [&](const std::vector<Vec3>& points, Vec3 tint, float mode = 0) {
      std::vector<Vertex> verts;
      Mesh::IndexArray indices;
      for (size_t i = 0; i + 2 < points.size(); i += 3) {
        const Vec3 a = world(points[i]), b = world(points[i + 1]), c = world(points[i + 2]);
        Vec3 normal;
        Vec3::cross(b - a, c - a, &normal);
        if (normal.lengthSquared() < .00001f) continue;
        normal.normalize();
        for (const auto& v : {a, b, c}) {
          indices.push_back(static_cast<unsigned short>(verts.size()));
          verts.push_back({v.x, v.y, v.z, normal.x, normal.y, normal.z, 0, 0});
        }
      }
      if (!verts.empty()) statics_.push_back(Add(verts, indices, solid_, tint, mode));
    };
    const std::string path = ModelPath(kind);
    const Vec3 timber(.34f, .20f, .11f), iron(.24f, .25f, .24f), rock(.39f, .35f, .30f);
    auto* files = FileUtils::getInstance();
    if (files->isFileExist(path)) {
      std::istringstream input(files->getStringFromFile(path));
      const auto triangles = ParseBlockadeObj(input);
      const auto complete_uv = [](const BlockadeTriangle& face) {
        return std::all_of(face.begin(), face.end(), [](const auto& p) { return p.has_uv; });
      };
      Texture2D* image = std::any_of(triangles.begin(), triangles.end(), complete_uv)
          ? OptionalPixelTexture(path.substr(0, path.size()-4) + ".png") : nullptr;
      std::array<std::vector<Vertex>, 2> batches;
      for (const auto& face : triangles) {
        auto position = [&](int i) {
          const auto& p = face[i].position;
          return world({p[0] * width, p[1], p[2]});
        };
        const auto a = position(0), b = position(2), c = position(1);
        Vec3 flat;
        // Town north flips the OBJ's Z handedness, so the world winding reverses.
        Vec3::cross(b - a, c - a, &flat);
        if (flat.lengthSquared() < .00001f) continue;
        flat.normalize();
        auto& batch = batches[image && complete_uv(face)];
        for (int i : {0, 2, 1}) {
          const auto& p = face[i];
          Vec3 n = flat;
          if (p.has_normal) {
            const Vec2 horizontal = across * (p.normal[0] / width) + forward * p.normal[2];
            const Vec3 transformed(horizontal.x, p.normal[1], -horizontal.y);
            if (transformed.lengthSquared() > .00001f) n = transformed.getNormalized();
          }
          const auto v = position(i);
          batch.push_back({v.x, v.y, v.z, n.x, n.y, n.z, p.uv[0], 1.f - p.uv[1]});
        }
      }
      if (!batches[0].empty() || !batches[1].empty()) {
        if (!batches[1].empty()) ++textured_blockades_;
        for (size_t i = 0; i < batches.size(); ++i) {
          const auto& batch = batches[i];
          if (batch.empty()) continue;
          Mesh::IndexArray indices;
          for (size_t j = 0; j < batch.size(); ++j)
            indices.push_back(static_cast<unsigned short>(j));
          statics_.push_back(Add(batch, indices, i ? image : solid_,
                                 kind == K::kRubbleSlide ? rock : timber, i ? 4.f : 0.f));
        }
        return;
      }
    }
    auto box = [&](Vec3 centre, Vec3 dims, Vec3 tint, float tilt = 0, float spin = 0) {
      std::vector<Vec3> tris;
      std::array<Vec3, 8> v;
      for (int i = 0; i < 8; ++i) {
        Vec3 d((i & 1 ? .5f : -.5f) * dims.x, (i & 2 ? .5f : -.5f) * dims.y,
               (i & 4 ? .5f : -.5f) * dims.z);
        const float x = d.x * std::cos(tilt) - d.y * std::sin(tilt);
        const float y = d.x * std::sin(tilt) + d.y * std::cos(tilt);
        v[i] = centre + Vec3(x * std::cos(spin) - d.z * std::sin(spin), y,
                             x * std::sin(spin) + d.z * std::cos(spin));
      }
      for (auto index : {0, 2, 3, 0, 3, 1, 5, 7, 6, 5, 6, 4, 0, 4, 6, 0, 6, 2,
                         1, 3, 7, 1, 7, 5, 2, 6, 7, 2, 7, 3, 0, 1, 5, 0, 5, 4})
        tris.push_back(v[index]);
      mesh(tris, tint);
    };
    auto stone = [&](float x, float y, float z, float size, int seed) {
      std::array<Vec3, 6> ring;
      Vec3 top(x + .19f * size, y + .87f * size, z - .06f * size), bottom(x, y - .43f * size, z);
      for (int i = 0; i < 6; ++i) {
        const float a = i * 1.0472f + .29f * seed, s = size * (.71f + .055f * ((i * 3 + seed) % 7));
        ring[i] = {x + s * std::cos(a), y + .13f * size * ((i + seed) % 3),
                   z + s * .71f * std::sin(a)};
      }
      std::vector<Vec3> tris;
      for (int i = 0; i < 6; ++i)
        tris.insert(tris.end(),
                    {top, ring[i], ring[(i + 1) % 6], bottom, ring[(i + 1) % 6], ring[i]});
      mesh(tris, rock + Vec3(.018f * seed, .012f * seed, .009f * seed));
    };
    if (kind == K::kRubbleSlide) {
      for (int i = 0; i < 6; ++i)
        stone(width * (i / 5.f - .5f), .22f + .12f * (i % 2), .26f * (i % 3), .44f + .10f * (i % 3),
              i);
      stone(-.15f, .72f, .19f, .63f, 4);
    } else if (kind == K::kSpikedBarricade) {
      box({0, .43f, 0}, {width + .18f, .21f, .22f}, timber);
      box({0, .82f, .08f}, {width + .10f, .16f, .22f}, timber);
      for (int i = 0; i < 5; ++i) {
        const float x = width * (i / 4.f - .5f);
        box({x, .58f, .04f}, {.125f, 1.35f, .17f}, timber, i % 2 ? .17f : -.17f, .14f);
        mesh({{x - .13f, 1.13f, 0},
              {x + .08f, 1.14f, .13f},
              {x + .04f, 1.51f, -.05f},
              {x + .08f, 1.14f, .13f},
              {x + .12f, 1.12f, -.11f},
              {x + .04f, 1.51f, -.05f}},
             iron);
      }
    } else if (kind == K::kBridgeCollapse) {
      for (int i = 0; i < 5; ++i) {
        const float x = width * (i / 4.f - .5f), h = .2f + .17f * ((i + 2) % 4);
        box({x, h, .07f * (i % 3)}, {.19f, .97f + .17f * (i % 3), .22f}, timber, (i - 2) * .35f,
            .4f * i);
        stone(x, .05f, -.24f, .28f + .05f * (i % 2), i);
      }
      box({0, .24f, -.34f}, {width, .16f, .26f}, timber, .21f, .29f);
    } else {
      box({-.15f, .45f, .02f}, {width, .34f, .62f}, timber, .33f, .36f);
      box({.25f, .64f, .02f}, {width * .78f, .23f, .20f}, iron, -.33f, -.59f);
      for (int j = 0; j < 8; ++j) {
        const float x = .32f * std::cos(j * .7854f) - .42f;
        const float h = .55f + .32f * std::sin(j * .7854f);
        box({x, h, -.46f}, {.27f, .10f, .14f}, iron, j * .7854f);
      }
      for (int i = 0; i < 4; ++i)
        box({.17f * i, .27f - .03f * i, .41f}, {.22f, .12f, .28f}, {.74f, .30f, .085f}, .4f * i,
            .25f * i);
      for (int i = 0; i < 3; ++i) {
        const float x = .31f * i - .34f, y = .22f + .12f * i, z = .36f;
        mesh({{x - .11f, y, z},
              {x + .12f, y, z},
              {x + .02f, y + .39f, z + .05f},
              {x, y, z - .13f},
              {x, y, z + .12f},
              {x + .02f, y + .35f, z - .02f}},
             {1.f, .44f + .13f * i, .12f}, 3);
      }
    }
  }
  void SetFoes(const std::vector<Foe>& foes) {
    for (auto& actor : actors_) {
      actor.mesh.node->removeFromParent();
      actor.shadow.node->removeFromParent();
    }
    actors_.clear();
    for (const auto& f : foes) {
      auto* image = OptionalPixelTexture("Assets/enemies/" + f.species + ".png");
      const bool boss = f.species == "VALLEY_BARLOK";
      const bool spider = f.species == "VALLEY_SPIDER";
      Vec3 tint(1, .86f, .72f);
      if (boss)
        tint = {1, .57f, .49f};
      else if (f.species == "VALLEY_GUARD")
        tint = {.79f, .89f, 1};
      else if (f.species == "VALLEY_THROWER")
        tint = {.78f, 1, .74f};
      else if (f.species == "VALLEY_HORN")
        tint = {1, .76f, .53f};
      else if (spider)
        tint = {.95f, .75f, 1};
      if (image)
        tint = {1, 1, 1};
      else if (spider) {
        image = Spider();
        tint = {1, 1, 1};
      } else {
        image = PixelTexture("battle_goblin");
      }
      const float height = boss ? 2.14f : spider ? 1.15f : 1.57f;
      const float a =
          std::min(.81f, height * .5f * image->getPixelsWide() / image->getPixelsHigh());
      const auto sprite = Add({{-a, 0, 0, 0, 0, 1, 0, 1},
                               {a, 0, 0, 0, 0, 1, 1, 1},
                               {a, height, 0, 0, 0, 1, 1, 0},
                               {-a, height, 0, 0, 0, 1, 0, 0}},
                              {0, 1, 2, 0, 2, 3}, image, tint, 1);
      const Vec3 foot(f.foot.x, ground_.Ground(f.foot), -f.foot.y);
      sprite.node->setPosition3D(foot);
      std::vector<Vertex> footprint;
      for (const auto& p : {Vec2(-1, -1), Vec2(1, -1), Vec2(1, 1), Vec2(-1, 1)}) {
        Vec2 q = f.foot + Vec2(p.x * .65f, p.y * .40f);
        footprint.push_back(
            {q.x, ground_.Ground(q) + .023f, -q.y, 0, 1, 0, (p.x + 1) / 2, (p.y + 1) / 2});
      }
      auto shadow = Add(footprint, {0, 1, 2, 0, 2, 3}, solid_, {.12f, .087f, .066f}, 2);
      actors_.push_back({sprite, shadow, foot, height});
    }
  }
  void Sync(const Vec3& eye, const Vec3& forward, const Vec3& right, float yaw, float time,
            const std::vector<float>& opacity) {
    for (auto& o : statics_) {
      View(o, eye, forward);
      Uniform(o.state, "u_clock", time);
    }
    for (size_t i = 0; i < actors_.size(); ++i) {
      auto& a = actors_[i];
      const float visible = i < opacity.size() ? opacity[i] : 0;
      a.mesh.node->setVisible(visible > .005f);
      a.shadow.node->setVisible(visible > .005f);
      if (visible <= .005f) continue;
      const float breath = 1.f + .023f * std::sin(time * 3.4f + i * 2);
      a.mesh.node->setRotation3D({0, yaw, 0});
      a.mesh.node->setScaleY(breath);
      Uniform(a.mesh.state, "u_origin", a.foot);
      Uniform(a.mesh.state, "u_right", right);
      Uniform(a.mesh.state, "u_breath", breath);
      Uniform(a.mesh.state, "u_opacity", visible);
      Uniform(a.shadow.state, "u_opacity", visible);
      View(a.mesh, eye, forward);
      View(a.shadow, eye, forward);
    }
  }
  float Height(size_t i) const { return actors_.at(i).height; }
  size_t size() const { return actors_.size(); }
  size_t TexturedBlockades() const { return textured_blockades_; }

 private:
  struct Prop {
    StageMesh* node;
    backend::ProgramState* state;
  };
  struct Actor {
    Prop mesh, shadow;
    Vec3 foot;
    float height;
  };
  static void View(Prop& p, const Vec3& eye, const Vec3& forward) {
    Uniform(p.state, "u_eye", eye);
    Uniform(p.state, "u_forward", forward);
  }
  Prop Add(const std::vector<Vertex>& v, const Mesh::IndexArray& i, Texture2D* texture, Vec3 tint,
           float mode) {
    auto* s = new backend::ProgramState(program_);
    s->autorelease();
    auto* node = StageMesh::Make(v, i, s, texture);
    root_->addChild(node);
    Uniform(s, "u_tint", tint);
    Uniform(s, "u_mode", mode);
    Uniform(s, "u_origin", Vec3::ZERO);
    Uniform(s, "u_breath", 1.f);
    Uniform(s, "u_opacity", 1.f);
    Uniform(s, "u_clock", 0.f);
    return {node, s};
  }
  Texture2D* Spider() {
    if (spider_) return spider_;
    constexpr std::string_view mask[] = {
        "........................", ".........#######........", "....#...#+++++++#...#...",
        "...#.#.#++oooo+++#.#.#..", "..#...##++oooo+++##...#.", "..#..#.##+++++++##.#..#.",
        ".#..#.#..########.#.#..#", ".#.#.#..##++++++##.#.#.#", "#..#.#.##o+oo+o+##.#.#..",
        "#..#..#.#ooooooo#.#..#..", "...#.#..#**++**+#..#.#..", "..#..#...#######...#..#.",
        "..#.#....#.....#....#.#.", ".#..#...............#..#", "........................",
        "........................"};
    std::vector<uint8_t> bytes;
    for (auto row : mask)
      for (char c : row) {
        const std::array<uint8_t, 4> color = c == '#'   ? std::array<uint8_t, 4>{44, 28, 39, 255}
                                             : c == '+' ? std::array<uint8_t, 4>{113, 63, 104, 255}
                                             : c == 'o' ? std::array<uint8_t, 4>{152, 94, 129, 255}
                                             : c == '*' ? std::array<uint8_t, 4>{248, 153, 77, 255}
                                                        : std::array<uint8_t, 4>{0, 0, 0, 0};
        bytes.insert(bytes.end(), color.begin(), color.end());
      }
    spider_ = new Texture2D();
    spider_->initWithData(bytes.data(), bytes.size(), backend::PixelFormat::RGBA8888, 24, 16,
                          {24, 16});
    spider_->setAliasTexParameters();
    return spider_;
  }
  const MarketModel& ground_;
  Node* root_ = nullptr;
  backend::Program* program_ = nullptr;
  Texture2D* solid_ = nullptr;
  Texture2D* spider_ = nullptr;
  size_t textured_blockades_ = 0;
  std::vector<Prop> statics_;
  std::vector<Actor> actors_;
};

// The canyon graph is playable without the in-progress Blender delivery. These
// simple, depth-tested terrain shelves use exactly the surveyed XYZ anchors.
class CanyonWorld {
 public:
  CanyonWorld(Node* owner, const exploration::ExplorationEngine& rules, float yaw)
      : root_(Node::create()),
        manifest_(streaming::LoadCanyonManifest("Assets/chunks/chunks_manifest.json", rules.config())),
        streamer_(std::move(manifest_.manifest), rules.config()),
        coverage_(streamer_.Manifest(), rules.config()), draws_(streamer_.Manifest().chunks.size()),
        ground_(rules.config()) {
    using namespace wartable;
    owner->addChild(root_);
    root_->setCameraMask(kWorld);
    for (const auto& dir : CanyonNavRoots()) if (ground_.Load(dir)) { nav_dir_=dir; break; }
    traveler_ = OptionalPixelTexture("Assets/traveler.png");
    if (!traveler_) traveler_ = FallbackActor(false);
    for (const char* path : {"Assets/traveler_zipline.png",
                             u8"../第一章河谷镇合模验收版/Assets/traveler_zipline.png"}) {
      auto* atlas = OptionalPixelTexture(path);
      if (atlas && atlas->getPixelsWide()==192 && atlas->getPixelsHigh()==200) {
        zipline_atlas_=atlas;
        break;
      }
    }
    Vec4 bounds=Vec4::ZERO;
    if (ground_.Bake().Loaded()) {
      const auto b=ground_.Bake().Bounds();
      bounds={b[0],b[1],b[2],b[3]};
    }
    renderer_=std::make_unique<CanyonRenderer>(rules.config(),traveler_,bounds);
    enum Surface { kRiver, kCliff, kSnow, kRoad, kGates, kPylons, kCable, kSurfaces };
    std::vector<std::array<Geometry, kSurfaces>> geometry(draws_.size());
    const auto& map = rules.config();
    std::vector<std::vector<canyon_mesh::Batch>> exported(draws_.size());
    for (size_t i=0;i<exported.size();++i) {
      const auto& asset=streamer_.Manifest().chunks[i].asset;
      exported[i]=canyon_mesh::Read(fs::u8path("Assets/chunks/"+asset.mesh));
    }
    // Keep open sightlines to the backdrop. A map-sized opaque floor hides
    // the distant peaks even in gaps between foreground shelves.
    const std::array<Position, 7> channel{{{-46, -3.45f, 65}, {-38, -3.45f, 45},
        {-29, -3.45f, 28}, {-24, -3.45f, 9}, {-29, -3.45f, -12},
        {-23, -3.45f, -33}, {-30, -3.45f, -62}}};
    const std::array<float, 7> width{9, 10, 8, 6, 7, 5, 2};
    auto& water = geometry[streamer_.ChunkFor(map.start)][kRiver];
    for (size_t i = 1; i < channel.size(); ++i) {
      const auto a = channel[i - 1], b = channel[i];
      water.Quad({a.x - width[i - 1], a.y, a.z}, {a.x + width[i - 1], a.y, a.z},
                 {b.x + width[i], b.y, b.z}, {b.x - width[i], b.y, b.z}, Oak);
    }
    for (size_t i = 0; i < map.nodes.size(); ++i) {
      const auto& n = map.nodes[i];
      const auto p = n.Anchor();
      auto& chunk = geometry[streamer_.ChunkFor(static_cast<int>(i))];
      const float radius = n.kind == exploration::NodeKind::kBoss ? 7.2f : 5.4f;
      const float top = p.y - .20f, bottom = -3.5f;
      for (int j = 0; j < 8; ++j) {
        const auto rim = [&](int k, float y, float r) {
          const float t = (k + i % 3 * .22f) * kPi / 4;
          return Position{p.x + r * std::cos(t), y, p.z + r * std::sin(t)};
        };
        const auto a = rim(j, top, radius), b = rim(j + 1, top, radius);
        chunk[kSnow].Face(a, p, b, Oak);
        chunk[kCliff].Quad(a, b, rim(j + 1, bottom, radius * .84f), rim(j, bottom, radius * .84f), Oak);
      }
      if (n.fortification_tier != "wild") {
        const bool main = n.fortification_tier == "main_citadel";
        const bool outpost = n.fortification_tier == "outpost";
        const float h = main ? 3.8f : outpost ? 1.8f : 2.65f;
        for (float side : {-1.f, 1.f})
          chunk[kGates].Box(p.x + side * 1.65f, p.y, p.z - 2.65f, 1.1f, h, 1.1f, Oak);
        if (!outpost) chunk[kGates].Box(p.x, p.y + h - .65f, p.z - 2.65f, 3.2f, .6f, .65f, Oak);
      }
    }
    const auto ribbon = [](Geometry& g, Vec3 a, Vec3 b, float width) {
      Vec3 side(b.z - a.z, 0, a.x - b.x);
      if (side.lengthSquared() < .00001f) return;
      side.normalize();
      side *= width;
      g.Quad(Pos(a - side), Pos(b - side), Pos(b + side), Pos(a + side), Oak);
    };
    for (size_t i = 0; i < map.edges.size(); ++i) {
      const auto& e = map.edges[i];
      const auto a = Vec(map.nodes[e.from].Anchor()), b = Vec(map.nodes[e.to].Anchor());
      auto& from = geometry[streamer_.ChunkFor(e.from)];
      auto& to = geometry[streamer_.ChunkFor(e.to)];
      if (e.IsCable()) {
        using namespace exploration::presentation;
        const auto cable=CableFor(map,e.from,e.to);
        const Vec3 launch=Vec(cable.launch), arrival=Vec(cable.arrival);
        const auto along=(arrival-launch).getNormalized();
        const float length=launch.distance(arrival);
        bool replaced=false;
        // The legacy export merges objects by material. Identify the
        // exact .113 m tube by its two terminal rings, not by terrain bounds.
        if (cable.surveyed) for (auto& chunk : exported) for (auto& batch : chunk) {
          const auto& name=batch.material.name;
          if (name.compare(0,10,"iron_chain")!=0 && name.compare(0,8,"cutstone")!=0) continue;
          auto& tris=batch.tris;
          const auto remove=std::remove_if(tris.begin(),tris.end(),[&](const Triangle& tri) {
            float low=length, high=0;
            for (const auto& v : tri) {
              const Vec3 d=Vec(v.p)-launch;
              const float t=d.dot(along);
              if (std::min(std::abs(t),std::abs(t-length))>.008f ||
                  std::abs((d-t*along).length()-.113f)>.003f) return false;
              low=std::min(low,t); high=std::max(high,t);
            }
            if (high-low<length*.99f) return false;
            replaced=true;
            return true;
          });
          tris.erase(remove,tris.end());
        }
        if (replaced) {
          const bool upper=map.nodes[e.from].key=="upper_trestle";
          const auto centre=launch.lerp(arrival,upper ? .57f : .48f);
          Vec3 axis(along.x,0,along.z);
          axis.normalize();
          const Vec3 side(-axis.z,0,axis.x);
          // Also suppress the obsolete parked trolley baked into midair
          // on those legacy spans. Leave both towers and their props intact.
          for (auto& chunk : exported) for (auto& batch : chunk) {
            auto& tris=batch.tris;
            tris.erase(std::remove_if(tris.begin(),tris.end(),[&](const Triangle& tri) {
              return std::all_of(tri.begin(),tri.end(),[&](const Corner& v) {
                const auto d=Vec(v.p)-centre;
                return std::abs(d.dot(axis))<1.36f && std::abs(d.dot(side))<.78f &&
                       d.y> -1.88f && d.y<.58f;
              });
            }),tris.end());
          }
        }
        const Vec3 height(0, 2.15f, 0);
        const auto pylon = [&](Vec3 p, Geometry& pylons) {
          pylons.Box(p.x - .45f, p.y, p.z, .14f, height.y, .14f, Oak);
          pylons.Box(p.x + .45f, p.y, p.z, .14f, height.y, .14f, Oak);
          pylons.Box(p.x, p.y + height.y - .10f, p.z, 1.05f, .16f, .16f, Oak);
        };
        if (rules.blocked()[i]) continue;
        pylon(launch-height, from[kPylons]);
        pylon(arrival-height, to[kPylons]);
        const bool fallback=exported[streamer_.ChunkFor(e.from)].empty() &&
                            exported[streamer_.ChunkFor(e.to)].empty();
        if (!fallback && !replaced) continue;
        const Vec3 side(-along.z,0,along.x);
        const auto ring=[&](float u,int i) {
          const auto forward=Vec(CableTangent(cable,u)).getNormalized();
          const auto across=side.getNormalized();
          Vec3 up;
          Vec3::cross(across,forward,&up);
          const float theta=2*wartable::kPi*i/12;
          return Pos(Vec(CablePoint(cable,u))+.113f*(across*std::cos(theta)+up*std::sin(theta)));
        };
        for (int k=0;k<48;++k) for (int i=0;i<12;++i) {
          const float u=k/48.f, v=(k+1)/48.f;
          (k<24 ? from : to)[kCable].Quad(ring(u,i),ring(v,i),ring(v,i+1),ring(u,i+1),Iron);
        }
      } else {
        const auto points = canyon_mesh::WalkSurface::Road(map,e.from,e.to);
        for (size_t j = 1; j < points.size(); ++j) {
          const auto p = Vec(points[j - 1]) - Vec3(0, .015f, 0);
          const auto q = Vec(points[j]) - Vec3(0, .015f, 0);
          const float w=canyon_mesh::WalkSurface::CorridorWidth(map,e)+.21f;
          if (&from == &to || 2 * j < points.size()) ribbon(from[kRoad], p, q, w);
          else if (2 * j > points.size()) ribbon(to[kRoad], p, q, w);
          else {
            const auto middle = p.lerp(q, .5f);
            ribbon(from[kRoad], p, middle, w);
            ribbon(to[kRoad], middle, q, w);
          }
        }
      }
    }
    // One palette batch per chunk, plus authored terrain if present. Warm GPU
    // buffers here, never during a walk or in a zipline frame.
    constexpr unsigned char palette[] = {59,140,189,255, 133,171,209,255, 219,240,255,255,
        153,158,173,255, 79,92,110,255, 64,110,143,255, 74,91,110,255};
    auto* colors = new Texture2D;
    colors->autorelease();
    if (!colors->initWithData(palette, sizeof(palette), backend::PixelFormat::RGBA8888,
                              kSurfaces, 1, {kSurfaces, 1}))
      throw std::runtime_error("Cannot allocate canyon terrain palette");
    colors->setAliasTexParameters();
    // The export ships a common foliage swatch as well as the three cards.
    // Keep it warm for packages which supply a pine card without its PNG.
    if (CanyonTexture("pine_foliage.png")) used_textures_.insert("pine_foliage.png");
    for (size_t i = 0; i < draws_.size(); ++i) {
      auto& draw = draws_[i];
      draw.root = Node::create();
      root_->addChild(draw.root);
      auto& batches=exported[i];
      for (const auto& batch : batches)
        if (batch.material.alpha == canyon_mesh::Alpha::Opaque &&
            batch.material.texture != "glacier_water.png")
          for (const auto& tri : batch.tris) ground_.Add(tri);
      SmoothCanyonSnow(batches);
      const auto authored = renderer_->DrawObj(draw.root, batches, false, used_textures_);
      if (authored.triangles) {
        ++authored_chunks_;
        draw.calls = authored.draws;
        for (int node : streamer_.Manifest().chunks[i].nodes) ground_.MarkAuthored(node);
      }
      size_t procedural=0;
      for (int j=0;j<kSurfaces;++j) {
        // Exported geometry owns the surveyed roads, towers, and cables.
        if (authored.triangles && j!=kCable) continue;
        auto& batch=geometry[i][j].tris;
        if (batch.empty()) continue;
        for (auto& tri : batch) for (auto& v : tri) v.uv={(j+.5f)/kSurfaces,.5f};
        draw.calls+=renderer_->Make(draw.root,batch,colors,
                                    j==kSnow ? CanyonRenderer::Snow : CanyonRenderer::Ground,
                                    {1,1,1,1},false,j!=kRiver && j!=kCable).draws;
        procedural+=batch.size();
      }
      draw.root->setCameraMask(kWorld, true);
      streamer_.SetChunkTriangleCount(i, procedural + authored.triangles);
      authored_triangles_ += authored.triangles;
    }
    for (const auto& portal : rules.blocked_boundary_portals()) {
      const auto& e=map.edges[portal.edge];
      if (!e.IsCable()) AddBlockade(portal,ground_.Boundary(portal.edge,e.to==portal.open_node));
    }
    backdrop_ = std::make_unique<BackdropCardLayer>(root_, *renderer_,
        streamer_.Manifest().backdrop_cards.mesh,
        TownCameraPose{{}, yaw, 24, CanyonCameraRig::kFollowDistance}, used_textures_);
    streamer_.SetBackdropTriangleCount(backdrop_->TriangleCount());
    hero_ = Actor(traveler_, {1, 1, 1, 1}, true).root;
    hero_mesh_=static_cast<StageMesh*>(hero_->getChildren().front());
    renderer_->AttachTravelerXRay(hero_mesh_);
    MakeHanger();
    hanger_->setVisible(false);
    if (!rules.scenic_roam()) {
      auto* boss_image = OptionalPixelTexture("Assets/enemies/VALLEY_BARLOK.png");
      foe_image_ = OptionalPixelTexture("Assets/battle_goblin.png");
      if (!foe_image_) foe_image_ = FallbackActor(true);
      pursuer_ = Actor(boss_image ? boss_image : foe_image_, {1, .72f, .66f, 1}).root;
      HidePursuer();
    }
    renderer_->Finish(map);
    UpdateForLocation(rules.current());
  }

  void UpdateForLocation(int current, std::optional<int> target = std::nullopt) {
    streamer_.UpdateForLocation(current, target);
    for (size_t i = 0; i < draws_.size(); ++i)
      draws_[i].root->setVisible(streamer_.State(i) == streaming::ChunkState::kLoadedVisible);
  }
  void UpdateForView(int current, Vec3 hero, const TownCameraPose& pose) {
    streamer_.UpdateForLocation(current);
    for (size_t i = 0; i < draws_.size(); ++i)
      draws_[i].root->setVisible(streamer_.State(i) == streaming::ChunkState::kLoadedVisible ||
                                 coverage_.Contains(i, wartable::Pos(hero), wartable::Pos(pose.target)));
  }
  void EnableHeroXRay(bool enabled) { hero_mesh_->EnableXRay(enabled); }
  bool UsingZiplineAtlas() const { return using_zipline_atlas_; }
  Vec2 HeroFrame() const { return frame_; }
  Node* MakeOcclusionProbe() {
    auto quad=wartable::Quad(true);
    for (auto& tri : quad.tris) for (auto& v : tri) {
      v.p.x*=3.4f;
      v.p.y*=3.4f;
    }
    return renderer_->Make(root_,quad.tris,renderer_->White(),CanyonRenderer::Backdrop,
                           {.29f,.34f,.42f,1},true).root;
  }
  const streaming::ChunkStreamer& Streaming() const { return streamer_; }
  auto LocalStep(int node, Vec3 from, Vec3 target) const {
    return ground_.Step(node, wartable::Pos(from), wartable::Pos(target));
  }
  float MaxStride() const { return ground_.MaxStride(); }
  Vec3 Spawn(int node) const { return wartable::Vec(ground_.Anchor(node)); }
  const canyon_mesh::WalkSurface& Navigation() const { return ground_; }
  const CanyonRenderer& RendererState() const { return *renderer_; }
  const std::string* BlockedAt(int node, Vec3 from, Vec3 to) const {
    for (const auto& b : barriers_) {
      if (b.from!=node) continue;
      const auto heading=wartable::Vec(b.gate.direction), p=wartable::Vec(b.gate.foot);
      const Vec3 delta=to-p;
      if (std::abs(delta.y)>1.05f) continue;
      const float axis=delta.dot(heading), side=delta.x*heading.z-delta.z*heading.x;
      if (axis>-.49f && axis<.72f && std::abs(side)<b.gate.half_width+.22f &&
          axis>(from-p).dot(heading)+.00001f) return &b.reason;
    }
    return nullptr;
  }
  bool UsesRealAssets() const {
    return manifest_.external && authored_chunks_ == streamer_.Manifest().chunks.size() &&
           backdrop_->HasExternalMesh() && !used_textures_.empty();
  }
  size_t ChunkDrawCalls(bool active_only) const {
    size_t count = backdrop_->DrawCalls();
    for (const auto& d : draws_)
      if (!active_only || d.root->isVisible()) count += d.calls;
    return count;
  }
  bool VisibilityMatchesStreaming() const {
    for (size_t i = 0; i < draws_.size(); ++i)
      if (draws_[i].root->isVisible() != (streamer_.State(i) == streaming::ChunkState::kLoadedVisible))
        return false;
    return true;
  }
  void DescribeAssets(std::ostream& out) const {
    out << "manifest=" << (manifest_.external ? "external" : "fallback")
        << " authored_chunks=" << authored_chunks_
        << " authored_triangles=" << authored_triangles_
        << " authored_backdrop=" << backdrop_->HasExternalMesh()
        << " textures=" << used_textures_.size()
        << " external_texture=" << backdrop_->HasExternalTexture()
        << " navigation=" << (nav_dir_.empty() ? "survey-corridors" : nav_dir_.generic_u8string())
        << " lights=" << renderer_->LightCount()
        << " authored_lights=" << renderer_->AuthoredLights()
        << " floorAO=" << renderer_->HasFloorAO()
        << " shadow_pixels=" << renderer_->ShadowPixels();
    if (!manifest_.diagnostic.empty()) out << " (" << manifest_.diagnostic << ')';
    out << '\n';
  }

  Vec3 Hero(Vec3 p,float yaw,float lean,int row,int frame,
                 const std::optional<exploration::presentation::SlideFrame>& slide) {
    using namespace exploration::presentation;
    using_zipline_atlas_=slide && zipline_atlas_;
    bool mirror=false;
    hanger_->setVisible(bool(slide));
    grip_->setVisible(bool(slide));
    trails_->setVisible(slide && slide->speed_norm>.25f);
    hero_->setScaleY(slide ? 1-.12f*slide->landing : 1.f);
    Vec3 attached_grip;
    if (slide) {
      const Vec3 dir=wartable::Vec(slide->tangent).getNormalized();
      const Vec3 contact=wartable::Vec(slide->pulley);
      const float pitch=std::asin(dir.y), heading=std::atan2(-dir.z,dir.x);
      const Vec3 right(std::cos(CC_DEGREES_TO_RADIANS(yaw)),0,-std::sin(CC_DEGREES_TO_RADIANS(yaw)));
      const float screen=std::clamp(dir.dot(right)/std::max(.001f,std::cos(pitch)),-1.f,1.f);
      const auto cel=ZiplineAtlas(*slide, screen>=0);
      row=using_zipline_atlas_ ? cel.row : screen<0 ? 1 : 2;
      frame=cel.column;
      mirror=using_zipline_atlas_ && cel.mirror;
      lean=-screen*slide->lean;
      const auto rotation=Quaternion(Vec3::UNIT_Y,heading)*Quaternion(Vec3::UNIT_Z,pitch);
      Vec3 up;
      Mat4 hanger_rotation;
      Mat4::createRotation(rotation, &hanger_rotation);
      hanger_rotation.transformVector(Vec3::UNIT_Y, &up);
      // Offset the axle so the root of the wheel groove is tangent to the cable.
      hanger_->setPosition3D(contact+up*(.096f+.113f));
      hanger_->setRotationQuat(rotation);
      const Vec3 foot=wartable::Vec(slide->foot);
      attached_grip=slide->gripping ? contact.lerp(foot,kGripDrop/(kGripDrop+kHandHeight))
                                     : contact-Vec3(0,kGripDrop,0);
      Pose(grip_,attached_grip,yaw,slide->gripping ? lean : 0.f);
      if (trails_->isVisible()) {
        trails_->setPosition3D(contact);
        trails_->setRotationQuat(rotation);
        trails_->setScale(.68f+.36f*slide->speed_norm);
      }
    }
    Pose(hero_,p,yaw,lean);
    if (slide && slide->gripping) {
      // Anchor the actual transformed sprite (including yaw and roll) at
      // the bar's silver ring rather than approximating with a world axis.
      Vec3 hands;
      hero_->getNodeToParentTransform().transformVector(Vec3(0,kHandHeight,0),&hands);
      p=attached_grip-hands;
      hero_->setPosition3D(p);
    }
    frame_={float(frame),float(row)};
    renderer_->TravelerFrame(hero_mesh_,using_zipline_atlas_ ? zipline_atlas_ : traveler_,frame_,mirror);
    return p;
  }
  void Pursuer(Vec3 p, float yaw, float lean = 0) const {
    pursuer_->setVisible(true);
    Pose(pursuer_, p, yaw, lean);
  }
  void HidePursuer() const { if (pursuer_) pursuer_->setVisible(false); }
  void Foes(const act::Fight& fight, Vec3 ground, float yaw) {
    while (foes_.size() < fight.foes.size())
      foes_.push_back(Actor(foe_image_, {1, .84f, .75f, 1}).root);
    for (size_t i = 0; i < foes_.size(); ++i) {
      const bool alive = i < fight.foes.size() && fight.foes[i].Alive();
      foes_[i]->setVisible(alive);
      if (alive) Pose(foes_[i], FoePosition(ground, i, fight.foes.size()), yaw, 0);
    }
  }
  void HideFoes() const {
    for (auto* foe : foes_) foe->setVisible(false);
  }
  static Vec3 FoePosition(Vec3 ground, size_t i, size_t count) {
    return ground + Vec3((float(i) - (count - 1) * .5f) * 2.f + 1.f, 0, -2.f);
  }
  void Light(const TownCameraPose& pose, Vec3 eye, Vec3 feet, float time, bool airborne,
             bool practicals = true) {
    backdrop_->Follow(pose, eye);
    renderer_->Sync(eye,-pose.Back(),pose.Right(),feet,frame_,time,!airborne,practicals);
  }

 private:
  void MakeHanger() {
    using namespace wartable;
    std::vector<uint8_t> pixels;
    for (const auto color : kPalette) {
      for (int shift : {16,8,0}) pixels.push_back(uint8_t(color>>shift));
      pixels.push_back(255);
    }
    // Geometry convention is local X along the cable and Z through the axle.
    auto* palette=Texture(static_cast<int>(kPalette.size()),1,pixels,true);
    Geometry pulley, grip;
    const float z[]={-.174f,-.144f,-.113f,-.073f,.073f,.113f,.144f,.174f};
    const float radii[]={.20f,.20f,.168f,.096f,.096f,.168f,.20f,.20f};
    for (int j=1;j<8;++j) for (int i=0;i<18;++i) {
      const auto at=[&](int ring,int k) {
        const float a=2*wartable::kPi*k/18;
        return Position{radii[ring]*std::cos(a),radii[ring]*std::sin(a),z[ring]};
      };
      pulley.Quad(at(j-1,i),at(j-1,i+1),at(j,i+1),at(j,i),j==4 ? Iron : Slate);
      if (j==1) pulley.Face({0,0,z[0]},at(0,i+1),at(0,i),Iron);
      if (j==7) pulley.Face({0,0,z[7]},at(7,i),at(7,i+1),Iron);
    }
    for (float side : {-1.f,1.f}) {
      pulley.Beam({-.165f,.05f,side*.19f},{0,-.27f,side*.12f},.048f,Iron);
      pulley.Beam({.165f,.05f,side*.19f},{0,-.27f,side*.12f},.048f,Iron);
      pulley.Beam({0,-.27f,side*.12f},{0,-.31f,0},.039f,Iron);
      pulley.Box(0,-.047f,side*.183f,.093f,.094f,.045f,Brass);
    }
    for (int i=0;i<10;++i) {
      const auto at=[](int j) {
        const float a=2*wartable::kPi*j/10;
        return Position{.046f*std::cos(a),.074f+.074f*std::sin(a),0};
      };
      grip.Beam(at(i),at(i+1),.031f,Iron);
    }
    hanger_=renderer_->Make(root_,pulley.tris,palette,CanyonRenderer::Ground,{1,1,1,1},true).root;
    grip_=renderer_->Make(root_,grip.tris,palette,CanyonRenderer::Ground,{1,1,1,1},true).root;
    // One resident batch. Seeds travel in the vertex data and the winter
    // shader stretches these quads without another texture or CPU upload.
    Geometry streaks;
    for (int i=0;i<23;++i) {
      const Position seed{float(i),i<9 ? 0.f : 1.f,0};
      const Corner a{{},seed,{0,0}}, b{{},seed,{1,0}}, c{{},seed,{1,1}}, d{{},seed,{0,1}};
      streaks.tris.push_back({a,b,c});
      streaks.tris.push_back({a,c,d});
    }
    trails_=renderer_->Make(root_,streaks.tris,nullptr,CanyonRenderer::CableTrail,{1,1,1,1},true).root;
    grip_->setVisible(false);
    trails_->setVisible(false);
  }
  struct Barrier { int from; canyon_mesh::WalkSurface::Gate gate; std::string reason; };
  void AddBlockade(const exploration::BlockedBoundaryPortal& portal, canyon_mesh::WalkSurface::Gate gate) {
    using namespace wartable;
    const Vec3 p=Vec(gate.foot), f=Vec(gate.direction);
    if (f.lengthSquared()<.001f) return;
    barriers_.push_back({portal.open_node,gate,portal.reason});
    const Vec3 side(f.z,0,-f.x);
    const float w=gate.half_width;
    Geometry wood, metal;
    for (float x : {-w,-w*.33f,w*.33f,w}) {
      wood.Box(x,-.13f,0,.13f,1.36f,.20f,Oak);
      wood.Box(x,.95f,-.17f,.13f,.29f,.18f,Oak);
    }
    wood.Box(0,.22f,0,w*2+.17f,.20f,.26f,Oak);
    wood.Box(0,.72f,-.08f,w*2+.17f,.14f,.24f,Oak);
    for (float x : {-w,0.f,w}) metal.Box(x,.69f,.05f,.095f,.22f,.12f,Oak);
    const auto fit=[&](Geometry& g,CanyonRenderer::Kind kind,const char* material,Vec4 tint) {
      for (auto& tri:g.tris) for (auto& v:tri) {
        v.p=Pos(p+side*v.p.x+Vec3(0,v.p.y,0)+f*v.p.z);
        v.n=Pos(side*v.n.x+Vec3(0,v.n.y,0)+f*v.n.z);
      }
      auto& chunk=draws_[streamer_.ChunkFor(portal.open_node)];
      chunk.calls+=renderer_->Make(chunk.root,g.tris,CanyonTexture(material,true),kind,tint,false,true).draws;
    };
    fit(wood,CanyonRenderer::Ground,"cliff_timber.png",{.64f,.54f,.44f,1});
    fit(metal,CanyonRenderer::Ground,"iron_chain.png",{.59f,.63f,.70f,1});
  }
  static Texture2D* FallbackActor(bool foe) {
    const int frames = foe ? 1 : 4, side = 24, size = side * frames;
    std::vector<unsigned char> pixels(size * size * 4, 0);
    for (int r = 0; r < frames; ++r)
      for (int f = 0; f < frames; ++f)
        for (int y = 3; y < 23; ++y)
          for (int x = 3; x < 21; ++x) {
            const int dx = x - 12;
            const bool face = y > 5 && y < 11 && std::abs(dx) < 4;
            const bool hood = y < 10 && std::abs(dx) < (y < 5 ? 3 : 5);
            const bool cloak = y >= 10 && y < 19 && std::abs(dx) < (y - 8) / 2 + 3;
            const bool boot = y >= 19 && (std::abs(dx - 3) < 2 || std::abs(dx + 3) < 2) &&
                              y + (dx > 0 ? f % 2 : (f / 2) % 2) < 23;
            if (!face && !hood && !cloak && !boot) continue;
            const auto i = ((r * side + y) * size + f * side + x) * 4;
            pixels[i] = face ? 233 : foe ? 87 : cloak ? 134 : 43;
            pixels[i + 1] = face ? 177 : foe ? 136 : cloak ? 73 + x * 3 : 55;
            pixels[i + 2] = face ? 129 : foe ? 67 : cloak ? 79 + x * 4 : 76;
            pixels[i + 3] = 255;
          }
    return wartable::Texture(size, size, pixels, true);
  }
  CanyonRenderer::Model Actor(Texture2D* image, Vec4 tint, bool atlas = false) {
    auto g = wartable::Quad(true);
    for (auto& t : g.tris)
      for (auto& v : t) {
        v.p.x *= atlas ? kActorWidth : 1.85f;
        v.p.y = atlas ? (v.p.y + .5f) * kActorHeight - kPivotDrop : (v.p.y + .5f) * 2.05f;
      }
    return renderer_->Make(root_,g.tris,image,atlas ? CanyonRenderer::Traveler : CanyonRenderer::Actor,
                           tint,true);
  }
  static void Pose(Node* figure, Vec3 p, float yaw, float lean) {
    figure->setPosition3D(p);
    figure->setRotation3D({0, yaw, lean});
  }
  Node* root_;
  streaming::ManifestLoad manifest_;
  streaming::ChunkStreamer streamer_;
  streaming::ChunkViewCoverage coverage_;
  struct DrawChunk { Node* root = nullptr; size_t calls = 0; };
  std::vector<DrawChunk> draws_;
  canyon_mesh::WalkSurface ground_;
  std::unique_ptr<BackdropCardLayer> backdrop_;
  size_t authored_chunks_ = 0, authored_triangles_ = 0;
  std::unordered_set<std::string> used_textures_;
  std::unique_ptr<CanyonRenderer> renderer_;
  std::vector<Barrier> barriers_;
  Vec2 frame_;
  fs::path nav_dir_;
  Texture2D* foe_image_ = nullptr;
  Texture2D *traveler_=nullptr, *zipline_atlas_=nullptr;
  StageMesh* hero_mesh_=nullptr;
  bool using_zipline_atlas_=false;
  Node *hero_, *hanger_, *grip_, *trails_;
  Node* pursuer_ = nullptr;
  std::vector<Node*> foes_;
};
}  // namespace market
