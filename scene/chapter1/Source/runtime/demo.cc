#include <windows.h>

#include <shellapi.h>

#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>

#include "encounter.h"
#include "glfw3.h"
#include "overview.h"

namespace market {
using Key = EventKeyboard::KeyCode;
constexpr float kSpeed = 2.65f;
bool join_checks_only = false;
bool seam_checks = false;
enum class Mode { kExplore, kEntering, kFight, kReturning };
class MarketScene final : public Scene {
 public:
  MarketScene(fs::path checks, int& result, bool reel)
      : checks_(std::move(checks)), result_(result), reel_(reel) {}
  bool init() override {
    if (!Scene::init()) return false;
    screen_ = Node::create();
    screen_->setCameraMask(kUI);
    addChild(screen_, -3);
    camera_ = Camera::createPerspective(24, kWidth / kHeight, .75f, 159.f);
    camera_->setCameraFlag(CameraFlag::USER1);
    camera_->setDepth(-4);
    camera_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
    addChild(camera_);
    pass_ = WorldPass::Make(camera_, screen_);
    addChild(pass_);
    scenery_ = Node::create();
    scenery_->setCameraMask(kWorld);
    pass_->addChild(scenery_);
    OpenTown();
    BuildHud();
    battle_ = std::make_unique<BattleStage>(this);
    overview_ = std::make_unique<Overview>(this, chapter_);
    curtain_ = DrawNode::create();
    curtain_->setCameraMask(kUI);
    addChild(curtain_, 25);
    UpdateScene();
    auto* key = EventListenerKeyboard::create();
    key->onKeyPressed = [this](Key k, Event*) { Press(k); };
    key->onKeyReleased = [this](Key k, Event*) { keys_.erase(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(key, this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) {
      if (mode_ == Mode::kExplore) {
        const auto p = t->getLocation();
        if (overview_->Visible()) {
          map_press_ = overview_->Hit(p);
          return true;
        }
        if (show_hud_ && Rect(792, 485, 151, 42).containsPoint(p)) {
          map_press_ = "@open";
          return true;
        }
        // Touching a labelled passage walks the player there along its own street.
        for (const auto& mark : pins_) {
          if (mark.second->isVisible() && mark.second->getBoundingBox().containsPoint(p)) {
            map_press_ = mark.first;
            return true;
          }
        }
        return false;
      }
      if (mode_ != Mode::kFight) return false;
      pressed_ = battle_->Hit(t->getLocation(), fight_);
      return pressed_ != BattleStage::Click::kNone;
    };
    touch->onTouchEnded = [this](Touch* t, Event*) {
      if (mode_ == Mode::kExplore) {
        auto p = t->getLocation();
        if (map_press_ == "@open") {
          if (Rect(792, 485, 151, 42).containsPoint(p)) ToggleMap();
        } else if (overview_->Visible()) {
          if (overview_->Hit(p) == map_press_) MapChoice(map_press_);
        } else
          for (const auto& mark : pins_)
            if (mark.first == map_press_ && mark.second->getBoundingBox().containsPoint(p))
              WalkTo(mark.first);
        map_press_.clear();
        return;
      }
      auto hit = battle_->Hit(t->getLocation(), fight_);
      if (mode_ == Mode::kFight && hit == pressed_) Command(hit);
      pressed_ = BattleStage::Click::kNone;
    };
    touch->onTouchCancelled = [this](Touch*, Event*) { pressed_ = BattleStage::Click::kNone; };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    scheduleUpdate();
    return true;
  }
  void ClearInput() { keys_.clear(); }
  void update(float dt) override {
    if (!checks_.empty()) {
      if (++warmup_ > 5 && !capture_pending_) {
        if (reel_)
          CaptureWalk();
        else if (seam_checks)
          InspectSeams();
        else
          WalkChecks();
      }
      return;
    }
    Tick(std::min(dt, .10f));
    UpdateScene();
  }

 private:
  const Place& Here() const { return chapter_.places.at(place_); }
  void OpenTown() {
    model_=std::make_unique<MarketModel>(scenery_,"town");
    walk_=std::make_unique<WalkGrid>("town",*model_);
    place_=reel_ ? "market" : "forge";
    feet_=Here().hub;
    tracked_height_=model_->Ground(feet_);
    if(!walk_->Free(feet_)) throw std::runtime_error("Town entry obstructed");
    pitch_=CC_DEGREES_TO_RADIANS(24.f);
    RefreshCamera();
    UpdateActor();
  }
  void ReadDistrict() {
    int i=walk_->District(feet_);
    if(i<1 || i>int(chapter_.order.size())) return;
    const auto& next=chapter_.order[i-1];
    if(next==place_) return;
    place_=next;
    ++crossings_;
    if(hud_) RefreshSigns();
  }
  void RefreshSigns() {
    for (auto& sign : pins_) sign.second->removeFromParent();
    pins_.clear();
    title_->setString(Here().name);
    title_bg_->clear();
    title_bg_->drawSolidRect({16, 484}, {36 + title_->getContentSize().width, 523},
                             Color4F(.055f, .072f, .089f, .86f));
    title_bg_->drawSolidRect({16, 484}, {19, 523}, Color4F(.83f, .64f, .39f, 1));
    for (const auto& e : Here().exits) {
      auto* mark = PlaceLabel(hud_, chapter_.places.at(e.to).name, 11, Vec2::ZERO, {.5f, 0});
      mark->setCameraMask(kUI);
      pins_.emplace_back(e.to, mark);
    }
  }
  void ToggleMap() {
    if (mode_ != Mode::kExplore) return;
    if (overview_->Visible())
      overview_->Close();
    else {
      route_.clear();
      stride_ = 0;
      overview_->Open(Here());
    }
  }
  void MapChoice(const std::string& choice) {
    if (choice == "@close") {
      overview_->Close();
      return;
    }
    if (!choice.empty()) {
      overview_->Close();
      WalkTo(choice);
    }
  }
  bool WalkTo(const std::string& target) {
    const auto& e = Here().Via(target);
    std::vector<Vec2> route;
    Vec2 from=feet_;
    // Enter the lane at its closest visible-as-walkable point, then follow
    // its remaining bends. Movement and feet are never changed by a district.
    size_t first=0;
    for(size_t i=1;i+1<e.route.size();++i)
      if(feet_.distanceSquared(e.route[i])<feet_.distanceSquared(e.route[first]) && walk_->Clear(feet_,e.route[i])) first=i;
    for(size_t k=first;k<e.route.size();++k) {
      Vec2 p=e.route[k];
      auto segment=walk_->Path(from,p);
      if(segment.empty()) return false;
      route.insert(route.end(),segment.begin(),segment.end());
      from=p;
    }
    route_=std::move(route);route_index_=0;
    return !route_.empty();
  }
  void BuildHud() {
    hud_ = Node::create();
    addChild(hud_, 9);
    hud_->setCameraMask(kUI);
    title_bg_ = DrawNode::create();
    hud_->addChild(title_bg_);
    auto* tab = DrawNode::create();
    hud_->addChild(tab);
    tab->drawSolidRect({800, 489}, {943, 524}, Color4F(.055f, .072f, .089f, .85f));
    PlaceLabel(hud_, "M   第一章地图", 14, {818, 506});
    auto label = [&](const std::string& t, float size, Vec2 pos) {
      auto* l = Label::createWithSystemFont(t, "Microsoft YaHei", size);
      l->setAnchorPoint({0, .5f});
      l->setPosition(pos);
      l->enableShadow(Color4B(0, 0, 0, 195), {1, -1}, 1);
      hud_->addChild(l);
      return l;
    };
    title_ = label("", 19, {30, 503});
    guide_ = label("", 12.f, {20, 19});
    signal_ = Label::createWithSystemFont("!", "Microsoft YaHei", 26);
    signal_->setColor(Color3B(255, 203, 117));
    signal_->enableOutline(Color4B(46, 28, 24, 255), 2);
    addChild(signal_, 9);
    signal_->setCameraMask(kUI);
    guide_->setColor(Color3B(250, 241, 219));
    RefreshSigns();
    hud_->setCameraMask(kUI, true);
  }
  void Press(Key k) {
    if (!keys_.insert(k).second) return;
    if (mode_ == Mode::kFight) {
      using C = BattleStage::Click;
      if (k == Key::KEY_TAB)
        Switch(background_ == BattleBackground::kMarket ? BattleBackground::kChapter
                                                        : BattleBackground::kMarket);
      if (k == Key::KEY_A) Command(C::kMarket);
      if (k == Key::KEY_B) Command(C::kChapter);
      if (k == Key::KEY_1) Command(C::kCard1);
      if (k == Key::KEY_2) Command(C::kCard2);
      if (k == Key::KEY_3) Command(C::kCard3);
      if (k == Key::KEY_SPACE) Command(C::kEnd);
      if (k == Key::KEY_ENTER || k == Key::KEY_KP_ENTER) Command(C::kReturn);
      if (k == Key::KEY_ESCAPE) BeginReturn();
      return;
    }
    if (mode_ != Mode::kExplore) return;
    if (k == Key::KEY_M) {
      ToggleMap();
      return;
    }
    if (overview_->Visible()) {
      if (k == Key::KEY_ESCAPE) overview_->Close();
      return;
    }
    if (k == Key::KEY_TAB) {
      all_signs_ = !all_signs_;
      return;
    }
    if (k == Key::KEY_H) show_hud_ = !show_hud_;
    if (k == Key::KEY_ESCAPE) Director::getInstance()->end();
    if (k == Key::KEY_Q || k == Key::KEY_E) {
      yaw_ = std::clamp(yaw_ + (k == Key::KEY_Q ? -30.f : 30.f), -30.f, 30.f);
      RefreshCamera();
    }
    if (k == Key::KEY_R && place_ == "market") {
      guard_alive_ = true;
      must_leave_ring_ = false;
      route_.clear();
      yaw_ = 0;
      RefreshCamera();
      SetPoint(Here().hub);
    }
  }
  void SetPoint(Vec2 v) {
    feet_ = v;
    tracked_height_=model_->Ground(feet_);
    ReadDistrict();
    row_ = 0;
    stride_ = 0;
    phase_ = 0;
    UpdateActor();
  }
  void RefreshCamera() {
    const float dx=feet_.x+16.65f, dy=feet_.y-18.3f;
    float wide=std::clamp((17.5f-std::sqrt(dx*dx+dy*dy))/10.f,0.f,1.f);
    wide=wide*wide*(3.f-2.f*wide);
    float yaw=yaw_+4.f*(1.f-wide),pitch=pitch_+CC_DEGREES_TO_RADIANS(5.0f*wide);
    float distance=25.0f+9.3f*wide;
    Vec3 target(feet_.x,tracked_height_+1.30f,-feet_.y-1.50f);
    target.x+=( -16.65f-target.x)*wide*.25f;
    target.z+=(-19.f-target.z)*wide*.30f;
    auto proximity=[&](Vec2 centre,float inner_radius,float outer_radius) {
      float v=std::clamp((outer_radius-feet_.distance(centre))/(outer_radius-inner_radius),0.f,1.f);
      return v*v*(3.f-2.f*v);
    };
    const float mill=proximity({-12.15f,-3.92f},1.7f,7.2f);
    target.z+=4.2f*mill;target.y-=.76f*mill;distance+=2.0f*mill;
    yaw+=9.0f*mill;
    const float abbey=proximity({-16.95f,35.9f},3.2f,10.8f);
    target.y+=2.55f*abbey;target.z-=1.10f*abbey;
    distance+=6.8f*abbey;pitch-=CC_DEGREES_TO_RADIANS(2.4f*abbey);
    const float gate=proximity({20.f,-23.5f},3.7f,11.f);
    target.y+=2.12f*gate; distance+=5.5f*gate;
    const float fork=proximity({22.f,-59.45f},2.0f,14.2f);
    target.z-=1.85f*fork; target.y+=4.00f*fork; distance+=17.5f*fork; pitch-=CC_DEGREES_TO_RADIANS(4.f*fork);
    const float barn=proximity({2.25f,-51.9f},2.1f,6.3f);
    target.z-=.48f*barn; target.y+=.29f*barn; distance+=1.25f*barn;
    const float ferry=proximity({-4.5f,-41.7f},1.5f,10.5f);
    const float wharf=proximity({-24.1f,-39.7f},2.5f,11.5f);
    target.x+=2.15f*wharf-1.65f*ferry; target.z+=.58f*wharf;
    distance+=3.5f*wharf+1.7f*ferry;
    const float windmill=proximity({-41.f,-33.3f},2.0f,12.f);
    const float lock_gate=proximity({-19.2f,-29.5f},1.6f,9.4f);
    target.y+=1.46f*windmill+1.06f*lock_gate;
    target.x-=.70f*windmill+.54f*lock_gate;
    distance+=3.35f*windmill+1.25f*lock_gate;
    const float river_home=proximity({-16.38f,-10.86f},1.15f,6.8f);
    const float homes=proximity({-34.55f,1.18f},2.4f,11.0f);
    target.x+=.83f*river_home;
    target.z-=.72f*river_home+1.65f*homes;target.y+=.93f*river_home+1.04f*homes;
    distance-=1.20f*river_home;distance+=2.6f*homes;
    const float wayside=proximity({44.25f,-48.75f},2.15f,9.5f);
    const float orchard=proximity({50.85f,-32.35f},2.6f,12.0f);
    target.x-=.33f*wayside+2.24f*orchard;
    target.z-=1.51f*wayside+1.10f*orchard;
    target.y+=1.57f*wayside+1.27f*orchard;
    distance+=2.50f*wayside+4.20f*orchard;
    const float store=proximity({43.85f,-1.36f},2.26f,10.2f);
    const float eastern_gate=proximity({53.80f,-24.35f},2.04f,6.35f);
    target.x+=.95f*store; target.z-=1.63f*store;
    target.y+=1.42f*store+1.20f*eastern_gate; distance+=4.0f*store+4.60f*eastern_gate;
    const float crown=proximity({8.65f,33.65f},2.0f,10.2f);
    const float waterfall=proximity({4.05f,50.35f},1.95f,9.4f);
    const float arsenal=proximity({25.f,30.30f},2.0f,8.4f);
    const float pass=proximity({-6.75f,47.13f},2.35f,8.7f);
    target.x+=6.24f*waterfall; target.z-=1.30f*arsenal+2.92f*waterfall+1.75f*pass;
    target.y+=1.45f*arsenal+1.32f*pass-1.69f*crown;
    distance+=3.55f*arsenal+4.75f*pass+13.35f*crown+16.75f*waterfall;
    distance_=distance;
    if (battle_camera_) {
      const auto& cfg = model_->meta["encounter"];
      auto b = Read3(cfg["battle_focus"]);
      target = {b.x, b.z, -b.y};
      pitch = CC_DEGREES_TO_RADIANS(cfg["battle_pitch"].GetFloat());
      yaw = cfg["battle_yaw"].GetFloat();
      distance = cfg["battle_distance"].GetFloat();
    }
    actual_yaw_=yaw;
    const float angle = CC_DEGREES_TO_RADIANS(yaw);
    right_ = {std::cos(angle), 0, -std::sin(angle)};
    Vec3 back(std::sin(angle) * std::cos(pitch), std::sin(pitch),
              std::cos(angle) * std::cos(pitch));
    eye_ = target + back * distance;
    forward_ = -back;
    camera_->setPosition3D(eye_);
    camera_->lookAt(target, Vec3::UNIT_Y);
  }
  Vec2 Input() const {
    auto held = [this](Key k) { return keys_.count(k) != 0; };
    Vec2 v(float(held(Key::KEY_D) || held(Key::KEY_RIGHT_ARROW)) -
               float(held(Key::KEY_A) || held(Key::KEY_LEFT_ARROW)),
           float(held(Key::KEY_W) || held(Key::KEY_UP_ARROW)) -
               float(held(Key::KEY_S) || held(Key::KEY_DOWN_ARROW)));
    if (v.lengthSquared() > 1.f) v.normalize();
    return v;
  }
  bool CanStand(Vec2 p) const { return walk_->Free(p); }
  void Walk(Vec2 input, float dt) {
    Vec2 walk(right_.x * input.x + right_.z * input.y, -right_.z * input.x + right_.x * input.y);
    Vec2 start = feet_;
    float remaining = kSpeed * dt;
    // Bound each collision step in metres. Apply axes independently to slide along a counter.
    while (walk.lengthSquared() > .0001f && remaining > 0) {
      float step = std::min(.055f, remaining);
      remaining -= step;
      const Vec2 combined = feet_ + walk * step;
      if (walk_->Step(feet_, combined)) {
        feet_ = combined;
        continue;
      }
      Vec2 px(combined.x, feet_.y);
      if (walk_->Step(feet_, px)) feet_ = px;
      Vec2 py(feet_.x, combined.y);
      if (walk_->Step(feet_, py)) feet_ = py;
    }
    float moved = feet_.distance(start);
    if (input.lengthSquared() > .001f)
      row_ = std::abs(input.x) > std::abs(input.y) ? (input.x < 0 ? 1 : 2) : (input.y > 0 ? 3 : 0);
    if (moved > .0001f) {
      phase_ = std::fmod(phase_ + moved / .27f, 4.f);
      stride_ = int(phase_);
    } else {
      stride_ = 0;
      phase_ = 0;
    }
  }
  void UpdateActor() {
    model_->Sync(eye_, forward_, right_, {feet_.x, model_->Ground(feet_), -feet_.y},
                 {float(stride_), float(row_)}, clock_, battle_camera_ ? 0 : actual_yaw_, !battle_camera_,
                 feet_.distance(model_->encounter_foot)<18.f && guard_alive_ && !battle_camera_);
  }
  void UpdateScene() {
    RefreshCamera();
    UpdateActor();
    if (!battle_) return;
    hud_->setVisible(!battle_camera_ && show_hud_);
    const std::string guide = place_=="boss" ? "裂泉广场　　北侧通断钟楼，南侧下大石阶　　M 地图" :
        place_=="high_chapel" ? "上城断钟楼　　西南回广场，东南沿山径下石阶　　M 地图" :
        place_=="sTop" ? "广场大石阶　　阶顶进圆广场，东侧山径通钟楼　　M 地图" :
        "WASD / 方向键 移动　　M 地图　　Tab 路标　　Q / E 转向";
    if (guide_->getString() != guide) guide_->setString(guide);
    for (size_t i = 0; i < pins_.size(); ++i) {
      auto* mark = pins_[i].second;
      const auto& e = Here().exits[i];
      Vec2 p = camera_->projectGL({e.end.x, model_->Ground(e.end) + .74f, -e.end.y});
      p.x = std::clamp(p.x, mark->getContentSize().width * .5f + 5,
                       kWidth - mark->getContentSize().width * .5f - 5);
      p.y = std::clamp(p.y, 38.f, kHeight - 77);
      mark->setPosition(p);
      mark->setVisible(all_signs_ || feet_.distance(e.end) < 3.15f);
    }
    bool alert = mode_ == Mode::kEntering && !battle_camera_;
    bool nearby = mode_ == Mode::kExplore && place_ == "market" && guard_alive_ && show_hud_ &&
                  feet_.distance(model_->encounter_foot) < 2.85f;
    signal_->setVisible(alert || nearby);
    if (signal_->isVisible()) {
      signal_->setString(alert ? "!" : "哥布林士兵");
      signal_->setScale(alert ? 1.f : .53f);
      Vec2 anchor = camera_->projectGL(model_->guard->getPosition3D() + Vec3(0, 1.94f, 0));
      signal_->setPosition(anchor);
    }
    battle_->SetVisible(battle_camera_);
    const bool live = !battle_camera_ || background_ == BattleBackground::kMarket;
    pass_->SetFocusOffset(battle_camera_ ? 8.6f : 25.f-distance_);
    screen_->setVisible(live);
    pass_->setVisible(live);
    if (battle_camera_) battle_->Draw(fight_, background_, clock_);
    curtain_->clear();
    if (mode_ == Mode::kEntering || mode_ == Mode::kReturning) {
      float height = std::min(age_ / .24f, (.50f - age_) / .24f);
      height = std::clamp(height, 0.f, 1.f) * .51f * kHeight;
      const Color4F ink(.045f, .051f, .065f, 1);
      curtain_->drawSolidRect({0, 0}, {kWidth, height}, ink);
      curtain_->drawSolidRect({0, kHeight - height}, {kWidth, kHeight}, ink);
    }
  }
  void Switch(BattleBackground bg) {
    background_ = bg;
    UpdateScene();
  }
  void Command(BattleStage::Click cmd) {
    using C = BattleStage::Click;
    if (mode_ != Mode::kFight) return;
    switch (cmd) {
      case C::kMarket:
        Switch(BattleBackground::kMarket);
        break;
      case C::kChapter:
        Switch(BattleBackground::kChapter);
        break;
      case C::kCard1:
      case C::kCard2:
      case C::kCard3:
        fight_.Play(size_t(int(cmd) - int(C::kCard1)));
        break;
      case C::kEnd:
        fight_.EndTurn();
        break;
      case C::kReturn:
        if (fight_.finished()) BeginReturn();
        break;
      case C::kNone:
        break;
    }
  }
  void BeginReturn() {
    if (mode_ != Mode::kFight) return;
    mode_ = Mode::kReturning;
    age_ = 0;
    keys_.clear();
  }
  bool ClearApproach() const {
    // Sample the short contact segment in world metres, so a nearby wall
    // cannot start an encounter through its solid footprint.
    for (int i = 1; i <= 8; ++i) {
      Vec2 p = feet_ + (model_->encounter_foot - feet_) * (i / 8.f);
      if (!CanStand(p)) return false;
    }
    return true;
  }
  void Tick(float dt) {
    clock_ += dt;
    if (mode_ == Mode::kFight) {
      fight_.Tick(dt);
      return;
    }
    if (mode_ == Mode::kExplore) {
      if (overview_ && overview_->Visible()) return;
      Vec2 before = feet_;
      Vec2 input = Input();
      float duration = dt;
      if (input.lengthSquared() > .001f)
        route_.clear();
      else if (route_index_ < route_.size()) {
        Vec2 delta = route_[route_index_] - feet_;
        float distance = delta.length();
        if (distance < .024f) {
          ++route_index_;
          return;
        }
        Vec2 dir = delta / distance;
        input = {right_.x * dir.x - right_.z * dir.y, right_.z * dir.x + right_.x * dir.y};
        duration = std::min(dt, distance / kSpeed);
      }
      Walk(input, duration);
      tracked_height_+=(model_->Ground(feet_)-tracked_height_)*(1.f-std::exp(-10.f*dt));
      if (feet_.distanceSquared(before) < .00000001f) return;
      ReadDistrict();
      if (place_ == "market" && guard_alive_) {
        float distance = feet_.distance(model_->encounter_foot),
              radius = model_->meta["encounter"]["radius"].GetFloat();
        if (distance > radius + .34f) must_leave_ring_ = false;
        if (!must_leave_ring_ && distance <= radius && ClearApproach()) {
          mode_ = Mode::kEntering;
          age_ = 0;
          stride_ = 0;
          route_.clear();
          keys_.clear();
          ++encounters_;
          return;
        }
      }
      return;
    }
    float previous = age_;
    age_ += dt;
    if (previous < .25f && age_ >= .25f) {
      battle_camera_ = mode_ == Mode::kEntering;
      if (battle_camera_)
        fight_.Start(model_->meta["encounter"]["seed"].GetUint64());
      else {
        if (fight_.state().phase == deck::Phase::kWon) guard_alive_ = false;
        if (fight_.state().phase == deck::Phase::kLost) SetPoint(chapter_.places.at("market").hub);
        must_leave_ring_ = true;
      }
      RefreshCamera();
    }
    if (age_ >= .50f) {
      mode_ = battle_camera_ ? Mode::kFight : Mode::kExplore;
      age_ = 0;
      keys_.clear();
    }
  }
  void KeyEvent(Key key, bool on) {
    EventKeyboard event(key, on);
    getEventDispatcher()->dispatchEvent(&event);
  }
  void Tap(Key k) {
    KeyEvent(k, true);
    KeyEvent(k, false);
  }
  void Advance(float seconds) {
    while (seconds > .000001f) {
      float h = std::min(seconds, 1.f / 60);
      Tick(h);
      seconds -= h;
    }
    UpdateScene();
  }
  void Hold(Key k, float seconds) {
    KeyEvent(k, true);
    Advance(seconds);
    KeyEvent(k, false);
  }
  void Check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
    std::ofstream(checks_ / "verification.txt", std::ios::app) << "PASS " << message << "\n";
  }
  void SaveFrame(const std::string& name) {
    capture_pending_ = true;
    utils::captureScreen(
        [this](bool ok, const std::string&) {
          if (!ok) {
            result_ = 3;
            Director::getInstance()->end();
            return;
          }
          ++phase_check_;
          capture_pending_ = false;
        },
        (checks_ / name).u8string());
  }
  void Need(bool condition, const std::string& what) {
    if (!condition)
      throw std::runtime_error(what + " in " + place_ + " (" + std::to_string(feet_.x) + ", " +
                               std::to_string(feet_.y) + ")");
  }
  void TravelTo(Vec2 goal) {
    route_ = walk_->Path(feet_, goal);
    route_index_ = 0;
    Need(!route_.empty(),
         "No walkable route to " + std::to_string(goal.x) + ", " + std::to_string(goal.y));
    for (int i = 0; i < 2400 && route_index_ < route_.size(); ++i) {
      Need(mode_ == Mode::kExplore, "Unexpected interruption");
      const float prev = model_->Ground(feet_);
      Tick(1.f / 60);
      Need(std::abs(model_->Ground(feet_) - prev) < .187f, "Skipped a riser");
    }
    UpdateScene();
    Need(feet_.distance(goal) < .04f,
         "Walk missed target " + std::to_string(goal.x) + ", " + std::to_string(goal.y));
  }
  std::set<std::pair<std::string,std::string>> checked_roads_;
  void Cross(const std::string& to) {
    auto from=place_;
    auto* model=model_.get(); auto* hero=model_->hero;
    if (from=="market" && to=="post") {
      ToggleMap(); Need(overview_->Visible(),"Map did not open");
      MapChoice(to);
      Need(!overview_->Visible() && !route_.empty(),"Map route not accepted");
    } else Need(WalkTo(to),"No route to "+to);
    const auto upper = [](const std::string& id) {
      return id=="armory" || id=="viaduct" || id=="falls" || id=="northgate";
    };
    for(int i=0;i<3600 && route_index_<route_.size();++i) {
      auto p=feet_; auto eye=eye_; Tick(1.f/60);RefreshCamera();
      if(upper(from) || upper(to))
        Need(std::abs(model_->Ground(feet_)-model_->Ground(p))<.187f,
             "Upper lane jumped in height near "+std::to_string(feet_.x)+", "+std::to_string(feet_.y));
      Need(mode_==Mode::kExplore && p.distance(feet_)<=kSpeed/60.f+.001f,"Passage interrupted or feet jumped");
      Need(place_==from || place_==to,"The lane crossed a third district on the way from "+from+" to "+to);
      Need(eye.distance(eye_)<.30f && model==model_.get() && hero==model_->hero,"Camera jumped or world was replaced");
    }
    Need(place_==to && feet_.distance(Here().hub)<.04f,"Did not arrive at "+to);
    checked_roads_.emplace(from,to);
    Check(true,from+" -> "+to+" continuous player, camera and resident mesh");
    UpdateScene();
  }
  void InspectSeams() {
    struct View { float x, y, yaw; const char* file; };
    static const View views[] = {
      {27.0f, -5.8f, 0.f, "01-east-houses.png"},
      {19.45f, 2.95f, 0.f, "02-upper-market.png"},
      {12.16f, 8.94f, 0.f, "03-guard-steps.png"},
      {9.9f, -1.5f, -30.f, "04-road-fork.png"},
      {3.6f, -.8f, 0.f, "05-forge-yard.png"},
      {-18.15f, 28.1f, 0.f, "06-plaza-north.png"},
      {27.0f, -5.8f, 30.f, "07-east-return.png"},
      {18.9f, 6.35f, 30.f, "08-market-shoulder.png"},
      {7.80f, 33.50f, 0.f, "09-viaduct-gorge.png"},
      {34.10f, 21.93f, 0.f, "10-lower-ward-landing.png"},
      {30.06f, 30.70f, 0.f, "11-joined-upper-court.png"},
      {19.85f, 32.94f, -30.f, "12-bridge-abutment.png"},
    };
    if (phase_check_ >= static_cast<int>(sizeof(views)/sizeof(views[0]))) {
      result_=0; Director::getInstance()->end(); return;
    }
    const auto& v=views[phase_check_];
    show_hud_=false; guard_alive_=false; yaw_=v.yaw;
    SetPoint({v.x,v.y}); UpdateScene(); SaveFrame(v.file);
  }
  void WalkChecks() {
    switch(phase_check_) {
      case 0:
        show_hud_=false;guard_alive_=false;UpdateScene();SaveFrame("01-forge.png");return;
      case 1:
        Cross("market");SaveFrame("02-market.png");return;
      case 2:
        Cross("post");SaveFrame("03-watch.png");return;
      case 3:
        Cross("forge");Cross("bridge");TravelTo({-11.9f,-3.58f});SaveFrame("04-river.png");return;
      case 4:
        Advance(.77f);SaveFrame("05-river-running.png");return;
      case 5:
        TravelTo({-7.95f,-2.58f});
        Hold(Key::KEY_D,.76f); Need(place_=="forge","Keyboard bridge exit");
        Hold(Key::KEY_A,.80f); Need(place_=="bridge","Keyboard bridge return");
        Check(true,"Keyboard crosses the same bridge in both directions without a zone cut");
        Cross("sTop");
        for(int k=0;k<15;++k) {
          const Vec2 t(-15.45f,5.49f-4.52f+1.44f+(k+.49f)*.39f);
          TravelTo(t);
          Need(std::abs(model_->Ground(feet_)-(.48f+.168f*(k+1)))<.006f,"Stair rise mismatch");
        }
        Check(true,"15 individual treads, 2.52 m total rise");SaveFrame("06-stair.png");return;
      case 6:
        Cross("boss");SaveFrame("07-fountain.png");return;
      case 7: {
        Need(!walk_->Free({-16.65f,19.f}) && !walk_->Free({-12.95f,-7.25f}),"Basin or millrace is walkable");
        for(int k=0;k<=72;++k) {
          float a=-1.5707963f+6.2831853f*k/72;
          Vec2 p(-16.65f+5.18f*std::cos(a),19.f+5.18f*std::sin(a));
          if(k==0)TravelTo(p);
          else {Need(walk_->Clear(feet_,p),"Blocked ring"); TravelTo(p);}
        }
        Check(true,"Unbroken 360 degree circuit around the fountain, basin and wheel excluded");
        Cross("high_chapel");SaveFrame("08-belfry.png");return;
      }
      case 8:
        Cross("sTop");Cross("high_chapel");Cross("boss");Cross("sTop");Cross("bridge");
        Cross("forge");Cross("post");Cross("market");Cross("forge");Cross("market");
        Check(checked_roads_.size()>=16,"Original districts still connected in both directions");
        guard_alive_=true;
        route_=walk_->Path(feet_,model_->encounter_foot);route_index_=0;
        Need(!route_.empty(),"Goblin cannot be approached");
        for(int k=0;k<1300 && mode_!=Mode::kFight;++k)Tick(1.f/60);
        Need(mode_==Mode::kFight,"Goblin battle did not start");UpdateScene();SaveFrame("09-market-battle.png");return;
      case 9:
        Tap(Key::KEY_B);UpdateScene();
        Need(background_==BattleBackground::kChapter,"Chapter battle backdrop");SaveFrame("10-chapter-battle.png");return;
      case 10:
        Tap(Key::KEY_ESCAPE);Advance(.7f);
        Check(mode_==Mode::kExplore && place_=="market","Both market backdrops, battle and return");
        show_hud_=true;Tap(Key::KEY_M);UpdateScene();SaveFrame("11-map.png");return;
      case 11:
        if(overview_->Visible()) ToggleMap();
        guard_alive_=false; show_hud_=false;
        Cross("south"); SaveFrame("12-south-gate.png"); return;
      case 12:
        Cross("toll"); SaveFrame("13-grain-levy.png"); return;
      case 13:
        Cross("start"); SaveFrame("14-outer-crossroads.png"); return;
      case 14:
        Cross("barn"); SaveFrame("15-threshing-barn.png"); return;
      case 15:
        TravelTo({2.048f,-50.080f});
        Need(std::abs(model_->Ground(feet_)-(-.48f+.426f))<.012f,"Grain stair landing height");
        TravelTo({2.419f,-48.783f}); TravelTo(Here().hub);
        Check(true,"Three separate 142 mm risers, entered the barn and returned through open doors");
        Cross("wood"); SaveFrame("16-ferry-east.png"); return;
      case 16:
        Cross("dock"); SaveFrame("17-river-wharf.png"); return;
      case 17:
        TravelTo({-25.0f,-43.38f});
        for(int i=0;i<9;++i) {
          TravelTo({-24.10f+(i+.5f)*.36f,-43.38f});
          Need(std::abs(model_->Ground(feet_)-(.18f-(i+1)*.16f))<.013f,"Lower wharf tread height");
        }
        TravelTo({-17.45f,-42.65f}); Check(true,"Nine 160 mm risers down to cargo berth");
        SaveFrame("18-loading-berth.png"); return;
      case 18:
        TravelTo(Here().hub); Cross("watergate"); SaveFrame("19-old-water-gate.png"); return;
      case 19:
        Cross("mill"); SaveFrame("20-broken-sail-mill.png"); return;
      case 20:
        TravelTo({-32.05f,-34.20f});
        for(int i=0;i<6;++i) {
          TravelTo({-32.05f,-34.f+(i+.5f)*.54f});
          Need(std::abs(model_->Ground(feet_)-(.56f+.14f*(i+1)))<.012f,"Malt stair tread height");
        }
        TravelTo({-32.12f,-28.95f}); Check(true,"Six 140 mm steps connect mill yard to the upper lane");
        SaveFrame("21-malt-stair.png"); return;
      case 21:
        TravelTo(Here().hub);
        Cross("dock"); Cross("mill"); Cross("watergate");
        Cross("wheel"); SaveFrame("22-riverbend-mill.png"); return;
      case 22:
        Cross("homes"); SaveFrame("23-west-houses.png"); return;
      case 23:
        TravelTo({-34.23f,3.02f});
        for(int i=0;i<7;++i) {
          TravelTo({-34.23f,3.24f+(i+.5f)*.48f});
          Need(std::abs(model_->Ground(feet_)-(1.85f+.16f*(i+1)))<.012f,"Residential stair height");
        }
        TravelTo({-34.23f,7.09f}); SaveFrame("24-hill-landing.png"); return;
      case 24:
        TravelTo(Here().hub); Cross("boss"); Cross("homes"); Cross("watergate"); Cross("homes");
        Cross("wheel");
        TravelTo({-20.74f,-8.23f});
        for(int i=0;i<7;++i) {
          TravelTo({-20.74f,-8.03f+(i+.5f)*.46f});
          Need(std::abs(model_->Ground(feet_)-(-1.12f+.16f*(i+1)))<.012f,"Mill stair height");
        }
        Check(true,"Seven distinct 160 mm treads on each of the residential and mill stairs");
        TravelTo(Here().hub); Cross("bridge"); Cross("wheel"); Cross("watergate"); Cross("dock");
        Cross("wood"); Cross("barn");
        Cross("start"); Cross("chapel"); SaveFrame("25-wayside-chapel.png"); return;
      case 25:
        TravelTo({44.20f,-43.76f});
        Need(!walk_->Free({42.53f,-44.70f}) && !walk_->Free({45.88f,-44.70f}),"Side wall collision");
        Check(true,"Walked through the open chapel entrance and checked both masonry side walls");
        TravelTo(Here().hub); Cross("orchard"); SaveFrame("26-orchard-terraces.png"); return;
      case 26: {
        const float z0=model_->Ground(feet_);
        TravelTo({53.74f,-25.13f});
        Need(model_->Ground(feet_)>z0+1.0f,"Upper orchard lane grade");
        Check(true,"Walked the upper orchard road and gained elevation at the eastern sill");
        TravelTo({53.79f,-22.42f});
        Need(!walk_->Free({51.82f,-24.43f}) && !walk_->Free({55.69f,-24.43f}),"Gate post collision");
        TravelTo({53.34f,-27.56f});
        Check(true,"Crossed the oak gateway, checked its piers and returned to the orchard");
        SaveFrame("27-orchard-upper.png"); return;
      }
      case 27:
        TravelTo(Here().hub); TravelTo({43.67f,-33.60f}); TravelTo(Here().hub);
        Cross("eastgate"); TravelTo({53.72f,-26.38f}); SaveFrame("28-east-orchard-gate.png"); return;
      case 28:
        TravelTo({53.80f,-22.10f}); Cross("store"); SaveFrame("29-storehouse-row.png"); return;
      case 29:
        TravelTo({44.08f,.85f});
        for (int i=0;i<3;++i) {
          TravelTo({44.08f,1.11f+(i+.5f)*.36f});
          Need(std::abs(model_->Ground(feet_)-(1.12f+.145f*(i+1)))<.012f,"Loading step height");
        }
        TravelTo({44.08f,2.65f});
        Need(std::abs(model_->Ground(feet_)-1.555f)<.012f,"Packing hall apron");
        TravelTo(Here().hub); TravelTo({51.72f,2.67f});
        for(int i=0;i<8;++i) {
          TravelTo({51.72f,2.98f+(i+.5f)*.46f});
          Need(std::abs(model_->Ground(feet_)-(1.12f+.1575f*(i+1)))<.012f,"Warehouse stair height");
        }
        TravelTo({51.36f,8.37f}); Check(true,"Three loading steps and eight warehouse street treads match the rendered stone");
        SaveFrame("30-upper-street.png"); return;
      case 30:
        TravelTo(Here().hub); Cross("post"); Cross("store"); Cross("market");
        Cross("store"); Cross("eastgate"); Cross("orchard"); Cross("chapel"); Cross("start"); Cross("toll"); Cross("south"); Cross("market");
        Cross("post");
        TravelTo({41.75f,31.1f}); TravelTo({41.72f,34.06f});
        for(int i=0;i<17;++i){
          Vec2 tread(41.39f-.26f*i,34.06f);
          TravelTo(tread);
          Need(std::abs(model_->Ground(tread)-(4.66f+.18f*(i+1)))<.025f,"Relocated watch stair rise");
        }
        TravelTo({35.65f,34.06f}); TravelTo({37.02f,34.06f});
        for(int i=16;i>=0;--i)TravelTo({41.39f-.26f*i,34.06f});
        TravelTo({41.72f,34.06f}); TravelTo({41.75f,31.1f}); TravelTo(Here().hub);
        Check(true,"Relocated lookout gallery reached and returned over all 17 timber treads");
        Cross("armory"); SaveFrame("31-upper-armory.png"); return;
      case 31:
        Cross("viaduct"); SaveFrame("32-kings-viaduct.png"); return;
      case 32:
        Cross("falls"); SaveFrame("33-snowmelt-falls.png"); return;
      case 33:
        Cross("northgate"); SaveFrame("34-snowline-pass.png"); return;
      case 34:
        TravelTo({-7.20f,49.49f}); TravelTo({-6.71f,52.12f}); TravelTo(Here().hub);
        Cross("high_chapel"); Cross("northgate"); Cross("viaduct"); Cross("northgate");
        Cross("falls"); Cross("viaduct"); Cross("armory"); Cross("boss"); Cross("armory");
        Cross("store"); Cross("armory"); Cross("post");
        for(const auto& r:chapter_.roads) {
          Need(checked_roads_.count({r.a,r.b}) && checked_roads_.count({r.b,r.a}),"Missing actual crossing: "+r.a+" / "+r.b);
        }
        Check(true,std::to_string(chapter_.roads.size())+" map roads traversed both directions"); 
        result_=0; Director::getInstance()->end(); return;
      default:result_=0;Director::getInstance()->end();return;
    }
  }
  int film_leg_=0,film_rest_=0;
  void CaptureWalk() {
    show_hud_=true;guard_alive_=false;
    if(route_index_>=route_.size() && ++film_rest_>3) {
      film_rest_=0;
      const char* leg[]={"forge","bridge","sTop","boss","high_chapel"};
      if(film_leg_==5){Check(place_=="high_chapel","Uncut market-to-belfry walk");result_=0;Director::getInstance()->end();return;}
      Need(WalkTo(leg[film_leg_++]),"Film route blocked");
    }
    Need(phase_check_<1650,"Walk reel timed out"); RecordFilmFrame();
  }
  void RecordFilmFrame() {
    for (int i = 0; i < 2; ++i) Tick(1.f / 48);
    UpdateScene();
    std::ostringstream file;
    file << std::setw(4) << std::setfill('0') << phase_check_ << ".png";
    SaveFrame(file.str());
  }

  Chapter chapter_;
  std::string place_, destination_, map_press_;
  Node* scenery_ = nullptr;
  DrawNode* title_bg_ = nullptr;
  Label* title_ = nullptr;
  std::unique_ptr<Overview> overview_;
  std::unique_ptr<WalkGrid> walk_;
  std::vector<std::pair<std::string, Label*>> pins_;
  std::vector<Vec2> route_;
  size_t route_index_ = 0;
  bool all_signs_ = false;
  int crossings_ = 0;
  std::unique_ptr<MarketModel> model_;
  std::unique_ptr<BattleStage> battle_;
  Encounter fight_;
  Mode mode_ = Mode::kExplore;
  BattleBackground background_ = BattleBackground::kMarket;
  BattleStage::Click pressed_ = BattleStage::Click::kNone;
  Camera* camera_ = nullptr;
  Node* hud_ = nullptr;
  Node* screen_ = nullptr;
  WorldPass* pass_ = nullptr;
  DrawNode* curtain_ = nullptr;
  Label* guide_ = nullptr;
  Label* signal_ = nullptr;
  bool guard_alive_ = true, must_leave_ring_ = false, battle_camera_ = false, show_hud_ = true;
  float age_ = 0;
  int encounters_ = 0;
  Vec3 target_, eye_, forward_, right_;
  Vec2 feet_, crossing_offset_;
  float actual_yaw_=0,tracked_height_=0;
  float distance_ = 26, pitch_ = 0, yaw_ = 0, clock_ = 0, phase_ = 0;
  int row_ = 0, stride_ = 0, warmup_ = 0, phase_check_ = 0;
  bool capture_pending_ = false;
  std::set<Key> keys_;
  fs::path checks_;
  int& result_;
  bool reel_ = false;
};

class App final : public Application {
 public:
  App(fs::path checks, bool reel) : checks_(std::move(checks)), reel_(reel) {}
  int status = 1;
  bool applicationDidFinishLaunching() override {
    if (!checks_.empty()) {
      glfwInit();
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
      glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    }
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    float width = std::max(640.f, std::min({1440.f, (work.right - work.left) * .92f,
                                            (work.bottom - work.top - 64) * 16.f / 9.f}));
    if (!checks_.empty()) width = reel_ ? 960.f : 1920.f;
    auto* view =
        GLViewImpl::createWithRect("河谷镇 · 第一章探索试玩", {0, 0, width, width * 9 / 16}, 1, true);
    if (!view) return false;
    auto* d = Director::getInstance();
    d->setOpenGLView(view);
    FileUtils::getInstance()->addSearchPath(fs::current_path().generic_u8string() + "/", true);
    view->setDesignResolutionSize(kWidth, kHeight, ResolutionPolicy::SHOW_ALL);
    d->setAnimationInterval(1.f / 60);
    d->setProjection(Director::Projection::_2D);
    d->setDisplayStats(false);
    stage_ = new MarketScene(checks_, status, reel_);
    if (!stage_->init()) {
      stage_->release();
      stage_ = nullptr;
      return false;
    }
    stage_->autorelease();
    d->runWithScene(stage_);
    if (checks_.empty()) status = 0;
    return true;
  }
  void applicationDidEnterBackground() override {
    if (stage_ && checks_.empty()) stage_->ClearInput();
  }
  void applicationWillEnterForeground() override {}

