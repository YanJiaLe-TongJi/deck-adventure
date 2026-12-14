#pragma once
#include "canyon_render.h"
#include "chunk_streamer.h"

namespace market {
// A passage belongs to the outgoing world. Its OBJ vertices are hinge-local,
// while the walk and guard volumes are expressed in world metres.
class ChapterPassage {
 public:
  void Load(Node* parent, ChapterProfile profile, CanyonRenderer& renderer,
            std::unordered_set<std::string>& textures) {
    using namespace streaming::detail;
    town_ = profile.Town();
    const char* path = town_ ? "Assets/anim/transition_anchors.json"
                             : "Assets/anim/transition_doors.json";
    std::ifstream in(path, std::ios::binary);
    if (!in && !town_) return;  // Historical canyon packages have no door meshes.
    std::string raw((std::istreambuf_iterator<char>(in)), {});
    rapidjson::Document doc;
    doc.Parse(raw.c_str());
    if (doc.HasParseError() || Text(Field(doc,"coordinate_space")) != "cocos" ||
        Text(Field(doc,"node")) != (town_ ? "northgate" : "summit_cavern"))
      throw std::runtime_error("Invalid exit manifest: " + std::string(path));
    const auto at = [](const rapidjson::Value& row, const char* key) {
      return wartable::Vec(Point(Field(row,key)));
    };
    const auto number = [](const rapidjson::Value& v) {
      if (!v.IsNumber() || !std::isfinite(v.GetFloat())) throw std::runtime_error("Invalid door value");
      return v.GetFloat();
    };
    const auto& approach = Field(doc,"approach_cocos");
    if (town_) {
      threshold_ = at(doc,"gate_threshold_cocos");
      end_ = at(doc,"forest_exit_cocos");
      const auto& points = Field(doc,"points_cocos");
      if (!approach.IsArray() || approach.Empty() || !points.IsArray() || points.Size()<2)
        throw std::runtime_error("Empty northgate survey");
      for (const auto& p : approach.GetArray()) approach_.push_back(wartable::Vec(Point(p)));
      for (const auto& p : points.GetArray()) path_.push_back(wartable::Vec(Point(p)));
      if (threshold_.distance(path_.front())>.03f || end_.distance(path_.back())>.03f ||
          approach_.back().distance(threshold_)>.03f) throw std::runtime_error("Broken snow path");
    } else {
      threshold_ = at(doc,"threshold_cocos");
      end_ = at(doc,"inside_cavern_cocos");
      approach_.push_back(wartable::Vec(Point(approach)));
      const auto& guard = Field(doc,"passage_guard");
      guard_ = at(guard,"center_cocos");
      half_ = at(guard,"size_m")*.5f;
      release_ = number(Field(guard,"release_at_deg"));
      duration_ = number(Field(doc,"duration_sec"));
      const auto& angles = Field(doc,"open_angle_deg");
      if (!angles.IsArray() || angles.Size()!=2 || duration_<=0 || release_<=0)
        throw std::runtime_error("Invalid passage timing");
      axis_ = at(doc,"axis_cocos").getNormalized();
      for (int i : {0,1}) {
        auto& door = doors_[i];
        door.angle = number(angles[i]);
        door.pivot = at(doc,i ? "pivot_right_cocos" : "pivot_left_cocos");
        const auto mesh = Text(Field(doc,i ? "mesh_right" : "mesh_left"));
        if (mesh != (i ? "anim/cavern_door_right.obj" : "anim/cavern_door_left.obj") ||
            std::abs(door.angle)<=release_) throw std::runtime_error("Invalid seal leaf");
        door.node = Node::create();
        parent->addChild(door.node);
        const auto batches = canyon_mesh::Read(fs::u8path("Assets/"+mesh));
        if (!renderer.DrawObj(door.node,batches,false,textures,nullptr,true).draws)
          throw std::runtime_error("Missing door mesh: "+mesh);
        door.node->setCameraMask(kWorld,true);
      }
      Rotate(0);
    }
    available_ = true;
  }

