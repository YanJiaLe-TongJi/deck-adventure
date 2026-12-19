#include "view/hd2d/block_stage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numeric>
#include <utility>

#include "2d/CCCameraBackgroundBrush.h"
#include "core/mesh_batch.h"
#include "json/document.h"

namespace arena::hd2d {
namespace {
using namespace cocos2d;
namespace ex = exploration;
constexpr auto kScreen = static_cast<unsigned short>(CameraFlag::USER3);
constexpr char kPath[] = "hd2d/blocks/";

Vec3 V(const rapidjson::Value& p) { return {p[0].GetFloat(), p[1].GetFloat(), p[2].GetFloat()}; }
Vec2 Pair(const rapidjson::Value& p) { return {p[0].GetFloat(), p[1].GetFloat()}; }
class BlockMesh final : public Sprite3D {
 public:
  static BlockMesh* Create(const unsigned char* bytes, size_t vertices, size_t count,
                          backend::ProgramState* state, Texture2D* texture) {
    std::vector<float> xyz, normals, uv;
    xyz.reserve(vertices * 3);
    normals.reserve(vertices * 3);
    uv.reserve(vertices * 2);
    for (size_t i = 0; i < vertices; ++i) {
      float v[8];
      std::memcpy(v, bytes + i * sizeof(v), sizeof(v));
      xyz.insert(xyz.end(), v, v + 3);
      normals.insert(normals.end(), v + 3, v + 6);
      uv.insert(uv.end(), v + 6, v + 8);
    }
    Mesh::IndexArray indices(count);
    for (size_t i = 0; i < count; ++i) {
      uint16_t index;
      std::memcpy(&index, bytes + vertices * 32 + i * 2, 2);
      if (index >= vertices) return nullptr;
      indices[i] = index;
    }
    auto* mesh = Mesh::create(xyz, normals, uv, indices);
    auto* node = new BlockMesh();
    auto* material = Material::createWithProgramState(state);
    if (!mesh || !material || !node->init()) {
      node->release();
      return nullptr;
    }
    node->autorelease();
    node->addMesh(mesh);
    node->setMaterial(material);
    mesh->setTexture(texture);
    material->getStateBlock().setCullFace(false);
    material->getStateBlock().setDepthTest(true);
    material->getStateBlock().setDepthWrite(true);
    node->setForceDepthWrite(true);
    node->setCameraMask(kWorldMask);
    return node;
  }
};

template <typename T>
void Uniform(backend::ProgramState* state, const char* name, const T& value) {
  state->setUniform(state->getUniformLocation(name), &value, sizeof(value));
}
}  // namespace
using namespace cocos2d;

BlockStage* BlockStage::Attach(Scene* scene) {
  auto* stage = new BlockStage();
  if (!stage->init() || !stage->LoadAtlas()) {
    stage->release();
    return nullptr;
  }
  stage->autorelease();
  scene->addChild(stage, -4);
  stage->Hide();
  stage->scheduleUpdate();
  return stage;
}

bool BlockStage::LoadAtlas() {
  const auto path = std::string(kPath) + "atlas.json";
  rapidjson::Document doc;
  doc.Parse(FileUtils::getInstance()->getStringFromFile(path).c_str());
  if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("map") || !doc["map"].IsString() ||
      !doc.HasMember("size") || !deck::MeshBatch::Vector(doc["size"], 2) ||
      !doc.HasMember("sites") || !doc["sites"].IsObject() ||
      !doc.HasMember("blocks") || !doc["blocks"].IsObject())
    return false;
  map_id_ = doc["map"].GetString();
  image_size_ = Pair(doc["size"]);
  if (image_size_.x <= 0 || image_size_.y <= 0) return false;
  for (auto i = doc["sites"].MemberBegin(); i != doc["sites"].MemberEnd(); ++i) {
    if (!i->value.IsObject() || !i->value.HasMember("pin") ||
        !deck::MeshBatch::Vector(i->value["pin"], 2) || !i->value.HasMember("exits") ||
        !i->value["exits"].IsObject())
      return false;
    Site& site = sites_[i->name.GetString()];
    site.pin = Pair(i->value["pin"]);
    const auto& exits = i->value["exits"];
    for (auto e = exits.MemberBegin(); e != exits.MemberEnd(); ++e) {
      if (!deck::MeshBatch::Vector(e->value, 2)) return false;
      site.exits[e->name.GetString()] = Pair(e->value);
    }
  }
  for (auto i = doc["blocks"].MemberBegin(); i != doc["blocks"].MemberEnd(); ++i) {
    if (!deck::MeshBatch::Vector(i->value, 2)) return false;
    block_pins_[i->name.GetString()] = Pair(i->value);
  }

