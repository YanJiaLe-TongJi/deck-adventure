#pragma once

#include "chapter_nav.h"
#include "portal_palette.h"
#include "canyon_obj.h"
#include "exploration_motion.h"
#include "town_hud.h"
#include "wartable_manifest.h"
#include "wartable_ray.h"
#include "wartable_render.h"
#include "wartable_routes.h"
#include "wartable_weather.h"
#include "view/zipline_presentation.h"

namespace market {
class WarTable {
 public:
  WarTable(Node* owner, const Chapter& chapter, bool external_assets, ChapterProfile profile,
           std::string asset_root = wartable::kAssetRoot, std::string fallback_root = {})
      : chapter_(chapter), profile_(profile), workshop_(lamps_, external_assets) {
    workshop_.AssetRoot(std::move(asset_root), std::move(fallback_root));
    camera_ = Camera::createPerspective(36, kWidth / kHeight, .16f, 32);
    camera_->setCameraFlag(CameraFlag::USER2);
    camera_->setDepth(-2);
    camera_->setBackgroundBrush(CameraBackgroundBrush::createDepthBrush(1.f));
    owner->addChild(camera_);
    world_ = Layer(owner, wartable::kMask);
    hud_ = Layer(owner, kUI, 21);
    hud_->setCascadeOpacityEnabled(true);
    Close();
  }
  bool Visible() const { return world_->isVisible(); }
  bool Intro() const { return sequence_.Intro(); }
  float Angle() const { return sequence_.Current().angle; }
  float Unfold() const { return sequence_.Current().unfold; }
  float UnrollX() const { return lamps_.unroll_x; }
  float RollerX(int index) const { return rolls_[index].root->getPosition3D().x; }
  Vec3 Eye() const { return lamps_.eye; }
  void Skip() {
    sequence_.Skip();
    UpdateShot();
  }
  void Rotate() {
    sequence_.Toggle();
    UpdateShot();
  }
  int HoveredNode() const { return selection_.node; }
  int HoveredBlockade() const { return selection_.zone; }
  const wartable::IntelCard& Card() const { return intel_card_; }
  bool UsesScrollArt() const { return sheet_.art; }
  int CloudArtVariants() const { return mist_art_count_; }
  size_t TexturedMiniatures() const { return textured_landmarks_; }
  size_t IndependentMiniatures() const { return independent_landmarks_; }
  size_t AuthoredPositions() const { return authored_positions_; }
  bool Cold() const { return lamps_.cold > .5f; }
  bool Forge() const { return lamps_.forge > .5f; }
  size_t FogBuilds() const { return fog_builds_; }
  size_t PortalCount() const {
    return std::count_if(routes_.begin(), routes_.end(),
                         [](const auto& r) { return r.Teleport(); });
  }
  size_t CartCount() const {
    return std::count_if(routes_.begin(),routes_.end(),[](const auto& r){return r.minecart;});
  }
  // Clearance at the socket's projected height, in tabletop metres.
  float OtherPortalClearance(int node) const {
    const auto eye = lamps_.eye;
    auto pin = nodes_.at(node).pin;
    pin.y += .06f;
    float result = wartable::kWidth;
    for (size_t i = 0; i < routes_.size(); ++i) {
      const auto& route = routes_[i];
      if ((!route.Teleport() && !route.minecart) || route.from == node || route.to == node) continue;
      for (auto p : route_ink_[i].curve) {
        const float t = (pin.y - p.y) / (p.y - eye.y);
        p.x += t * (p.x - eye.x);
        p.z += t * (p.z - eye.z);
        result = std::min(result, wartable::PlanarDistance(p, pin));
      }
    }
    return result;
  }
  size_t WeatherCount() const { return weather_.Count(); }
  float WeatherTime() const { return weather_.Time(); }
  bool QuickMove() const { return quick_move_; }
  bool Hopping() const { return hop_from_.has_value(); }
  Vec3 TravelerPosition() const { return traveler_->getPosition3D(); }
  size_t DispersingClouds() const {
    return std::count_if(clouds_.begin(), clouds_.end(), [](const auto& c) { return c.dispersing; });
  }
  static Vec2 QuickButtonCenter() { return {692, 516}; }
  void ToggleQuickMove(const Place& place) {
    if (Hopping()) return;
    quick_move_ = !quick_move_;
    selection_ = {};
    BuildHud(place, run_ ? &*run_->exploration : nullptr);
    DrawRoutes();
  }
  void Hop(const Place& place, const act::Run& run, float now, bool cable) {
    const Vec3 start = TravelerPosition();
    const int destination = chapter_.Id(place.id);
    hop_portal_ = false;
    std::vector<Position> special_curve;
    for (size_t i = 0; i < routes_.size(); ++i) {
      const auto& route = routes_[i];
      const bool forward = route.from == chapter_now_ && route.to == destination;
      const bool reverse = route.to == chapter_now_ && route.from == destination;
      if ((forward && cable && route.cable) || ((route.Teleport() || route.minecart) && (forward || (reverse && !route.directed)))) {
        hop_portal_ = route.Teleport() || route.minecart;
        special_curve = route_ink_[i].curve;
        if (reverse) std::reverse(special_curve.begin(), special_curve.end());
        break;
      }
    }
    // A hop changes intelligence, not the equipped table. Keep the OBJ,
    // landmark and weather buffers resident while updating the rule layer.
    run_ = &run;
    const auto& rules = *run.exploration;
    chapter_now_ = destination;
    legal_ = rules.GetLegalMoves();
    selection_ = {};
    intel_card_ = {};
    have_cursor_ = false;
    std::vector<bool> revealed(nodes_.size(), false);
    for (size_t i = 0; i < nodes_.size(); ++i) {
      if (nodes_[i].closed || seen_[i] || rules.visibility().empty() ||
          rules.visibility()[i] == exploration::VisibilityState::kUnseen) continue;
      seen_[i] = revealed[i] = true;
      models_[i].mini.Conceal(false);
      BuildSightMarks(static_cast<int>(i), &rules);
    }
    for (auto& cloud : clouds_) cloud.dispersing = revealed[cloud.node];
    BuildFogStencil();
    routes_ = wartable::Routes(*cfg_, nodes_, &rules, chapter_now_, legal_, run.path);
    route_ink_ = wartable::RouteLines(routes_, nodes_, zone_picks_, rail_guides_);
    DrawRoutes();
    BuildHud(place, &rules);
    clear_begin_ = hop_begin_ = now;
    hop_from_ = start;
    hop_cable_ = cable;
    hop_curve_ = std::move(special_curve);
    const auto pin = nodes_[chapter_now_].pin;
    traveler_home_ = {pin.x + .115f, wartable::kGround, pin.z + .067f};
    traveler_->setPosition3D(start);
  }
  bool UsesDisasterArt(int zone) const {
    for (const auto& z : disasters_)
      if (z.pick.id == zone) return z.mini.art;
    return false;
  }
  Vec2 BlockadeCentre(int zone) const {
    for (const auto& z : disasters_)
      if (z.pick.id == zone) return camera_->projectGL(wartable::Vec(z.pick.anchor));
    return Vec2::ZERO;
  }
  Vec2 Pin(const std::string& key) const {
    return camera_->projectGL(wartable::Vec(nodes_[chapter_.Id(key)].pin));
  }
  void Close() {
    camera_->setVisible(false);
    world_->setVisible(false);
    hud_->setVisible(false);
  }
  void Prepare(const Place& place, const act::Run* run) {
    run_ = run;
    const auto* rules = run ? &*run->exploration : nullptr;
    cfg_ = rules ? &rules->config() : profile_.Map().get();
    if (!furniture_) {
      if (cfg_->id != profile_.Map()->id) throw std::runtime_error("War table chapter mismatch");
      lamps_.cold = profile_.kind == ChapterKind::kGlacierCanyon ? 1.f : 0.f;
      lamps_.forge = wartable::ForgeTheme(profile_.table_theme) ? 1.f : 0.f;
      BuildTable();
    }
    const bool same =
        run_ && previous_seed_ && *previous_seed_ == run_->seed && chapter_id_ == cfg_->id;
    previous_seed_ = run_ ? std::make_optional(run_->seed) : std::nullopt;
    chapter_id_ = cfg_->id;
    selection_ = {};
    intel_card_ = {};
    have_cursor_ = false;
    chapter_now_ = chapter_.Id(place.id);
    legal_ = rules ? rules->GetLegalMoves() : std::vector<int>{};
    if (!rules)
      for (const auto& exit : place.exits) legal_.push_back(chapter_.Id(exit.to));
    const auto previously = std::move(seen_);
    seen_.assign(cfg_->nodes.size(), false);
    nodes_.assign(cfg_->nodes.size(), {});
    models_.assign(cfg_->nodes.size(), {});
    zone_picks_.clear();
    disasters_.clear();
    clouds_.clear();
    route_ink_.clear();
    lamps_.holes = wartable::Lamps{}.holes;
    content_->removeAllChildren();
    hop_from_.reset();
    hop_curve_.clear();
    routes_layer_ = Layer(content_, wartable::kMask);
    independent_landmarks_ = textured_landmarks_ = authored_positions_ = 0;
    std::unordered_set<std::string> unique_landmarks;
    for (size_t i = 0; i < nodes_.size(); ++i) {
      auto& n = nodes_[i];
      const auto& key = cfg_->nodes[i].key;
      const auto pin = chapter_.places.at(key).pin;
      const auto& map_node = cfg_->nodes[i];
      const auto* layout = map_node.map_pin ? nullptr : wartable::DefaultLandmark(key);
      const auto it = landmark_overrides_.find(key);
      const auto* manifest = it == landmark_overrides_.end() ? nullptr : &it->second;
      n.pin = map_node.map_pin ? wartable::World(*map_node.map_pin)
              : layout        ? Position{layout->x, wartable::kGround, layout->z}
                              : wartable::World({pin.x, pin.y});
      if (layout) n.base_radius = layout->radius;
      if (manifest && manifest->position) {
        n.pin = *manifest->position;
        ++authored_positions_;
      }
      if (manifest && manifest->radius) n.base_radius = *manifest->radius;
      n.closed = rules && rules->blocked_nodes()[i];
      seen_[i] = !n.closed && (!rules || rules->visibility().empty() ||
                               rules->visibility()[i] != exploration::VisibilityState::kUnseen);
      auto& model = models_[i];
      model.family = layout ? std::string(layout->family)
                     : map_node.fortification_tier == "main_citadel" ? "northgate"
                     : map_node.fortification_tier == "aux_gate"     ? "twin_gate"
                     : map_node.fortification_tier == "outpost"      ? "watchtower"
                                                                     : "crossroads";
      const std::string preferred = layout ? std::string(layout->preferred) : model.family;
      if (Cold()) {
        const bool cable = std::any_of(cfg_->edges.begin(), cfg_->edges.end(), [&](const auto& e) {
          return e.IsCable() && (e.from == static_cast<int>(i) || e.to == static_cast<int>(i));
        });
        model.family = map_node.fortification_tier == "main_citadel" ||
                               key == "east_iron_gate" || key == "west_shrine"
                           ? "trifort" : cable ? "zipline_pylon" : "glacier_peak";
      }
      const auto try_obj = [&](const std::string& name, const std::string& albedo = {}) {
        const std::string stem = "landmarks/" + name;
        const std::string texture = albedo.empty() ? stem + ".png" : "landmarks/" + albedo + ".png";
        if (!workshop_.HasMesh(stem, texture)) return false;
        model.stem = stem;
        model.texture = texture;
        if (unique_landmarks.insert(stem).second) {
          ++independent_landmarks_;
          textured_landmarks_ += workshop_.HasTexture(stem, texture);
        }
        return true;
      };
      // Old manifests named the shared family. A newly published independent
      // model takes precedence over that old alias, but keep explicit new names.
      if (!(manifest && !manifest->model.empty() && manifest->model != model.family &&
            try_obj(manifest->model, manifest->texture)) &&
          !((Cold() || Forge()) && try_obj(key)) &&
          !try_obj(preferred, manifest && manifest->model == preferred ? manifest->texture : ""))
        try_obj(model.family, manifest && manifest->model == model.family ? manifest->texture : "");
      model.yaw = manifest && manifest->yaw ? *manifest->yaw : (int(i) % 5 - 2) * 7.f;
      if (!n.closed) BuildNode(static_cast<int>(i), rules);
    }
    if (rules)
      for (int id : rules->selected_zones()) BuildDisaster(id, cfg_->blockade_zones[id]);
    BuildFogStencil();
    for (size_t i = 0; i < nodes_.size(); ++i)
      if (!nodes_[i].closed && (!seen_[i] || (same && i < previously.size() && !previously[i])))
        BuildClouds(static_cast<int>(i), seen_[i]);
    routes_ = wartable::Routes(*cfg_, nodes_, rules, chapter_now_, legal_,
                               run ? run->path : std::vector<int>{});
    route_ink_ = wartable::RouteLines(routes_, nodes_, zone_picks_, rail_guides_);
    BuildTraveler();
    DrawRoutes();
    BuildHud(place, rules);
  }
  void Open(float time) {
    sequence_.Open(cfg_->id);
    clear_begin_ = last_tick_ = lamps_.time = time;
    landing_ = departure_ = 0;
    focus_.reset();
    camera_->setVisible(true);
    world_->setVisible(true);
    hud_->setVisible(true);
    weather_.Open();
    UpdateShot();
    MoveEffects(0);
  }
  void BeginDeparture(const std::string& destination) {
    if (!destination.empty()) focus_ = wartable::Vec(nodes_[chapter_.Id(destination)].pin);
    have_cursor_ = false;
  }
  void Animate(float time, float hud, float landing, float departure) {
    const float dt = std::max(0.f, time - last_tick_);
    last_tick_ = time;
    if (!Visible()) return;
    const auto opacity = static_cast<uint8_t>(255.f * hud + .5f);
    if (hud_->getOpacity() != opacity) hud_->setOpacity(opacity);
    landing_ = landing;
    departure_ = departure;
    lamps_.time = time;
    sequence_.Advance(dt);
    UpdateShot();
    if (have_cursor_) UpdateHover();
    MoveEffects(dt);
    if (Cold() || Forge()) weather_.Tick(dt, camera_->getRotationQuat(), hud);
  }
  void Hover(Vec2 p) {
    if (!Visible()) return;
    cursor_ = p;
    have_cursor_ = true;
    UpdateHover();
  }
  std::string Hit(Vec2 p) const {
    if (!Visible() || Hopping()) return {};
    if (kClose.containsPoint(p)) return "@close";
    if (Intro()) return {};
    if (kQuick.containsPoint(p)) return "@quick";
    if (kRotate.containsPoint(p)) return "@rotate";
    for (const auto& c : choices_)
      if (c.second.containsPoint(p)) return c.first;
    const auto s = Pick(p);
    return s.node >= 0 && Legal(s.node) ? cfg_->nodes[s.node].key : std::string{};
  }

