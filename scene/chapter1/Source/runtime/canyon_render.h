#pragma once

#include <numeric>
#include <unordered_set>

#include "canyon_obj.h"
#include "canyon_shaders.h"
#include "town_camera.h"
#include "wartable_render.h"

namespace market {
struct CanyonMeshStats { size_t triangles = 0, draws = 0; };

inline Texture2D* CanyonTexture(const std::string& name, bool repeat = false) {
  if (name.empty()) return nullptr;
  const auto path = fs::absolute(fs::u8path("Assets/textures/" + name)).generic_u8string();
  auto* t = OptionalPixelTexture(path);
  if (t && repeat)
    t->setTexParameters({backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST,
                         backend::SamplerAddressMode::REPEAT, backend::SamplerAddressMode::REPEAT});
  return t;
}

inline void SmoothCanyonSnow(std::vector<canyon_mesh::Batch>& batches) {
  using namespace wartable;
  const auto point_key=[](Position p) {
    const auto q=[](float v) { return uint64_t(uint32_t(std::lround(v*512.f))&0x1fffff); };
    return q(p.x)<<42 | q(p.y)<<21 | q(p.z);
  };
  std::unordered_map<uint64_t, Vec3> normals;
  for (const auto& b : batches) {
    if (b.material.texture!="snow_drift.png") continue;
    for (const auto& t : b.tris) {
      const auto face=Vec(Cross(Sub(t[1].p,t[0].p),Sub(t[2].p,t[0].p)));
      const float area=face.length();
      if (area<.09f || face.y<.22f*area) continue;
      const Vec3 weighted=face/std::sqrt(area);
      for (const auto& corner : t) normals[point_key(corner.p)]+=weighted;
    }
  }
  for (auto& b : batches) {
    if (b.material.texture!="snow_drift.png") continue;
    for (auto& t : b.tris) for (auto& corner : t) {
      const auto it=normals.find(point_key(corner.p));
      if (it==normals.end()) continue;
      const Vec3 n=Vec(corner.n), soft=it->second.getNormalized();
      if (n.y>.12f && n.dot(soft)>.43f) corner.n=Pos(n.lerp(soft,.78f).getNormalized());
    }
  }
}

inline std::vector<fs::path> CanyonNavRoots() {
  const auto leaf = fs::path(L"第二章雪岭冰关合模验收版");
  const auto here = fs::current_path();
  return {here / "Assets/nav", here.parent_path() / leaf / "Assets/nav"};
}

// Static orthographic shadow atlas baked from the exact loaded OBJ geometry in
// memory. No GL shadow pass per frame and no writes to the art package. Store
// depth in two channels at the same precision as the town sun-depth map.
class CanyonSunDepth {
 public:
  static constexpr int kSize = 1536;
  explicit CanyonSunDepth(const exploration::ChapterMapConfig& map)
      : depth_(kSize*kSize, 0) {
    light = Vec3(-.57f,.73f,.47f).getNormalized();
    Vec3::cross(Vec3::UNIT_Y, light, &axis_u);
    axis_u.normalize();
    Vec3::cross(light, axis_u, &axis_v);
    Vec3 lo(1e6f,1e6f,1e6f), hi=-lo;
    for (const auto& node : map.nodes) {
      const auto t=wartable::Vec(node.Anchor());
      lo={std::min(lo.x,t.x),std::min(lo.y,t.y),std::min(lo.z,t.z)};
      hi={std::max(hi.x,t.x),std::max(hi.y,t.y),std::max(hi.z,t.z)};
    }
    origin=(lo+hi)*.5f;
    const Vec3 extent=(hi-lo)*.5f+Vec3(12,13,14);
    const auto span = [&](Vec3 v) { return 2*(std::abs(v.x)*extent.x+std::abs(v.y)*extent.y+
                                             std::abs(v.z)*extent.z); };
    size={span(axis_u), span(axis_v), span(light)+28, float(kSize)};
    ao_bounds={lo.x-12,-hi.z-12,hi.x-lo.x+24,hi.z-lo.z+24};
  }
  void Add(const wartable::Triangle& tri) {
    const auto project = [&](const auto& c) {
      const Vec3 p=wartable::Vec(c.p)-origin;
      return Vec3((.5f+p.dot(axis_u)/size.x)*kSize-.5f,(.5f+p.dot(axis_v)/size.y)*kSize-.5f,
                  .5f+p.dot(light)/size.z);
    };
    const Vec3 a=project(tri[0]), b=project(tri[1]), c=project(tri[2]);
    const Vec3 d=b-a,e=c-a;
    const float det=d.x*e.y-d.y*e.x;
    if (std::abs(det)<.00001f) return;
    const int left=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
    const int right=std::min(kSize-1,int(std::floor(std::max({a.x,b.x,c.x}))));
    const int bottom=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
    const int top=std::min(kSize-1,int(std::floor(std::max({a.y,b.y,c.y}))));
    const float inv=1.f/det;
    for (int y=bottom;y<=top;++y) {
      for (int x=left;x<=right;++x) {
        const float p=x-a.x,q=y-a.y;
        const float u=(p*e.y-q*e.x)*inv,v=(q*d.x-p*d.y)*inv;
        if (u<-.00001f || v<-.00001f || u+v>1.00001f) continue;
        const float z=std::clamp(a.z+u*d.z+v*e.z,0.f,1.f);
        auto& pixel=depth_[y*kSize+x];
        pixel=std::max(pixel,uint16_t(z*65535.f+.5f));
      }
    }
  }
  Texture2D* Finish() {
    std::vector<uint8_t> data(depth_.size()*4);
    for (size_t i=0;i<depth_.size();++i) {
      const auto d=depth_[i];
      if (d) ++covered;
      data[i*4]=uint8_t(d>>8); data[i*4+1]=uint8_t(d); data[i*4+3]=255;
    }
    std::vector<uint16_t>().swap(depth_);
    return wartable::Texture(kSize,kSize,data,true);
  }
  Vec3 origin, light, axis_u, axis_v;
  Vec4 size, ao_bounds;
  size_t covered = 0;
 private:
  std::vector<uint16_t> depth_;
};

class CanyonRenderer {
 public:
  enum Kind { Ground, Cutout, Backdrop, Traveler, Actor, Water, Falls, Flame, Mist, Snow, Window,
              FireStrip, AuthoredFireCard, CableTrail, TravelerXRay };
  struct Model { Node* root; size_t draws; };