  auto* cache = Director::getInstance()->getTextureCache();
  auto* atlas_program = LoadProgram("landmark_waterlight");
  auto* ink = cache->addImage("hd2d/locations/overview.png");
  auto* fx = cache->addImage("hd2d/locations/overview_fx.png");
  program_ = LoadProgram("block_matte");
  radial_ = MakeRadialTexture();
  post_ = HD2DPostProcessPass::Create();
  if (!program_ || !radial_ || !post_ || !atlas_program || !ink || !fx) return false;
  const auto size = Director::getInstance()->getWinSize();
  const float aspect = size.width / size.height;
  const float fov = CC_RADIANS_TO_DEGREES(2.f * std::atan(18.f / (85.f * aspect)));
  camera_ = Camera::createPerspective(fov, aspect, .1f, 220.f);
  screen_ = Camera::createOrthographic(size.width, size.height, -1024, 1024);
  camera_->setCameraFlag(CameraFlag::USER1);
  camera_->setDepth(-5);
  camera_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
  screen_->setCameraFlag(CameraFlag::USER3);
  screen_->setDepth(-4);
  screen_->setBackgroundBrush(CameraBackgroundBrush::createColorBrush(Color4F(.047f,.072f,.102f,1),1));
  addChild(camera_);
  addChild(screen_);
  addChild(post_, -5);
  post_->setCameraMask(kScreen, true);
  set_ = Node::create();
  addChild(set_);
  overview_ = Sprite::createWithTexture(ink);
  SetPixelSampler(ink);
  fx->setAntiAliasTexParameters();
  auto* state = new backend::ProgramState(atlas_program);
  overview_->setProgramState(state);
  state->release();
  state->setTexture(state->getUniformLocation("u_material"),1,fx->getBackendTexture());
  Uniform(state,"u_pixel",Vec2(1.f/ink->getPixelsWide(),1.f/ink->getPixelsHigh()));
  atlas_grade_=state->getUniformLocation("u_grade");
  atlas_time_=state->getUniformLocation("u_seconds");
  overview_->setCameraMask(kScreen);
  overview_->setBlendFunc(BlendFunc::DISABLE);
  const auto src = overview_->getContentSize();
  overview_->setScale(std::min(535.f/src.width,360.f/src.height));
  overview_->setPosition(267.5f,180.f);
  frame_ = overview_->getBoundingBox();
  addChild(overview_);
  cue_=DrawNode::create();
  cue_->setCameraMask(kScreen);
  addChild(cue_,3);
  curtain_=LayerColor::create(Color4B(14,22,31,0),size.width,size.height);
  curtain_->setCameraMask(kScreen);
  addChild(curtain_,9);
  return true;
}

bool BlockStage::Supports(const ex::ChapterMapConfig& map) const {
  if (map.id != map_id_ || map.nodes.size() != sites_.size()) return false;
  for (const auto& node : map.nodes)
    if (!sites_.count(node.key)) return false;
  for (const auto& edge : map.edges) {
    if (static_cast<size_t>(edge.from) >= map.nodes.size() ||
        static_cast<size_t>(edge.to) >= map.nodes.size())
      return false;
    const auto& a = map.nodes[edge.from].key;
    const auto& b = map.nodes[edge.to].key;
    if (!sites_.at(a).exits.count(b) || (!edge.directed && !sites_.at(b).exits.count(a)) ||
        (edge.breakable && !block_pins_.count(edge.roadblock_prop_id)))
      return false;
  }
  return true;
}