 private:
  using Model = wartable::Model;
  using Position = wartable::Position;
  using D = wartable::Disaster;
  enum class ParticleKind { Fire, Spark, Smoke, Foam, Dust, Beacon };
  struct LandmarkModels {
    Model mini, ring;
    Node* group = nullptr;
    std::string stem, texture, family;
    Vec3 matte{1, 1, 1};
    float lift = 0, yaw = 0;
  };
  struct Particle {
    Model sprite;
    ParticleKind kind;
    int index;
    float phase;
  };
  struct Wreck {
    wartable::Theme theme;
    wartable::ZonePick pick;
    Model mini, decal;
    Node* group;
    std::vector<Particle> emit;
  };
  struct Cloud {
    Model sprite;
    Vec3 base, radii;
    float density, phase, origin_x;
    int node;
    bool dispersing;
  };
  inline static const Rect kClose{855, 504, 93, 25}, kRotate{752, 504, 100, 25},
      kQuick{634, 504, 115, 25};
  inline static const Vec4 kPlain{1, 1, 1, 1};
  static Node* Layer(Node* parent, unsigned short mask, int z = 0) {
    auto* n = Node::create();
    n->setCameraMask(mask);
    parent->addChild(n, z);
    return n;
  }
  static void Place(const Model& model, Position p) { model.root->setPosition3D(wartable::Vec(p)); }
  static void Stretch(const Model& model, float x, float y, float z) {
    model.root->setScaleX(x);
    model.root->setScaleY(y);
    model.root->setScaleZ(z);
  }
  static float Random(unsigned& state) {
    state = state * 1664525u + 1013904223u;
    return float(state >> 8) / 16777216.f;
  }
  static wartable::Bounds Offset(wartable::Bounds b, Position p) {
    return {{b.low.x + p.x, b.low.y + p.y, b.low.z + p.z},
            {b.high.x + p.x, b.high.y + p.y, b.high.z + p.z}};
  }
  static wartable::Bounds Rotated(wartable::Bounds b, float degrees) {
    const float angle = degrees * wartable::kPi / 180.f;
    const float c = std::cos(angle), s = std::sin(angle);
    wartable::Bounds result{{INFINITY, b.low.y, INFINITY}, {-INFINITY, b.high.y, -INFINITY}};
    for (float x : {b.low.x, b.high.x})
      for (float z : {b.low.z, b.high.z}) {
        const float xx = c * x + s * z, zz = c * z - s * x;
        result.low.x = std::min(result.low.x, xx);
        result.low.z = std::min(result.low.z, zz);
        result.high.x = std::max(result.high.x, xx);
        result.high.z = std::max(result.high.z, zz);
      }
    return result;
  }
  bool Legal(int id) const { return std::find(legal_.begin(), legal_.end(), id) != legal_.end(); }