  CanyonRenderer(const exploration::ChapterMapConfig& map, Texture2D* actor, Vec4 region_bounds)
      : sun_(map), actor_(actor) {
    program_=BuildStageProgram("winter",canyon_shaders::winter_vert,canyon_shaders::winter_frag);
    white_=wartable::Texture(1,1,{255,255,255,255},true);
    fire_strip_=OptionalPixelTexture("Assets/fire_strip.png");
    ao_bounds_=sun_.ao_bounds;
    for (const auto& dir : CanyonNavRoots()) {
      if (!ao_) ao_=OptionalPixelTexture((dir/"floor_ao.png").generic_u8string());
      if (lights_.empty()) ReadLights(dir/"lights.json");
    }
    if (region_bounds.z>0) ao_bounds_=region_bounds;
    external_lights_=!lights_.empty();
  }
  bool HasFloorAO() const { return ao_ != nullptr; }
  bool AuthoredLights() const { return external_lights_; }
  size_t LightCount() const { return lights_.size(); }
  size_t ActiveLights() const { return active_lights_; }
  size_t ShadowPixels() const { return sun_.covered; }
  Texture2D* White() const { return white_.get(); }
  void AttachTravelerXRay(StageMesh* mesh) const {
    mesh->AttachXRay(program_, float(TravelerXRay));
  }
  void TravelerFrame(StageMesh* mesh, Texture2D* atlas, Vec2 frame, bool mirror) {
    if (atlas!=traveler_texture_) {
      traveler_texture_=atlas;
      mesh->SetDiffuse(atlas);
      Uniform(traveler_state_, "u_premultiplied", atlas->hasPremultipliedAlpha() ? 1.f : 0.f);
      Uniform(traveler_state_, "u_diffuseSize", Vec2(float(atlas->getPixelsWide()), float(atlas->getPixelsHigh())));
    }
    Uniform(traveler_state_, "u_actorMirror", mirror ? 1.f : 0.f);
    mesh->SetXRayFrame(atlas, frame, mirror);
  }