bool BlockStage::LoadSet(const std::string& id) {
  const std::string stem = std::string(kPath)+"sets/"+id;
  auto* files = FileUtils::getInstance();
  rapidjson::Document doc;
  doc.Parse(files->getStringFromFile(stem+".json").c_str());
  const auto data = files->getDataFromFile(stem+".bin");
  auto* cache = Director::getInstance()->getTextureCache();
  auto* contact = cache->addImage(stem+"_shadow.png");
  if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("batches") ||
      !doc["batches"].IsArray() || !doc.HasMember("lights") || !doc["lights"].IsArray() ||
      !doc.HasMember("eye") || !deck::MeshBatch::Vector(doc["eye"], 3) || !doc.HasMember("focus") ||
      !deck::MeshBatch::Vector(doc["focus"], 3) || !doc.HasMember("portals") ||
      !doc["portals"].IsObject() || data.isNull() || !contact)
    return false;
  camera_->setPosition3D(V(doc["eye"]));
  camera_->lookAt(V(doc["focus"]),Vec3::UNIT_Y);
  auto texture = [&](const std::string& name) {
    return cache->addImage(std::string(kPath) + "textures/" + name + ".png");
  };
  for (const auto& l : doc["lights"].GetArray()) {
    if (!deck::MeshBatch::Vector(l, 6) || !l[5].IsInt()) return false;
    Lamp lamp{V(l), l[3].GetFloat(), l[4].GetFloat(), l[5].GetInt() != 0};
    lamp.halo = WorldSprite::Create(radial_, false);
    if (!lamp.halo) return false;
    lamp.halo->setColor(Color3B(255, 130, 46));
    lamp.halo->setBlendFunc(BlendFunc::ADDITIVE);
    lamp.halo->setScale((lamp.window ? 1.7f : 3.65f) / radial_->getContentSize().width);
    lamp.halo->setPosition3D(lamp.position + Vec3(0, .03f, .14f));
    set_->addChild(lamp.halo);
    if (!lamp.window) {
      lamp.ember = WorldSprite::Create(texture("ember"), false);
      if (!lamp.ember) return false;
      lamp.ember->setScale(1.f / 16);
      lamp.ember->setBlendFunc(BlendFunc::ADDITIVE);
      set_->addChild(lamp.ember);
    }
    lamps_.push_back(lamp);
  }
  for (const auto& b : doc["batches"].GetArray()) {
    deck::MeshBatch batch;
    if (!deck::MeshBatch::Textured(b) || data.getSize() <= 0 ||
        !deck::MeshBatch::Read(b, data.getBytes(), size_t(data.getSize()), batch))
      return false;
    const auto [offset, n, count] = batch;
    const std::string key = b["texture"].GetString(), tag = b["tag"].GetString();
    const Vec3 origin = V(b["origin"]), center = V(b["center"]);
    auto* albedo = texture(key);
    if (!albedo) return false;
    SetPixelSampler(albedo, b["repeat"].GetBool());
    const bool window = key.size() == 6 && key.substr(0, 5) == "house";
    auto* mask = window ? texture("house_glow" + key.substr(5)) : albedo;
    if (!mask) return false;
    auto* state = new backend::ProgramState(program_);
    state->autorelease();
    auto* node = BlockMesh::Create(data.getBytes() + offset, size_t(n), size_t(count), state, albedo);
    if (!node) return false;
    state->setTexture(state->getUniformLocation("u_windows"), 1, mask->getBackendTexture());
    state->setTexture(state->getUniformLocation("u_contact"), 2, contact->getBackendTexture());
    Uniform(state, "u_origin", origin);
    Uniform(state, "u_repeat", b["repeat"].GetBool() ? 1.f : 0.f);
    Uniform(state, "u_surface", Vec4(key == "river", key == "fire_strip", window,
        key == "sky" || key == "snowline" || key == "foothill" || key == "traveler"));
    Uniform(state, "u_time", time_);
    std::vector<size_t> order(lamps_.size());
    std::iota(order.begin(), order.end(), 0);
    const size_t total = std::min<size_t>(order.size(), 3);
    std::partial_sort(order.begin(), order.begin()+total, order.end(), [&](size_t a, size_t d) {
      return center.distanceSquared(lamps_[a].position) < center.distanceSquared(lamps_[d].position);
    });
    static const char* slots[] = {"u_lamp0", "u_lamp1", "u_lamp2"};
    for (size_t j = 0; j < total; ++j) {
      const auto& l = lamps_[order[j]];
      Uniform(state, slots[j], Vec4(l.position.x, l.position.y, l.position.z, l.power / 92.f));
    }
    // Only water, flames and surfaces reached by a warm practical need a changing uniform.
    if (key == "river" || key == "fire_strip" ||
        (total && center.distanceSquared(lamps_[order[0]].position) < 400.f))
      clocks_.push_back({state, state->getUniformLocation("u_time")});
    node->setPosition3D(origin);
    set_->addChild(node);
    if (tag == "party") party_ = node;
    if (tag == "sails") sails_ = node;
    if (tag == "waterwheel") wheel_ = node;
  }
  if (!party_) return false;
  shadow_ = WorldSprite::Create(radial_,false);
  if (!shadow_) return false;
  shadow_->setColor(Color3B::BLACK);
  shadow_->setOpacity(150);
  shadow_->setRotation3D({-90,0,0});
  shadow_->setScaleX(1.25f / radial_->getContentSize().width);
  shadow_->setScaleY(.6f / radial_->getContentSize().height);
  shadow_->setPosition3D(party_->getPosition3D()+Vec3(0,.01f,0));
  set_->addChild(shadow_);
  for(auto it=doc["portals"].MemberBegin();it!=doc["portals"].MemberEnd();++it) {
    const std::string destination=it->name.GetString();
    auto* barricade=WorldSprite::Create(texture("barricade"),true);
    if (!barricade || !it->value.IsObject() || !it->value.HasMember("foot") ||
        !deck::MeshBatch::Vector(it->value["foot"], 3))
      return false;
    barricade->setAnchorPoint({.5f,0});
    barricade->setScale(1.f/16);
    barricade->setPosition3D(V(it->value["foot"])-Vec3(0,.14f,0));
    barricade->setVisible(false);
    set_->addChild(barricade);
    barriers_[destination]=barricade;
  }
  return true;
}