  void ReadAnchors() {
    auto* files = FileUtils::getInstance();
    const std::string path = workshop_.FindAsset("wartable_manifest.json");
    if (path.empty()) return;
    rapidjson::Document doc;
    doc.Parse(files->getStringFromFile(path).c_str());
    if (doc.HasParseError() || !doc.IsObject()) {
      if (Forge()) throw std::runtime_error("Invalid forge war-table manifest");
      return;
    }
    if (Forge() && (!doc.HasMember("version") || !doc["version"].IsInt() ||
                    doc["version"].GetInt() != 6 || !doc.HasMember("theme") ||
                    !doc["theme"].IsString() || !wartable::ForgeTheme(doc["theme"].GetString())))
      throw std::runtime_error("Expected v6 molten_forge war table");
    const auto find = [&](const char* key) -> const rapidjson::Value* {
      if (doc.HasMember(key)) return &doc[key];
      if (doc.HasMember("anchors") && doc["anchors"].IsObject() && doc["anchors"].HasMember(key))
        return &doc["anchors"][key];
      return nullptr;
    };
    const auto point = [](const rapidjson::Value& v, Position& p) {
      if (v.IsArray() && v.Size() == 3 && v[0].IsNumber() && v[1].IsNumber() && v[2].IsNumber()) {
        const Position q{v[0].GetFloat(), v[1].GetFloat(), v[2].GetFloat()};
        if (std::abs(q.x) < 4 && q.y > .03f && q.y < 1 && std::abs(q.z) < 3) p = q;
      }
    };
    if (const auto* light = find("candle_wicks"); light && light->IsArray() && light->Size() == 2)
      for (unsigned i = 0; i < 2; ++i) point((*light)[i], lamps_.points[i]);
    if (const auto* l = find("candle_left")) point(*l, lamps_.points[0]);
    if (const auto* r = find("candle_right")) point(*r, lamps_.points[1]);
    if (const auto* nodes = find("nodes")) landmark_overrides_ = wartable::ReadLandmarks(*nodes);
    if (Forge()) {
      rail_guides_ = wartable::ReadRailGuides(doc);
      if (landmark_overrides_.size() != cfg_->nodes.size())
        throw std::runtime_error("Expected 26 distinct forge landmarks");
      for (const auto& node : cfg_->nodes) {
        const auto it = landmark_overrides_.find(node.key);
        if (it == landmark_overrides_.end() || !it->second.position)
          throw std::runtime_error("Missing forge table pin: " + node.key);
      }
    }
    if (const auto* options = find("disasters"); options && options->IsObject()) {
      const char* names[]{"fire", "flood", "rubble", "raider"};
      for (int i = 0; i < 4; ++i) {
        if (!options->HasMember(names[i])) continue;
        const auto& kind = (*options)[names[i]];
        if (!kind.IsObject() || !kind.HasMember("review_decal_size_m")) continue;
        const auto& size = kind["review_decal_size_m"];
        if (size.IsArray() && size.Size() == 2 && size[0].IsNumber() && size[1].IsNumber() &&
            size[0].GetFloat() > .25f && size[0].GetFloat() < 1.2f && size[1].GetFloat() > .25f &&
            size[1].GetFloat() < 1.2f)
          decal_dimensions_[i] = Size(size[0].GetFloat(), size[1].GetFloat());
      }
    }
  }
  void BuildTable() {
    using namespace wartable;
    workshop_.Init();
    ReadAnchors();
    furniture_ = Layer(world_, kMask);
    content_ = Layer(world_, kMask);
    const auto desk = workshop_.Asset(
        furniture_, "war_table", "war_table.png",
        [] {
          Geometry g;
          g.Box(0, -.17f, 0, 8.4f, .17f, 5.7f, Oak);
          return g;
        },
        1,
        Forge()  ? Vec4(.225f, .232f, .25f, 1)
        : Cold() ? Vec4(.29f, .44f, .60f, 1)
                 : Vec4(.29f, .119f, .054f, 1));
    if (desk.art) Stretch(desk, 1.24f, 1, 1.48f);
    sheet_ = workshop_.Asset(furniture_, "scroll_sheet", "scroll_map.png", Sheet, 2,
                             Forge()  ? Vec4(.72f, .56f, .37f, 1)
                             : Cold() ? Vec4(.78f, .87f, .94f, 1)
                                      : Vec4(.91f, .685f, .418f, 1),
                             false, false, Cold() || Forge());
    rolls_[0] = workshop_.Asset(furniture_, "scroll_roller_left", "scroll_rollers.png", Roller, 0,
                                kPlain, true);
    rolls_[1] = workshop_.Asset(furniture_, "scroll_roller_right", "scroll_rollers.png", Roller, 0,
                                kPlain, true);
    const bool authored_props = Cold() ? BuildWinterProps() : workshop_.Asset(
        furniture_, "desk_props", "desk_props.png", [&] { return Furniture(lamps_.points); }).art;
    if (!authored_props && Cold())
      workshop_.Make(furniture_, WinterLanterns(lamps_.points).tris, workshop_.palette());
    if (authored_props) {
      // Authored tabletop fixtures are world-space. Use the contract wick
      // coords when a standalone desk bundle has no manifest yet.
      lamps_.points = Cold() ? std::array<Position, 2>{{{-2.32f, .20f, -1.07f}, {2.37f, .20f, -.95f}}}
                             : std::array<Position, 2>{{{-2.2178f, .4584f, -1.2198f},
                                                       {2.2822f, .3907f, -.9998f}}};
      ReadAnchors();
    }
    for (int i = 0; i < int(mist_.size()); ++i) {
      const std::string file = i == 0 ? "mist_puff.png" : "mist_puff_" + std::to_string(i) + ".png";
      mist_[i] = workshop_.Image(file);
      mist_art_count_ += mist_[i] != nullptr;
    }
    for (auto*& texture : mist_)
      if (!texture) texture = mist_[0] ? mist_[0] : workshop_.smoke();
    if (workshop_.Image("disasters/fire_burnhole_decal.png"))
      lamps_.aperture = workshop_.Image("disasters/fire_aperture.png");
    for (int i = 0; i < 2; ++i) {
      flames_[i] = workshop_.Sprite(furniture_, workshop_.white(), true, {1, 1, 1, 1}, 5);
      halos_[i] = workshop_.Sprite(furniture_, workshop_.disk(), true, {1, .44f, .115f, .29f});
      lamp_pools_[i] = workshop_.Sprite(furniture_, workshop_.disk(), false, {1, .45f, .11f, .13f});
      const auto p = lamps_.points[i];
      Place(lamp_pools_[i], {p.x, .0018f, p.z});
      Stretch(lamp_pools_[i], 1.02f, 1, .96f);
    }
    if (Cold() || Forge()) weather_.Build(furniture_, workshop_, Forge());
  }
  bool BuildWinterProps() {
    const auto path = workshop_.FindAsset("desk_props.obj");
    if (path.empty()) return false;
    auto batches = canyon_mesh::Read(fs::u8path(path));
    if (batches.empty()) return false;
    auto* tex = workshop_.Image("desk_props.png", true);
    if (!tex) tex = workshop_.white();
    for (const auto& batch : batches) {
      if (batch.tris.empty()) continue;
      const auto color = batch.material.color;
      const bool glass = batch.material.opacity < .99f;
      workshop_.Make(furniture_, batch.tris, tex,
          {glass ? 16.f : 0.f, 1, 0, glass && tex->hasPremultipliedAlpha() ? 1.f : 0.f},
          {color.x, color.y, color.z, batch.material.opacity}, glass);
    }
    return true;
  }
  Model Shadow(Node* owner, Position p, float x, float z, float density) {
    auto stamp = workshop_.Sprite(owner, workshop_.disk(), false, {.18f, .087f, .049f, density});
    Place(stamp, p);
    Stretch(stamp, x, 1, z);
    return stamp;
  }
  void Flag(Node* owner, Position p, float size, bool elite) {
    using namespace wartable;
    Geometry pole, cloth;
    pole.Round(0, 0, 0, .008f, .007f, .008f, DarkStone, 8);
    pole.Round(0, .008f, 0, .0027f, .0022f, .127f, Iron, 7);
    pole.Round(0, .135f, 0, .006f, 0, .012f, Brass, 8);
    cloth.Face({0, .126f, 0}, {0, .076f, 0}, {.056f, .106f, .002f}, Burgundy);
    for (auto& t : cloth.tris)
      for (auto& v : t) v.uv = {v.p.x / .056f, (.126f - v.p.y) * 20};
    auto* group = Layer(owner, kMask);
    group->setPosition3D(Vec(p));
    group->setScale(size);
    workshop_.Make(group, pole.tris, workshop_.palette());
    workshop_.Make(group, cloth.tris, workshop_.white(), {9, 0, 0, 0},
                   elite ? Vec4(.75f, .18f, .095f, 1) : Vec4(.54f, .10f, .062f, 1));
    if (elite) {
      Geometry badge;
      badge.Face({.013f, .113f, .002f}, {.021f, .118f, .002f}, {.021f, .101f, .002f}, Brass);
      badge.Face({.021f, .118f, .002f}, {.028f, .110f, .002f}, {.021f, .101f, .002f}, Brass);
      workshop_.Make(group, badge.tris, workshop_.palette());
    }
  }
  void BuildNode(int id, const exploration::ExplorationEngine* rules) {
    using namespace wartable;
    const auto p = nodes_[id].pin;
    auto& item = models_[id];
    item.group = Layer(content_, kMask);
    item.mini = workshop_.Asset(
        item.group, item.stem.empty() ? "@fallback:" + item.family : item.stem, item.texture,
        [&] { return Cold() ? WinterMiniature(item.family) : Miniature(item.family); }, 0,
        item.stem.empty() ? kPlain : Vec4(.72f, .60f, .45f, 1), false, true);
    if (!item.stem.empty() && !item.mini.art) item.matte = {.72f, .60f, .45f};
    if (!seen_[id]) item.mini.Conceal();
    Place(item.mini, p);
    item.mini.root->setRotation3D({0, item.yaw, 0});
    nodes_[id].box = Offset(Rotated(item.mini.box, item.yaw), p);
    nodes_[id].base_radius = std::max(nodes_[id].base_radius, item.mini.footprint);
    const float w = nodes_[id].box.high.x - nodes_[id].box.low.x;
    const float d = nodes_[id].box.high.z - nodes_[id].box.low.z;
    if (seen_[id]) BuildSightMarks(id, rules);
    item.ring = workshop_.Sprite(item.group, workshop_.ring(), false, {1, .75f, .28f, 0});
    Place(item.ring, {p.x, .019f, p.z});
    Stretch(item.ring, std::clamp(w * 1.56f, .26f, .54f), 1, std::clamp(d * 2.08f, .22f, .48f));
    item.ring.root->setVisible(false);
  }
  void BuildSightMarks(int id, const exploration::ExplorationEngine* rules) {
    const auto& item = models_[id];
    const auto& bounds = nodes_[id].box;
    const auto p = nodes_[id].pin;
    const float w = bounds.high.x - bounds.low.x, d = bounds.high.z - bounds.low.z;
    Shadow(item.group, {p.x + .019f, .0182f, p.z + .014f}, std::clamp(w * 1.44f, .15f, .53f),
           std::clamp(d * 1.57f, .14f, .49f), .63f);
    Shadow(item.group, {p.x + .084f, .0184f, p.z + .058f}, std::clamp(w * 1.79f, .19f, .57f),
           std::clamp(d * 1.49f, .13f, .41f), .37f);
    const auto intel = run_ ? act::TownNodeIntel(*run_, id) : std::nullopt;
    if (intel && intel->has_enemy && rules &&
        rules->visibility()[id] == exploration::VisibilityState::kScouted)
      Flag(item.group, {p.x + w * .57f, .015f, p.z + d * .24f}, intel->is_elite ? 1.04f : .85f,
           intel->is_elite);
  }
  void BuildTraveler() {
    using namespace wartable;
    const auto p = nodes_[chapter_now_].pin;
    traveler_home_ = {p.x + .115f, kGround, p.z + .067f};
    traveler_ = Layer(content_, kMask);
    traveler_->setPosition3D(traveler_home_);
    Shadow(traveler_, {.024f, .0159f - kGround, .010f}, .157f, .132f, .55f);
    auto piece = workshop_.Asset(traveler_, "landmarks/traveler_piece", "landmarks/traveler_piece.png",
                                 [] { return Miniature("traveler_piece"); });
    piece.root->setRotation3D({0, -18, 0});
    auto base = workshop_.Sprite(traveler_, workshop_.ring(), false, {1, .67f, .24f, .92f});
    Place(base, {0, .0185f - kGround, 0});
    Stretch(base, .154f, 1, .141f);
  }