 private:
  fs::path checks_;
  MarketScene* stage_ = nullptr;
  bool reel_ = false;
};
}  // namespace market

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  namespace fs = std::filesystem;
  SetProcessDPIAware();
  wchar_t path[32768];
  GetModuleFileNameW(nullptr, path, 32768);
  int argc = 0;
  auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  fs::path checks;
  bool reel = argc == 3 && std::wstring(argv[1]) == L"--capture-walk";
  market::join_checks_only = argc == 3 && std::wstring(argv[1]) == L"--join-checks";
  market::seam_checks = argc == 3 && std::wstring(argv[1]) == L"--seam-checks";
  bool check_study = argc == 3 && (std::wstring(argv[1]) == L"--road-checks" || market::join_checks_only || market::seam_checks);
  if (argc == 3 && (std::wstring(argv[1]) == L"--smoke" || check_study || reel))
    checks = fs::absolute(argv[2]);
  LocalFree(argv);
  try {
    fs::current_path(fs::path(path).parent_path());
    if (!checks.empty()) {
      fs::create_directories(checks);
      std::ofstream(checks / "verification.txt", std::ios::trunc)
          << "River Road: native Cocos2d-x walk and reciprocal joins\n";
    }
    market::App app(checks, reel);
    app.run();
    return app.status;
  } catch (const std::exception& e) {
    if (checks.empty())
      MessageBoxA(nullptr, e.what(), "Chapter One", MB_ICONERROR);
    else
      std::ofstream(checks / "error.txt") << e.what();
    return 2;
  }
}