void BlockStage::ReleaseSet() {
  clocks_.clear();
  lamps_.clear();
  barriers_.clear();
  party_=wheel_=sails_=nullptr;
  shadow_=nullptr;
  set_->removeAllChildren();
  if (!displayed_.empty() && displayed_!="overview")
    Director::getInstance()->getTextureCache()->removeTextureForKey(std::string(kPath)+"sets/"+displayed_+"_shadow.png");
}

void BlockStage::SetActorsVisible() {
  if (party_) party_->setVisible(show_party_);
  if (shadow_) shadow_->setVisible(show_party_);
  for(const auto& entry:barriers_) {
    const auto it=closed_.find(entry.first);
    entry.second->setVisible(it!=closed_.end() && it->second);
  }
}

void BlockStage::Swap(const std::string& key) {
  if (key==displayed_) { SetActorsVisible(); return; }
  ReleaseSet();
  bool close=key!="overview";
  if (close && !LoadSet(key)) {
    CCLOGERROR("Could not open independent stage %s",key.c_str());
    ReleaseSet();
    close=false;
  }
  displayed_=close ? key : "overview";
  overview_->setVisible(!close);
  camera_->setVisible(close);
  post_->setVisible(close);
  set_->setVisible(close);
  SetActorsVisible();
}

void BlockStage::Request(const std::string& key) {
  if(requested_==key && !displayed_.empty()) {
    if(displayed_==key) SetActorsVisible();
    return;
  }
  requested_=key;
  curtain_->stopAllActions();
  if(displayed_.empty()) {
    Swap(key);
    curtain_->setOpacity(0);
    return;
  }
  curtain_->runAction(Sequence::create(FadeTo::create(.13f,255),
      CallFunc::create([this,key]{Swap(key);}),FadeTo::create(.18f,0),nullptr));
}