  bool Available() const { return available_; }
  bool Near(Vec3 p) const { return available_ && p.distance(threshold_) <= (town_ ? 4.7f : 5.9f); }
  bool Blocked(Vec3 p) const {
    if (!available_) return false;
    if (town_) return !started_ && p.z < threshold_.z+.12f && std::abs(p.x-threshold_.x)<4.5f;
    const auto d = p-guard_;
    return Angle() <= release_ && std::abs(d.x)<half_.x+.22f && std::abs(d.z)<half_.z+.22f &&
           d.y < half_.y && d.y+1.65f > -half_.y;
  }
  void Begin(Vec3 feet) {
    if (!available_) throw std::runtime_error("Missing chapter exit");
    started_ = true;
    start_ = feet;
    if (town_) {
      // Join at the closest forward sample. A traveler already at the arch
      // must never turn back towards the start of the approach.
      auto first = std::min_element(approach_.begin(),approach_.end(),[&](Vec3 a,Vec3 b) {
        return a.distanceSquared(feet)<b.distanceSquared(feet);
      });
      path_.insert(path_.begin(),first,approach_.end());
      path_.insert(path_.begin(),feet);
      lengths_.push_back(0);
      for (size_t i=1; i<path_.size(); ++i)
        lengths_.push_back(lengths_.back()+path_[i-1].distance(path_[i]));
    } else {
      // A short reach before the hinges begin to move. Derive the crossing
      // time from the authored release angle, independent of the frame rate.
      float a=0,b=1;
      for (int i=0;i<20;++i) {
        float t=(a+b)*.5f;
        if (wartable::Ease(t)*std::abs(doors_[0].angle)<=release_) a=t;
        else b=t;
      }
      cross_ = kReach + duration_*b;
    }
  }
  Vec3 Sample(float age) {
    age_ = age;
    if (town_) {
      const float distance = std::min(1.f,age/Seconds())*lengths_.back();
      const auto it = std::upper_bound(lengths_.begin(),lengths_.end(),distance);
      if (it==lengths_.end()) return end_;
      const size_t i = it-lengths_.begin();
      return path_[i-1].lerp(path_[i],(distance-lengths_[i-1])/(lengths_[i]-lengths_[i-1]));
    }
    const Vec3 push = threshold_ + Vec3(0,0,1.04f);
    Rotate(wartable::Ease((age-kReach)/duration_));
    if (age<=cross_) return start_.lerp(push,wartable::Ease(age/kReach));
    const float u=std::clamp((age-cross_)/(Seconds()-cross_),0.f,1.f);
    return push.lerp(end_,u);
  }
  float Seconds() const { return town_ ? 3.6f : 4.2f; }
  float Angle() const { return std::abs(doors_[0].angle)*opening_; }
  Vec3 Threshold() const { return threshold_; }
  Vec3 Approach() const { return approach_.front(); }
  Vec3 End() const { return end_; }
  float Weather() const { return wartable::Ease(age_/3.1f); }
  float Heat() const {
    return town_ ? 0 : wartable::Ease((age_-.24f)/.62f)*(1-.55f*opening_);
  }
  float Strain() const { return Heat()*(1-opening_); }

 private:
  void Rotate(float opening) {
    opening_ = opening;
    for (const auto& door : doors_) {
      Mat4 m;
      Mat4::createRotation(axis_,CC_DEGREES_TO_RADIANS(door.angle*opening),&m);
      m.m[12]=door.pivot.x;
      m.m[13]=door.pivot.y;
      m.m[14]=door.pivot.z;
      door.node->setAdditionalTransform(m);
    }
  }
  static constexpr float kReach=.49f;
  struct Door { Node* node=nullptr; Vec3 pivot; float angle=0; };
  Door doors_[2];
  Vec3 start_, threshold_, end_, guard_, half_, axis_;
  std::vector<Vec3> approach_, path_;
  std::vector<float> lengths_;
  float age_=0, opening_=0, duration_=0, release_=0, cross_=0;
  bool town_=false, available_=false, started_=false;
};
}  // namespace market