  void BuildDisaster(int id, const exploration::BlockadeZone& zone) {
    using namespace wartable;
    const auto theme = DisasterTheme(zone, Forge());
    auto p = BlockadeAnchor(*cfg_, zone);
    if (!zone.nodes.empty()) {
      Position centroid{0, p.y, 0};
      for (int node : zone.nodes) {
        centroid.x += nodes_[node].pin.x / zone.nodes.size();
        centroid.z += nodes_[node].pin.z / zone.nodes.size();
      }
      p.x = .86f * centroid.x + .14f * p.x;
      p.z = .86f * centroid.z + .14f * p.z;
    }
    auto* group = Layer(content_, kMask);
    const std::string stem = std::string("disasters/") + theme.mesh;
    auto mini =
        workshop_.Asset(group, stem, stem + ".png", [&] { return wartable::Wreck(theme.effect); });
    const bool fire = theme.effect == D::kFire;
    Place(mini, {p.x, fire ? .001f : p.y, p.z});
    const float rx = std::clamp(
        std::max(std::abs(mini.box.high.x), std::abs(mini.box.low.x)) * 1.55f, .25f, .46f);
    const float rz = std::clamp(
        std::max(std::abs(mini.box.high.z), std::abs(mini.box.low.z)) * 1.72f, .20f, .43f);
    auto* texture = workshop_.Image(std::string("disasters/") + theme.decal + ".png");
    const Vec4 stains[] = {{.30f, .12f, .036f, .35f},
                           {.25f, .48f, .43f, .63f},
                           {.51f, .38f, .24f, .47f},
                           {.43f, .22f, .11f, .48f}};
    const bool auth_hole = fire && texture && lamps_.aperture;
    const auto decal_size = decal_dimensions_[int(theme.effect)];
    const float dw = texture && decal_size.width > 0 ? decal_size.width : rx * 2;
    const float dz = texture && decal_size.height > 0 ? decal_size.height : rz * 2;
    // The authored rim and paper share an aperture. If the optional mask is
    // absent, the analytic paper rim takes over and the stamp stays underneath.
    const auto decal = workshop_.Sprite(
        group, texture ? texture : (fire ? workshop_.disk() : workshop_.white()), false,
        texture ? Vec4(1, 1, 1,
                       auth_hole ? 1.f
                       : fire    ? .45f
                                 : .86f)
                : stains[int(theme.effect)],
        auth_hole         ? 8
        : texture || fire ? 4
                          : 7);
    Place(decal, {p.x, auth_hole ? .017f : fire ? .0011f : .0151f, p.z});
    Stretch(decal, dw, 1, dz);
    if (fire) {
      for (auto& h : lamps_.holes)
        if (h.z == 0) {
          h = {p.x, p.z, auth_hole ? dw * .5f : rx, auth_hole ? dz * .5f : rz};
          break;
        }
    } else {
      Shadow(group, {p.x + .052f, .0160f, p.z + .029f}, rx * 1.62f, rz * 1.47f, .39f);
    }
    Wreck wreck{theme, {id, p, rx, rz, Offset(mini.box, {p.x, fire ? .001f : p.y, p.z})},
                mini,  decal,
                group, {}};
    auto add = [&](ParticleKind kind, int count, Texture2D* t, bool upright, float mode = 4) {
      for (int i = 0; i < count; ++i)
        wreck.emit.push_back({workshop_.Sprite(group, t, upright, kPlain, mode), kind, i,
                              (i + 1) * 1.716f + id * .41f});
    };
    switch (theme.effect) {
      case D::kFire:
        add(ParticleKind::Fire, 5, workshop_.white(), true, 5);
        add(ParticleKind::Spark, 12, workshop_.disk(), true);
        add(ParticleKind::Smoke, 9, workshop_.smoke(), true);
        break;
      case D::kFlood:
        add(ParticleKind::Foam, 12, workshop_.disk(), false);
        break;
      case D::kRubble:
        add(ParticleKind::Dust, 7, workshop_.smoke(), true);
        break;
      case D::kRaid:
        Flag(group, {p.x - .112f, .025f, p.z + .020f}, 1.17f, true);
        Flag(group, {p.x + .112f, .015f, p.z + .038f}, 1.03f, false);
        add(ParticleKind::Beacon, 3, workshop_.disk(), true);
        break;
    }
    zone_picks_.push_back(wreck.pick);
    disasters_.push_back(std::move(wreck));
  }
  void BuildFogStencil() {
    using namespace wartable;
    std::vector<int> zones;
    for (const auto& z : zone_picks_) zones.push_back(z.id);
    if (lamps_.fog_stencil && fog_map_ == cfg_->id && fog_seen_ == seen_ && fog_zones_ == zones)
      return;
    constexpr int width = 160, height = 108;
    std::vector<unsigned char> bytes;
    bytes.reserve(width * height * 4);
    for (int z = 0; z < height; ++z)
      for (int x = 0; x < width; ++x) {
        const Position p{((x + .5f) / width - .5f) * wartable::kWidth, 0,
                         ((z + .5f) / height - .5f) * kDepth};
        float alpha = 1;
        for (size_t i = 0; i < seen_.size(); ++i)
          if (seen_[i]) {
            const auto& n = nodes_[i];
            const float d = PlanarDistance(p, n.pin) / (.14f + .59f * n.base_radius);
            alpha *= 1 - .995f * std::exp(-.64f * d * d);
          }
        for (const auto& zone : zone_picks_) {
          const float xz = (p.x - zone.anchor.x) / (zone.rx + .055f);
          const float zz = (p.z - zone.anchor.z) / (zone.rz + .055f);
          alpha *= 1 - .999f * std::exp(-.90f * (xz * xz + zz * zz));
        }
        const auto cov = static_cast<unsigned char>(255 * alpha);
        bytes.insert(bytes.end(), {cov, cov, cov, 255});
      }
    lamps_.fog_stencil = Texture(width, height, bytes);
    fog_map_ = cfg_->id;
    fog_seen_ = seen_;
    fog_zones_ = std::move(zones);
    ++fog_builds_;
  }
  void BuildClouds(int id, bool dispersing) {
    using namespace wartable;
    const auto p = nodes_[id].pin;
    unsigned rng = 7121 + id * 571u;
    const auto sample = [&] { return Random(rng); };
    struct Bank {
      float lo, hi, spread, rx, ry, rz, density;
      int cells;
    };
    constexpr Bank banks[] = {
        {.054f, .105f, .21f, .33f, .042f, .265f, .89f, 2},   // paper haze
        {.124f, .235f, .23f, .29f, .100f, .248f, 1.74f, 4},  // cloud body
        {.235f, .336f, .20f, .25f, .058f, .173f, 1.22f, 3},  // warm curls
    };
    int variant = id;
    for (const auto& bank : banks)
      for (int i = 0; i < bank.cells; ++i) {
        const float theta = (variant + .29f * sample()) * 2.39996f;
        const float r = (i == 0 ? .21f : .62f + .38f * sample()) * bank.spread;
        const auto centre =
            Vec3(p.x + r * std::cos(theta), bank.lo + (bank.hi - bank.lo) * sample(),
                 p.z + r * std::sin(theta));
        const float size = .82f + .38f * sample();
        const Vec3 radii(bank.rx * size, bank.ry * (.79f + .40f * sample()), bank.rz * size);
        auto* texture = mist_[variant++ % mist_.size()];
        clouds_.push_back({workshop_.Sprite(content_, texture, true, kPlain, 6), centre, radii,
                           bank.density * (.87f + .25f * sample()), theta, p.x, id, dispersing});
      }
  }