void BlockStage::Snapshot(const ex::ExplorationEngine& map,int site,bool party) {
  show_party_=party && (site<0 || site==map.current());
  closed_.clear();
  if(site<0)return;
  const auto& cfg=map.config();
  for(size_t i=0;i<cfg.edges.size();++i) {
    const auto& e=cfg.edges[i];
    if(e.from==site || e.to==site) closed_[cfg.nodes[e.from==site?e.to:e.from].key]=map.blocked()[i];
  }
}

void BlockStage::Show(const ex::ExplorationEngine& map,int site,bool party) {
  const bool entering=!isVisible();
  setVisible(true);
  screen_->setVisible(true);
  Snapshot(map,site,party);
  target_grade_=static_cast<float>(std::min(2,map.overtime_steps()));
  if(entering)grade_=target_grade_;
  post_->SetOvertime(map.overtime_steps(),entering);
  Request(site<0?"overview":map.config().nodes.at(site).key);
}

void BlockStage::Hide() {
  if (!displayed_.empty()) ReleaseSet();
  displayed_.clear();
  requested_.clear();
  curtain_->stopAllActions();
  curtain_->setOpacity(0);
  cue_->clear();
  setVisible(false);
  camera_->setVisible(false);
  screen_->setVisible(false);
}

Vec2 BlockStage::OnMap(Vec2 px) const {
  return {frame_.getMinX()+px.x/image_size_.x*frame_.size.width,
          frame_.getMaxY()-px.y/image_size_.y*frame_.size.height};
}
Vec2 BlockStage::Point(const ex::ChapterMapConfig& map,int site,int target) const {
  const auto& target_key=map.nodes.at(target).key;
  if(site<0) return OnMap(sites_.at(target_key).pin);
  const auto& exits=sites_.at(map.nodes.at(site).key).exits;
  const auto p=exits.at(target_key);
  return {std::clamp(p.x*640.f,18.f,622.f),std::clamp(p.y*360.f,55.f,293.f)};
}
Vec2 BlockStage::Roadblock(const ex::MapEdge& e) const {
  return OnMap(block_pins_.at(e.roadblock_prop_id));
}