  Model Make(Node* parent, const std::vector<wartable::Triangle>& tris, Texture2D* tex,
             Kind kind, Vec4 tint = {1,1,1,1}, bool dynamic = false, bool casts = false) {
    auto* root=Node::create();
    root->setCameraMask(kWorld);
    parent->addChild(root);
    constexpr size_t max_faces=65535/3;
    if (!tex) tex=white_.get();
    size_t count=0;
    for (size_t at=0;at<tris.size();at+=max_faces) {
      const size_t end=std::min(at+max_faces,tris.size());
      std::vector<Vertex> verts;
      Mesh::IndexArray indices;
      verts.reserve((end-at)*3);
      indices.reserve((end-at)*3);
      for (size_t i=at;i<end;++i) {
        if (casts) sun_.Add(tris[i]);
        for (const auto& v : tris[i]) {
          indices.push_back(static_cast<unsigned short>(verts.size()));
          verts.push_back({v.p.x,v.p.y,v.p.z,v.n.x,v.n.y,v.n.z,v.uv.x,v.uv.y});
        }
      }
      auto* s=new backend::ProgramState(program_);
      s->autorelease();
      auto* mesh=StageMesh::Make(verts,indices,s,tex);
      root->addChild(mesh);
      Uniform(s,"u_model",Mat4::IDENTITY);
      Uniform(s,"u_kind",float(kind));
      Uniform(s,"u_tint",tint);
      Uniform(s,"u_premultiplied",tex->hasPremultipliedAlpha() ? 1.f : 0.f);
      Uniform(s,"u_diffuseSize",Vec2(float(tex->getPixelsWide()),float(tex->getPixelsHigh())));
      if (kind==Traveler) traveler_state_=s;
      Surface surface{mesh,s,{},{},dynamic};
      for (size_t j=0;j<surface.frame.size();++j)
        surface.frame[j]=s->getUniformLocation(kFrameUniforms[j]);
      for (size_t j=0;j<surface.fire.size();++j) {
        char name[]="u_fireA"; name[6]=char('A'+j);
        surface.fire[j]=s->getUniformLocation(name);
      }
      surfaces_.push_back(surface);
      if (shadow_) Bind(s);
      ++count;
    }
    return {root,count};
  }
  CanyonMeshStats DrawObj(Node* root, const std::vector<canyon_mesh::Batch>& batches, bool backdrop,
                         std::unordered_set<std::string>& used) {
    CanyonMeshStats stats;
    struct FlameFoot { Vec3 centre; float floor, top; };
    std::vector<FlameFoot> flames;
    for (const auto& b : batches) {
      using canyon_mesh::Alpha;
      if (b.tris.empty()) continue;
      const auto& m=b.material;
      const bool mist=m.alpha==Alpha::Mist, cutout=m.alpha==Alpha::Cutout;
      auto* tex=CanyonTexture(m.texture,!backdrop && !cutout && !mist);
      if (tex) used.insert(m.texture);
      else if (m.texture.compare(0,9,"pine_card")==0) tex=CanyonTexture("pine_foliage.png");
      if (!tex && (mist || (backdrop && cutout))) continue;
      Kind kind=Ground;
      const bool hot=m.emission.x>.45f && m.emission.x>1.30f*m.emission.z;
      if (mist) kind=Mist;
      else if (backdrop) kind=Backdrop;
      else if (m.texture=="fire_strip.png") kind=AuthoredFireCard;
      else if (cutout) kind=Cutout;
      else if (m.texture=="glacier_water.png") kind=Water;
      else if (m.texture=="frozen_falls.png") kind=Falls;
      else if (m.texture=="snow_drift.png" || m.texture=="winter_track.png") kind=Snow;
      else if (m.texture=="window_glow.png" || m.texture=="cavern_ember.png" ||
               (hot && m.name.find("window")==0)) kind=Window;
      else if (hot) kind=Flame;
      if (!external_lights_ && (kind==Flame || kind==Window || kind==AuthoredFireCard))
        SurveyLights(b,kind==AuthoredFireCard ? Flame : kind);
      stats.triangles+=b.tris.size();
      if (kind==Flame && fire_strip_) {
        for (const auto& tri : b.tris) {
          const Vec3 a=wartable::Vec(tri[0].p),q=wartable::Vec(tri[1].p),r=wartable::Vec(tri[2].p);
          const Vec3 p=(a+q+r)/3.f;
          const float low=std::min({a.y,q.y,r.y}), high=std::max({a.y,q.y,r.y});
          auto f=std::find_if(flames.begin(),flames.end(),[&](const auto& c) {
            return p.distanceSquared(c.centre)<.68f;
          });
          if (f==flames.end()) flames.push_back({p,low,high});
          else { f->floor=std::min(f->floor,low); f->top=std::max(f->top,high); }
        }
        continue;
      }
      const auto drawn=Make(root,b.tris,tex,kind,{m.color.x,m.color.y,m.color.z,m.opacity},false,
                           !backdrop && (kind==Ground || kind==Snow || kind==Window));
      stats.draws+=drawn.draws;
    }
    if (!flames.empty()) {
      std::vector<wartable::Triangle> cards;
      for (const auto& f : flames) {
        const auto h=std::clamp(f.top-f.floor,.42f,1.65f);
        const auto p=wartable::Pos({f.centre.x,f.floor-.025f,f.centre.z});
        const wartable::Position size{h*1.18f,h*1.28f,1};
        const wartable::Corner a{p,size,{0,1}}, b{p,size,{1,1}}, c{p,size,{1,0}}, d{p,size,{0,0}};
        cards.push_back({a,b,c}); cards.push_back({a,c,d});
      }
      stats.draws+=Make(root,cards,fire_strip_.get(),FireStrip).draws;
    }
    return stats;
  }
  void Finish(const exploration::ChapterMapConfig& map) {
    if (!external_lights_) {
      for (const auto& l : surveyed_)
        lights_.push_back({l.point.x,l.point.y,l.point.z,std::min(l.power,3.5f)});
    }
    if (!external_lights_ || lights_.size()<24) {
      for (const auto& n : map.nodes) {
        auto p=wartable::Vec(n.Anchor());
        auto nearby=[&](Vec4 l) { return p.distanceSquared({l.x,l.y,l.z}) < 32.f; };
        if (std::any_of(lights_.begin(),lights_.end(),nearby)) continue;
        p+=Vec3(n.fortification_tier=="wild" ? -1.85f : 1.82f,1.55f,-1.1f);
        lights_.push_back({p.x,p.y,p.z,.66f});
      }
    }
    ranking_.resize(lights_.size());
    std::iota(ranking_.begin(),ranking_.end(),size_t(0));
    shadow_=sun_.Finish();
    for (auto& s : surfaces_) Bind(s.state);
  }
  void Sync(Vec3 eye, Vec3 forward, Vec3 right, Vec3 feet, Vec2 frame, float time, bool grounded,
            bool practicals_enabled = true) {
    const auto distance=[&](size_t i) {
      const auto& a=lights_[i];
      return feet.distanceSquared({a.x,a.y,a.z});
    };
    active_lights_=std::min<size_t>(24,ranking_.size());
    std::partial_sort(ranking_.begin(),ranking_.begin()+active_lights_,ranking_.end(),
                      [&](size_t a,size_t b) { return distance(a)==distance(b) ? a<b : distance(a)<distance(b); });
    // Additive lights do not need order. Sorting the selected indices keeps
    // uniforms stable when the hero crosses the bisector of nearby lanterns.
    std::array<size_t,24> selected{};
    std::copy_n(ranking_.begin(),active_lights_,selected.begin());
    std::sort(selected.begin(),selected.begin()+active_lights_);
    if (!light_revision_ || selected!=selected_ || practicals_enabled!=practicals_enabled_) {
      selected_=selected;
      practicals_enabled_=practicals_enabled;
      ++light_revision_;
    }
    for (auto& s : surfaces_) {
      bool visible=true;
      for (const Node* n=s.mesh; n; n=n->getParent()) if (!n->isVisible()) { visible=false; break; }
      if (!visible) continue;
      const auto set=[&](size_t i, const auto& v) { s.state->setUniform(s.frame[i],&v,sizeof(v)); };
      set(0,eye); set(1,forward); set(2,right); set(3,feet);
      set(4,frame); set(5,time); set(6,grounded ? 1.f : 0.f);
      if (s.dynamic) set(7,s.mesh->getNodeToWorldTransform());
      if (s.revision==light_revision_) continue;
      s.revision=light_revision_;
      for (size_t i=0;i<24;++i) {
        const Vec4 v=practicals_enabled && i<active_lights_ ? lights_[selected_[i]] : Vec4::ZERO;
        s.state->setUniform(s.fire[i],&v,sizeof(v));
      }
    }
  }