  void UpdateShot() {
    const auto shot = sequence_.Current();
    const float w = (shot.angle - 45) / 25, angle = shot.angle * wartable::kPi / 180.f;
    const float radius = 4.91f + .14f * w;
    Vec3 target(0, .010f, .224f - .061f * w);
    const float yaw = (1 - w) * .040f;
    lamps_.eye = target + Vec3(radius * std::cos(angle) * std::sin(yaw), radius * std::sin(angle),
                               radius * std::cos(angle) * std::cos(yaw));
    lamps_.eye += Vec3(0, .29f, .08f) * landing_;
    if (focus_) {
      const Vec3 pan = (*focus_ - target) * departure_;
      target += pan * .25f;
      lamps_.eye += pan * .12f - (lamps_.eye - target).getNormalized() * (.24f * departure_);
    } else {
      lamps_.eye.y += .17f * departure_;
      target.y += .10f * departure_;
    }
    camera_->setPosition3D(lamps_.eye);
    camera_->lookAt(target, Vec3::UNIT_Y);
    lamps_.unroll_x = shot.UnrollX();
    rolls_[0].root->setPosition3D({shot.LeftX(), rolls_[0].axle, 0});
    rolls_[1].root->setPosition3D({shot.RightX(), rolls_[1].axle, 0});
    rolls_[1].root->setRotationQuat(
        Quaternion(Vec3::UNIT_Z, shot.RollDegrees(rolls_[1].roll_radius) * wartable::kPi / 180.f));
  }
  void Billboard(const Model& model, Vec3 base, float w, float h, float angle = 0) {
    model.root->setPosition3D(base);
    model.root->setRotationQuat(camera_->getRotationQuat() * Quaternion(Vec3::UNIT_Z, angle));
    Stretch(model, w, h, 1);
  }
  void MoveEffects(float dt) {
    using namespace wartable;
    const float t = lamps_.time;
    const auto shot = sequence_.Current();
    for (int i = 0; i < 2; ++i) {
      const auto p = lamps_.points[i];
      const float s = 1 + .088f * std::sin(t * 17.3f + i) + .047f * std::sin(t * 31.2f + i * 1.8f);
      auto& light = i == 0 ? lamps_.left : lamps_.right;
      light = {p.x, p.y + .049f, p.z, (Cold() ? .60f : .91f) * s};
      Billboard(flames_[i], {p.x + .0035f * std::sin(t * 8 + i), p.y + .061f * s, p.z}, .100f,
                .151f * s);
      Billboard(halos_[i], {p.x, p.y + .070f * s, p.z - .004f}, .38f * s, .35f * s);
      halos_[i].Tone({1, .43f, .081f, (Cold() ? .24f : .33f) * s});
      lamp_pools_[i].Tone({1, .47f, .135f, (Cold() ? .11f : .16f) * s});
    }
    for (size_t i = 0; i < models_.size(); ++i)
      if (!nodes_[i].closed) {
        auto& m = models_[i];
        const float reveal = shot.Reveal(nodes_[i].pin.x);
        m.group->setVisible(reveal > .005f);
        const bool picked = int(i) == selection_.node;
        m.lift += (float(picked) - m.lift) * std::min(1.f, dt * 13);
        m.mini.root->setPositionY(nodes_[i].pin.y - .029f * (1 - reveal) + .038f * m.lift * reveal);
        m.mini.root->setScaleY(.09f + .91f * reveal);
        m.mini.Reveal(reveal);
        m.mini.Tone(
            {m.matte.x + .13f * m.lift, m.matte.y + .09f * m.lift, m.matte.z + .04f * m.lift, 1},
            m.lift * .56f);
        m.ring.root->setVisible(m.lift > .011f);
        m.ring.Tone({1, .71f, .24f, m.lift * .98f});
      }
    traveler_->setVisible(shot.Reveal(nodes_[chapter_now_].pin.x) > .005f);
    if (hop_from_) {
      const float u = motion::HopProgress(t - hop_begin_);
      const auto from = wartable::Pos(*hop_from_), to = wartable::Pos(traveler_home_);
      traveler_->setPosition3D(wartable::Vec(
          hop_portal_ ? wartable::PortalTraveler(from, to, u, hop_curve_)
                      : wartable::TravelerRoute(from, to, u, hop_cable_, hop_curve_)));
      if (u >= 1) hop_from_.reset();
    }
    for (const auto& c : clouds_) {
      const float reveal = shot.Reveal(c.origin_x);
      const float clear = c.dispersing ? Ease((t - clear_begin_) / (Cold() ? .34f : .86f)) : 0;
      const float gale = Cold() ? .067f * std::sin(t * 2.7f + c.phase * .32f) : 0.f;
      const float drift = .030f * std::sin(t * .39f + c.phase), away = .25f * clear;
      const Vec3 p = c.base + Vec3(gale + drift + away * std::cos(c.phase),
                                   .011f * std::sin(t * .62f + c.phase) + .12f * clear,
                                   -.57f * gale + .026f * std::cos(t * .34f + c.phase) +
                                       away * std::sin(c.phase));
      c.sprite.root->setVisible((!seen_[c.node] || c.dispersing) && clear < .999f && reveal > .001f);
      if (!c.sprite.root->isVisible()) continue;
      const Vec3 radii = c.radii * (1 + .23f * clear);
      const float slope = shot.angle * kPi / 180.f;
      const float h = std::hypot(radii.y * std::cos(slope), radii.z * std::sin(slope));
      Billboard(c.sprite, p, 2.90f * radii.x, 2.94f * h);
      c.sprite.Volume(p, radii);
      c.sprite.Tone({1, 1, 1, c.density * (1 - clear) * reveal});
    }
    for (const auto& z : disasters_) {
      const auto p = z.pick.anchor;
      const float reveal = shot.Reveal(p.x);
      z.group->setVisible(reveal > .005f);
      z.mini.root->setScaleY(.10f + .90f * reveal);
      z.mini.Reveal(reveal);
      z.decal.Reveal(reveal);
      for (const auto& fx : z.emit) {
        const float a = fx.phase, time = t * (.36f + .025f * (fx.index % 5)) + a;
        const float u = time - std::floor(time), wave = std::sin(kPi * u);
        const float x = p.x + .104f * std::sin(a), d = p.z + .073f * std::cos(a);
        auto quad = [&](Vec3 v, float w, float h, Vec4 rgba, float rot = 0.f) {
          Billboard(fx.sprite, v, w, h, rot);
          rgba.w *= reveal;
          fx.sprite.Tone(rgba);
        };
        switch (fx.kind) {
          case ParticleKind::Fire: {
            const float h = (.155f + .066f * std::sin(t * 13 + a) + .02f * std::sin(t * 23 - a));
            quad({x, .015f + h * .50f, d}, .082f, h, {1, .93f, .83f, .94f},
                 .11f * std::sin(t * 4 + a));
            break;
          }
          case ParticleKind::Spark:
            quad({x + .107f * u, .06f + .38f * u, d + .054f * u}, .018f * (1 - .45f * u), .024f,
                 {1, .54f + .35f * wave, .17f, 1 - u});
            break;
          case ParticleKind::Smoke:
            quad({x + .19f * u, .079f + .37f * u, d - .11f * u}, .12f + .39f * u, .085f + .23f * u,
                 {.39f + .18f * u, .35f + .16f * u, .35f + .16f * u, .54f * wave},
                 .2f * u + .18f * std::sin(a));
            break;
          case ParticleKind::Foam:
            Place(fx.sprite, {x + .075f * u, .035f + .006f * wave, d + .058f * u});
            Stretch(fx.sprite, .15f * wave + .025f, 1, .010f + .025f * wave);
            fx.sprite.root->setRotation3D({0, 26.f * std::sin(a), 0});
            fx.sprite.Tone({.80f, 1, .97f, .72f * wave * reveal});
            break;
          case ParticleKind::Dust:
            quad({x + .15f * u, .045f + .12f * u, d - .077f * u}, .12f + .24f * u,
                 .055f + .071f * u, {.79f, .66f, .53f, .46f * wave}, .35f * u);
            break;
          case ParticleKind::Beacon:
            quad({x, .095f + .045f * u, d}, .08f + .038f * wave, .10f,
                 {1, .41f, .075f, .63f * wave});
            break;
        }
      }
    }
  }