void BlockStage::Travel(const ex::ExplorationEngine& map,const std::vector<ex::MapEvent>& events,
                        bool fast,bool close,const std::function<void(int)>& alert,
                        std::function<void()> arrived) {
  const auto& cfg=map.config();
  const float speed=fast?2.0f:1.f;
  const bool cinematic=std::any_of(events.begin(),events.end(),[](const auto& e){
    return std::holds_alternative<ex::BossRoarCutsceneEvent>(e) || std::holds_alternative<ex::BossChaseInterceptEvent>(e);
  });
  curtain_->stopAllActions();
  Snapshot(map,map.current(),map.phase()!=ex::Phase::kBattle);
  Vector<FiniteTimeAction*> seq;
  auto fade=[this,&seq,speed](const std::string& key){
    seq.pushBack(TargetedAction::create(curtain_,FadeTo::create(.13f/speed,255)));
    seq.pushBack(CallFunc::create([this,key]{requested_=key;Swap(key);}));
    seq.pushBack(TargetedAction::create(curtain_,FadeTo::create(.18f/speed,0)));
  };
  if(cinematic || !close) fade("overview");
  auto trace=[this,&seq,&cfg,speed](int a,int b,bool boss){
    std::vector<Vec2> points;
    for(const auto& p:cfg.Road(a,b)) points.push_back(OnMap({p.x*16+768,p.z*16+512}));
    if (points.size() < 2) return;
    const auto color=boss?Color4F(1,.31f,.13f,1):Color4F(.4f,.95f,.85f,1);
    seq.pushBack(ActionFloat::create((boss?.27f:.42f)/speed,0,1,[this,points,color](float t){
      cue_->clear();
      float f=t*(points.size()-1);
      auto i=std::min(static_cast<size_t>(f),points.size()-2);
      for(size_t j=0;j<i;++j)cue_->drawSegment(points[j],points[j+1],1,color);
      const Vec2 p=points[i].lerp(points[i+1],f-static_cast<float>(i));
      cue_->drawSegment(points[i],p,1,color);cue_->drawDot(p,3.4f,color);
    }));
  };
  for(const auto& e:events) {
    if(const auto* move=std::get_if<ex::PlayerMovedEvent>(&e)) {
      if(cinematic || !close)trace(move->from,move->to,false);
      else fade(cfg.nodes[move->to].key);
    } else if(const auto* tier=std::get_if<ex::OvertimeTierChangedEvent>(&e)) {
      const int level=static_cast<int>(tier->tier);
      seq.pushBack(CallFunc::create([this,level,alert]{
        target_grade_=float(std::min(2,level));post_->SetOvertime(level);alert(level);
      }));
      seq.pushBack(DelayTime::create(.35f/speed));
    } else if(const auto* roar=std::get_if<ex::BossRoarCutsceneEvent>(&e)) {
      const auto p=Point(cfg,-1,roar->boss_node_id);
      seq.pushBack(ActionFloat::create(1.65f/speed,0,1,[this,p](float t){
        cue_->clear();
        cue_->drawCircle(p,4.f+350*t,0,84,false,Color4F(1,.4f,.13f,1-t));
      }));
    } else if(const auto* chase=std::get_if<ex::BossChaseInterceptEvent>(&e)) {
      for(size_t i=1;i<chase->boss_path_nodes.size();++i)
        trace(chase->boss_path_nodes[i-1],chase->boss_path_nodes[i],true);
    }
  }
  if(cinematic || !close)fade(cfg.nodes.at(map.current()).key);
  seq.pushBack(CallFunc::create([this,done=std::move(arrived)]{cue_->clear();done();}));
  runAction(Sequence::create(seq));
}

void BlockStage::update(float dt) {
  if(!isVisible())return;
  time_=std::fmod(time_+dt,3600.f);
  grade_+=(target_grade_-grade_)*(1.f-std::exp(-5.f*dt));
  auto* atlas=overview_->getProgramState();
  atlas->setUniform(atlas_time_,&time_,sizeof(time_));
  atlas->setUniform(atlas_grade_,&grade_,sizeof(grade_));
  for(const auto& c:clocks_) c.state->setUniform(c.location,&time_,sizeof(time_));
  if(wheel_)wheel_->setRotation(360.f*time_*24.f/172.f);
  if(sails_)sails_->setRotation(360.f*time_*24.f/320.f);
  for(const auto& l:lamps_) {
    const float t=time_+l.phase;
    l.halo->setOpacity(static_cast<uint8_t>((l.window?37.f:66.f)+9.f*std::sin(t*6.4f)));
    if(l.ember) {
      const float rise=std::fmod(t*.79f,1.f);
      l.ember->setPosition3D(l.position+Vec3(.2f*std::sin(t*4.1f),rise*.95f,.09f));
      l.ember->setOpacity(static_cast<uint8_t>(215*(1-rise)));
    }
  }
}

void BlockStage::visit(Renderer* renderer,const Mat4& parent,uint32_t flags) {
  if(!isVisible())return;
  auto* visiting=Camera::getVisitingCamera();
  if(visiting==camera_ && camera_->isVisible()) {
    post_->Resize(Director::getInstance()->getWinSize(),Camera::getDefaultViewport());
    post_->setCameraMask(kScreen,true);
    post_->BeginWorld(renderer);
    Node::visit(renderer,parent,flags);
    post_->EndWorld(renderer);
  } else if(visiting==screen_) Node::visit(renderer,parent,flags);
}
}  // namespace arena::hd2d