 private:
  backend::ProgramState* traveler_state_ = nullptr;
  Texture2D* traveler_texture_ = nullptr;
  static constexpr const char* kFrameUniforms[] = {
      "u_eye","u_forward","u_right","u_feet","u_frame","u_time","u_actorGrounded","u_model"};
  struct Surface {
    StageMesh* mesh;
    backend::ProgramState* state;
    std::array<backend::UniformLocation,8> frame;
    std::array<backend::UniformLocation,24> fire;
    bool dynamic;
    size_t revision=0;
  };
  struct SurveyedLight { Vec3 point; float power; int samples; };
  void Bind(backend::ProgramState* s) const {
    s->setTexture(s->getUniformLocation("u_sunDepth"),1,shadow_->getBackendTexture());
    s->setTexture(s->getUniformLocation("u_actorAtlas"),2,actor_->getBackendTexture());
    s->setTexture(s->getUniformLocation("u_floorAO"),3,(ao_ ? ao_.get() : white_.get())->getBackendTexture());
    Uniform(s,"u_hasAO",ao_ ? 1.f : 0.f);
    Uniform(s,"u_aoBounds",ao_bounds_);
    Uniform(s,"u_shadowAtlas",sun_.size);
    Uniform(s,"u_shadowOrigin",sun_.origin);
    Uniform(s,"u_light",sun_.light);
    Uniform(s,"u_lightU",sun_.axis_u);
    Uniform(s,"u_lightV",sun_.axis_v);
  }
  void ReadLights(const fs::path& file) {
    std::ifstream f(file,std::ios::binary);
    if (!f) return;
    std::string raw((std::istreambuf_iterator<char>(f)),{});
    rapidjson::Document doc;
    const char* input=raw.c_str();
    if (raw.compare(0,3,"\xef\xbb\xbf")==0) input+=3;
    doc.Parse(input);
    if (doc.HasParseError()) return;
    const rapidjson::Value* values=&doc;
    if (doc.IsObject() && doc.HasMember("lights")) values=&doc["lights"];
    if (!values->IsArray()) return;
    for (const auto& row : values->GetArray()) {
      Vec4 p;
      const auto number=[](const rapidjson::Value& v) { return v.IsNumber() && std::isfinite(v.GetFloat()); };
      const auto xyz=[&](const rapidjson::Value& a) {
        return a.IsArray() && a.Size()>=3 && number(a[0]) && number(a[1]) && number(a[2]);
      };
      if (xyz(row) && row.Size()>=4 && number(row[3])) p={row[0].GetFloat(),row[1].GetFloat(),row[2].GetFloat(),row[3].GetFloat()};
      else if (row.IsObject()) {
        const auto* point=row.HasMember("cocos") ? &row["cocos"] :
                          row.HasMember("position") ? &row["position"] : nullptr;
        if (point && xyz(*point)) {
          const auto& a=*point;
          p={a[0].GetFloat(),a[1].GetFloat(),a[2].GetFloat(),2.1f};
        } else if (row.HasMember("x") && row.HasMember("y") && row.HasMember("z") &&
                   number(row["x"]) && number(row["y"]) && number(row["z"]))
          p={row["x"].GetFloat(),row["y"].GetFloat(),row["z"].GetFloat(),2.1f};
        else continue;
        for (const char* name : {"intensity","power","strength","w"})
          if (row.HasMember(name) && number(row[name])) { p.w=row[name].GetFloat(); break; }
      } else continue;
      if (p.w>0) lights_.push_back(p);
    }
  }
  void SurveyLights(const canyon_mesh::Batch& b, Kind kind) {
    // The existing OBJ has no light manifest, but its emissive flame and
    // lantern glass triangles preserve the practicals' actual world positions.
    for (const auto& tri : b.tris) {
      const Vec3 a=wartable::Vec(tri[0].p),q=wartable::Vec(tri[1].p),r=wartable::Vec(tri[2].p);
      if (a.distanceSquared(q)>5.f || a.distanceSquared(r)>5.f) continue;
      auto p=(a+q+r)/3.f;
      auto it=std::find_if(surveyed_.begin(),surveyed_.end(),[&](const auto& l) {
        return p.distanceSquared(l.point)<.62f;
      });
      const float power=kind==Flame ? 1.32f : .91f;
      if (it==surveyed_.end()) surveyed_.push_back({p,power,1});
      else {
        it->point+=(p-it->point)/float(++it->samples);
        it->power=std::max(it->power,power);
      }
    }
  }
  CanyonSunDepth sun_;
  backend::Program* program_=nullptr;
  RefPtr<Texture2D> actor_,white_,ao_,shadow_,fire_strip_;
  Vec4 ao_bounds_;
  std::vector<Surface> surfaces_;
  std::vector<SurveyedLight> surveyed_;
  std::vector<Vec4> lights_;
  std::vector<size_t> ranking_;
  std::array<size_t,24> selected_{};
  size_t light_revision_=0, active_lights_=0;
  bool external_lights_=false, practicals_enabled_=true;
};
}  // namespace market