  void DrawRoutes();
  void BuildHud(const market::Place&, const exploration::ExplorationEngine*);
  void UpdateHover();
  void BuildCard();
  wartable::Selection Pick(Vec2 p) const {
    if (p.x < 0 || p.x > kWidth || p.y < 0 || p.y > kHeight || Intro()) return {};
    return wartable::Pick(nodes_, zone_picks_,
                          wartable::ScreenRay(*camera_, {kWidth, kHeight}, {p.x, p.y}));
  }

  const Chapter& chapter_;
  ChapterProfile profile_;
  const act::Run* run_ = nullptr;
  const exploration::ChapterMapConfig* cfg_ = nullptr;
  std::optional<uint64_t> previous_seed_;
  std::string chapter_id_;
  Camera* camera_ = nullptr;
  Node *world_ = nullptr, *hud_ = nullptr, *furniture_ = nullptr, *content_ = nullptr,
       *routes_layer_ = nullptr, *card_ = nullptr;
  std::array<Texture2D*, 3> mist_{};
  int mist_art_count_ = 0;
  size_t independent_landmarks_ = 0, textured_landmarks_ = 0, authored_positions_ = 0;
  Model sheet_, rolls_[2], flames_[2], halos_[2], lamp_pools_[2];
  wartable::Lamps lamps_;
  wartable::Workshop workshop_;
  wartable::CameraSequence sequence_;
  wartable::Selection selection_;
  wartable::IntelCard intel_card_;
  std::vector<wartable::NodePick> nodes_;
  std::vector<LandmarkModels> models_;
  std::vector<wartable::ZonePick> zone_picks_;
  std::vector<Wreck> disasters_;
  std::vector<Cloud> clouds_;
  std::vector<wartable::Route> routes_;
  std::vector<wartable::RouteInk> route_ink_;
  std::vector<bool> seen_, fog_seen_;
  std::vector<int> fog_zones_;
  std::string fog_map_;
  size_t fog_builds_ = 0;
  wartable::LandmarkOverrides landmark_overrides_;
  std::vector<wartable::RailGuide> rail_guides_;
  std::array<Size, 4> decal_dimensions_;
  std::vector<int> legal_;
  std::vector<std::pair<std::string, Rect>> choices_;
  Size card_size_;
  Vec2 cursor_;
  int chapter_now_ = -1;
  float last_tick_ = 0, clear_begin_ = 0, hop_begin_ = 0;
  float landing_ = 0, departure_ = 0;
  std::optional<Vec3> focus_;
  bool have_cursor_ = false;
  bool quick_move_ = false, hop_cable_ = false, hop_portal_ = false;
  Node* traveler_ = nullptr;
  Vec3 traveler_home_;
  std::optional<Vec3> hop_from_;
  std::vector<Position> hop_curve_;
  wartable::TableWeather weather_;
};

inline void WarTable::DrawRoutes() {
  using namespace wartable;
  routes_layer_->removeAllChildren();
  std::array<Geometry, 4> batches;
  std::array<Geometry, 2> cables, arrows;
  const float radii[]{.0085f, .0096f, .0107f, kMaxDotRadius};
  for (size_t i = 0; i < routes_.size(); ++i) {
    const auto& route = routes_[i];
    if (route.Teleport()) {
      const auto& arc = route_ink_[i].curve;
      if (arc.size() < 2) continue;
      const auto rgb = NetworkColor(route.portal_group).rgb;
      const bool hot = route.next || route.from == HoveredNode() || route.to == HoveredNode();
      Geometry ribbon;
      const auto corner = [&](size_t j, float side) {
        auto p = arc[j];
        const auto& a = arc[j ? j - 1 : 0];
        const auto& b = arc[std::min(j + 1, arc.size() - 1)];
        const float width = (hot ? .043f : .032f) / std::max(.0001f, PlanarDistance(a, b));
        p.x -= (b.z - a.z) * width * side;
        p.z += (b.x - a.x) * width * side;
        return Corner{p, {0, 1, 0}, {float(j) / (arc.size() - 1), .5f * (side + 1)}};
      };
      for (size_t j = 1; j < arc.size(); ++j) {
        const auto l = corner(j - 1, -1), r = corner(j - 1, 1), s = corner(j, 1), t = corner(j, -1);
        ribbon.tris.push_back({l, r, s});
        ribbon.tris.push_back({l, s, t});
      }
      workshop_.Make(routes_layer_, ribbon.tris, workshop_.white(), {17, 0, 0, 0},
                     {rgb.x, rgb.y, rgb.z, hot ? 1.f : .78f}, true);
      continue;
    }
    if (route.minecart) {
      const bool hot = route.next || route.from == HoveredNode() || route.to == HoveredNode();
      if (route_ink_[i].printed_rail && !hot) continue;
      Geometry rails, markers;
      for (const auto& q : route_ink_[i].cable) {
        rails.Face(q[0],q[1],q[2],Oak);
        rails.Face(q[0],q[2],q[3],Oak);
      }
      for (const auto& a : route_ink_[i].arrows) markers.Face(a[0],a[1],a[2],Oak);
      if (!rails.tris.empty())
        workshop_.Make(routes_layer_, rails.tris, workshop_.white(), {3,0,0,0},
                       hot ? Vec4(1,.79f,.29f,1) : route.directed ? Vec4(.85f,.34f,.11f,1)
                                                                : Vec4(.98f,.61f,.19f,1), true);
      if (!markers.tris.empty())
        workshop_.Make(routes_layer_, markers.tris, workshop_.white(), {3,0,0,0},
                       {1,.92f,.54f,1},true);
      continue;
    }
    if (route.cable) {
      const int hot = route.next;
      for (const auto& q : route_ink_[i].cable) {
        cables[hot].Face(q[0], q[1], q[2], Oak);
        cables[hot].Face(q[0], q[2], q[3], Oak);
      }
      for (const auto& a : route_ink_[i].arrows)
        arrows[hot].Face(a[0], a[1], a[2], Oak);
      continue;
    }
    const int style = (route.from == HoveredNode() || route.to == HoveredNode()) ? 3
                      : route.next                                               ? 2
                      : route.history                                            ? 1
                                                                                 : 0;
    const float r = radii[style];
    for (const auto p : route_ink_[i].dots)
      for (int j = 0; j < 12; ++j) {
        const auto rim = [&](int side) {
          const float a = side * (kPi / 6);
          return Position{p.x + r * std::cos(a), p.y, p.z + r * std::sin(a)};
        };
        batches[style].Face(p, rim(j + 1), rim(j), Oak);
      }
  }
  const Vec4 warm[] = {{.33f, .235f, .144f, .61f},
                         {.22f, .096f, .042f, .92f},
                         {.50f, .112f, .052f, .98f},
                         {.92f, .392f, .115f, 1}};
  const Vec4 cold[] = {{.16f, .29f, .41f, .70f}, {.11f, .31f, .48f, .96f},
                       {.12f, .36f, .56f, 1}, {.97f, .65f, .33f, 1}};
  const auto* colors = Cold() ? cold : warm;
  for (int i = 0; i < 4; ++i)
    if (!batches[i].tris.empty())
      workshop_.Make(routes_layer_, batches[i].tris, workshop_.white(), {3, 0, 0, 0}, colors[i],
                     true);
  for (int i = 0; i < 2; ++i) {
    if (!cables[i].tris.empty())
      workshop_.Make(routes_layer_, cables[i].tris, workshop_.white(), {3, 0, 0, 0},
                     i ? Vec4(.39f, .90f, 1, 1) : Vec4(.29f, .57f, .72f, .92f), true);
    if (!arrows[i].tris.empty())
      workshop_.Make(routes_layer_, arrows[i].tris, workshop_.white(), {3, 0, 0, 0},
                     i ? Vec4(.86f, 1, .96f, 1) : Vec4(.68f, .86f, .96f, .95f), true);
  }
}
inline void WarTable::BuildHud(const market::Place& place,
                               const exploration::ExplorationEngine* rules) {
  hud_->removeAllChildren();
  choices_.clear();
  auto* panel = DrawNode::create();
  hud_->addChild(panel);
  const auto strip = [&](Rect r, bool hot = false) {
    panel->drawSolidRect(
        r.origin, {r.getMaxX(), r.getMaxY()},
        Cold() ? (hot ? Color4F(.09f, .22f, .32f, .91f) : Color4F(.055f, .126f, .19f, .89f))
               : (hot ? Color4F(.18f, .086f, .041f, .88f) : Color4F(.090f, .056f, .038f, .86f)));
    panel->drawSegment({r.getMinX(), r.getMinY()}, {r.getMaxX(), r.getMinY()}, .45f,
                       Cold() ? Color4F(.53f, .74f, .86f, .82f)
                              : Color4F(.66f, .43f, .21f, .75f));
  };
  const std::string chapter_title = Forge()  ? "第三章 · 矮人熔炉地窟"
                                    : Cold() ? "第二章 · 大冰峡"
                                             : "第一章 · 河谷镇";
  std::string text = chapter_title + "   ｜   " + place.name;
  if (rules && rules->scenic_roam()) {
    text += "   ｜   自由巡景（无怪）";
  } else if (rules) {
    text += "   ｜   行动力 " + std::to_string(rules->remaining_ap()) +
            " / " + std::to_string(rules->config().initial_ap) +
            "   ｜   警戒 " + AlertName(rules->tier());
  }
  const Color3B cream = Cold() ? Color3B(221, 241, 254) : Color3B(253, 222, 171);
  auto* header = PlaceLabel(hud_, text, 12, {22, 516}, {0, .5f}, cream);
  strip({12, 504, header->getContentSize().width + 20, 25});
  strip(kRotate);
  strip(kClose);
  panel->drawSolidRect({kQuick.getMinX(), kQuick.getMinY()}, {kQuick.getMaxX(), kQuick.getMaxY()},
                       Cold() ? Color4F(.78f, .87f, .92f, .97f) : Color4F(.91f, .77f, .54f, .97f));
  const Color4F ink = Cold() ? Color4F(.12f, .27f, .39f, 1) : Color4F(.36f, .19f, .091f, 1);
  panel->drawRect({kQuick.getMinX(), kQuick.getMinY()}, {kQuick.getMaxX(), kQuick.getMaxY()}, ink);
  panel->drawRect({644, 511}, {654, 521}, ink);
  if (QuickMove()) {
    panel->drawSegment({646, 516}, {649, 513}, .9f, ink);
    panel->drawSegment({649, 513}, {653, 519}, .9f, ink);
  }
  PlaceLabel(hud_, "快速移动 · F", 12, {663, 516}, {0, .5f}, Color3B(ink));
  PlaceLabel(hud_, "R  切换视角", 12, {802, 516}, {.5f, .5f}, cream);
  PlaceLabel(hud_, "M  合上地图", 12, {901, 516}, {.5f, .5f}, cream);
  float x = 12;
  for (size_t i = 0; i < legal_.size(); ++i) {
    const int id = legal_[i];
    if (nodes_[id].closed) continue;
    std::string caption =
        seen_[id] ? cfg_->nodes[id].name : "未探明路线 " + std::to_string(i + 1);
    if (exploration::presentation::IsOneWayZipline(*cfg_, chapter_now_, id))
      caption += std::string(" ") + exploration::presentation::kZiplineLabel;
    const int edge = cfg_->FindEdge(chapter_now_, id);
    if (edge >= 0 && cfg_->edges[edge].IsMinecart())
      caption += cfg_->edges[edge].directed ? " · 重力矿车 ↓" : " · 动力矿车";
    if (edge >= 0 && cfg_->edges[edge].IsTeleport())
      caption += std::string(" · ") + NetworkColor(cfg_->edges[edge].portal_group).name + "传送";
    auto* label = PlaceLabel(hud_, "›  " + caption, 11, {x + 9, 21}, {0, .5f}, cream);
    const float w = label->getContentSize().width + 19;
    const Rect rect(x, 10, w, 22);
    strip(rect, true);
    choices_.push_back({cfg_->nodes[id].key, rect});
    x += w + 6;
  }
  card_ = Layer(hud_, kUI, 4);
  card_->setCascadeOpacityEnabled(true);
  card_size_ = Size::ZERO;
}
inline void WarTable::UpdateHover() {
  const auto in_hud = kClose.containsPoint(cursor_) || kRotate.containsPoint(cursor_) ||
                      kQuick.containsPoint(cursor_) ||
                      std::any_of(choices_.begin(), choices_.end(),
                                  [&](const auto& c) { return c.second.containsPoint(cursor_); });
  const auto next = in_hud ? wartable::Selection{} : Pick(cursor_);
  if (next.node != selection_.node || next.zone != selection_.zone) {
    const bool routes_changed = next.node != selection_.node;
    selection_ = next;
    if (routes_changed) DrawRoutes();
    BuildCard();
  }
  if (card_size_.width > 0) {
    const float w = card_size_.width, h = card_size_.height;
    const float x = cursor_.x + 26 + w < 948 ? cursor_.x + 26 : cursor_.x - 26 - w;
    const float y = std::clamp(cursor_.y - h * .44f, 36.f, 498.f - h);
    card_->setPosition(std::clamp(x, 12.f, 948.f - w), y);
  }
}
inline void WarTable::BuildCard() {
  card_->removeAllChildren();
  card_size_ = Size::ZERO;
  intel_card_ = {};
  if (selection_.zone >= 0) {
    const auto& definition = cfg_->blockade_zones[selection_.zone];
    const auto theme = wartable::DisasterTheme(definition, Forge());
    intel_card_ = {
        theme.caption,
        {definition.reason == theme.caption ? "无法通行" : "无法通行  ·  " + definition.reason}};
  } else if (selection_.node >= 0) {
    const int i = selection_.node;
    intel_card_ = wartable::Intel(run_, i, seen_[i], cfg_->nodes[i].name);
    if (Legal(i) && exploration::presentation::IsOneWayZipline(*cfg_, chapter_now_, i))
      intel_card_.rows.emplace_back(exploration::presentation::kZiplineLabel);
    const int edge = cfg_->FindEdge(chapter_now_, i);
    if (Legal(i) && edge >= 0 && cfg_->edges[edge].IsMinecart())
      intel_card_.rows.emplace_back(cfg_->edges[edge].directed ? "单向重力矿车" : "双向蒸汽动力矿车");
    if (Legal(i) && edge >= 0 && cfg_->edges[edge].IsTeleport())
      intel_card_.rows.emplace_back(std::string(NetworkColor(cfg_->edges[edge].portal_group).name) +
                                    " · 双向传送阵");
  } else
    return;
  auto* background = DrawNode::create();
  card_->addChild(background, 0);
  const float w = selection_.zone >= 0                              ? 235.f
                  : intel_card_.full                                ? 274.f
                  : selection_.node >= 0 && !seen_[selection_.node] ? 133.f
                                                                    : 185.f;
  const auto label = [&](const std::string& s, float size, const Color3B& color, Vec2 pos) {
    auto* l = Label::createWithSystemFont(s, "Microsoft YaHei", size);
    l->setAnchorPoint({0, 1});
    l->setColor(color);
    l->setPosition(pos);
    card_->addChild(l, 2);
    return l;
  };
  std::vector<Label*> rows;
  float y = 0;
  for (const auto& row : intel_card_.rows) {
    auto* l = label(row, 11, Color3B(78, 46, 28), {12, -y});
    l->setWidth(w - 24);
    l->enableWrap(true);
    rows.push_back(l);
    y += std::max(l->getContentSize().height + 2, 17.f);
  }
  const float h = 40 + y;
  for (auto* l : rows) l->setPositionY(l->getPositionY() + h - 31);
  background->drawSolidRect({3, -4}, {w + 3, h - 4}, {.088f, .051f, .030f, .56f});
  background->drawSolidRect({0, 0}, {w, h}, {.967f, .828f, .579f, .99f});
  background->drawRect({0, 0}, {w, h}, {.33f, .142f, .059f, 1});
  background->drawRect({3, 3}, {w - 3, h - 3}, {.65f, .42f, .20f, .66f});
  background->drawSegment({12, h - 26}, {w - 12, h - 26}, .45f, {.56f, .29f, .13f, .8f});
  background->drawDot({w - 13, h - 14}, 3.2f, {.59f, .15f, .078f, 1});
  label(intel_card_.title, 13, Color3B(110, 42, 25), {12, h - 5});
  card_size_ = Size(w, h);
}
}  // namespace market
