#pragma once

#include "market_render.h"
#include "wartable_geometry.h"

namespace market::wartable {
inline constexpr unsigned short kMask = static_cast<unsigned short>(CameraFlag::USER2);
inline Vec3 Vec(Position p) { return {p.x, p.y, p.z}; }
inline Position Pos(Vec3 p) { return {p.x, p.y, p.z}; }
inline constexpr char kAssetRoot[] = "Assets/wartable/";

inline constexpr char kVertexShader[] = R"GLSL(
attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix, u_model;
uniform vec4 u_style;
uniform float u_time;
varying vec3 w, n, local;
varying vec2 uv;
void main() {
  vec4 p = a_position;
  if (u_style.x > 8.5 && u_style.x < 9.5)
    p.z += a_texCoord.x * .019 * sin(u_time*4.0 - a_texCoord.x*7.0 + a_texCoord.y);
  gl_Position = u_MVPMatrix * p;
  local = a_position.xyz;
  w = (u_model * p).xyz;
  vec3 X=u_model[0].xyz, Y=u_model[1].xyz, Z=u_model[2].xyz;
  n = X*a_normal.x/max(.00001,dot(X,X)) + Y*a_normal.y/max(.00001,dot(Y,Y)) +
      Z*a_normal.z/max(.00001,dot(Z,Z));
  uv = a_texCoord;
}
)GLSL";
inline constexpr char kFragmentShader[] = R"GLSL(
uniform sampler2D u_texture, u_aperture, u_fog_stencil;
uniform vec4 u_style, u_tint, u_left, u_right, u_holeA, u_holeB, u_holeC;
uniform float u_time, u_hasAperture, u_unroll_x, u_reveal, u_clip_front, u_cold, u_forge;
uniform vec3 u_eye, u_puff_centre, u_puff_radii;
varying vec3 w, n, local;
varying vec2 uv;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1,311.7)))*43758.5453); }
float noise(vec2 p) {
  vec2 i=floor(p), f=fract(p);
  f=f*f*(3.-2.*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);
}
float hole(vec4 spec) {
  vec2 d=(w.xz-spec.xy)/max(vec2(.001),spec.zw);
  float rad=length(d);
  if(rad>1.34) return 2.;
  float a=atan(d.y,d.x+.00001);
  return rad + .083*sin(7.*a+.2)+.051*sin(13.*a+1.1)+.035*sin(23.*a);
}
float aperture(vec4 spec) {
  vec2 p=(w.xz-spec.xy)/max(vec2(.001),spec.zw);
  if (spec.z<=0. || max(abs(p.x),abs(p.y))>1.) return 0.;
  return texture2D(u_aperture,.5+.5*p).r;
}
float lightAt(vec4 src,vec3 nn) {
  vec3 diff=src.xyz-w;
  float r=dot(diff,diff);
  return src.w*max(.16,dot(nn,diff*inversesqrt(max(.00003,r))))/(1.+2.9*r+1.5*r*r);
}
float lightInMist(vec4 src,vec3 p) {
  vec3 d=src.xyz-p;
  return src.w*exp(-1.35*dot(d,d));
}
void main() {
  float mode=u_style.x;
  bool paper=mode>1.5 && mode<2.5;
  bool ink=mode>2.5 && mode<3.5;
  if((paper || ink || u_clip_front>.5) && w.x>u_unroll_x) discard;
  // Screen-door coverage keeps rising solids in the opaque depth pass.
  if(u_reveal<.999 && hash(floor(gl_FragCoord.xy))>u_reveal) discard;
  if(mode>16.5 && mode<17.5) {
    if(w.x>u_unroll_x) discard;
    float edge=abs(2.*uv.y-1.);
    float core=1.-smoothstep(.06,.28,edge);
    float halo=.40*pow(1.-edge,1.6);
    // Two pulses travel in opposite directions on every bidirectional arc.
    float wave=pow(.5+.5*cos(uv.x*12.56637)*cos(u_time*3.1),3.);
    vec3 light=mix(u_tint.rgb,vec3(.96,.98,1.),core*(.12+.43*wave));
    gl_FragColor=vec4(light,(core*.76+halo)*u_tint.a*smoothstep(0.,.09,u_unroll_x-w.x));
    return;
  }
  vec2 sampleUV=uv;
  if(mode>14.5 && mode<15.5 && u_style.y>.5)
    sampleUV=(uv+vec2(mod(u_style.z,4.),floor(u_style.z*.25)))*.25;
  vec4 tex=texture2D(u_texture,sampleUV);
  if(mode>14.5 && mode<15.5) {
    vec3 color=tex.rgb;
    if(u_style.w>.5 && tex.a>.002) color/=tex.a;
    gl_FragColor=vec4(color*u_tint.rgb,tex.a*u_tint.a);
    return;
  }
  if(mode>10.5 && mode<12.5) {
    vec3 fog=vec3(.47,.62,.75);
    if(mode>11.5 && tex.a<.38) discard;
    vec3 color=tex.rgb;
    if(u_style.w>.5 && tex.a>.002) color/=tex.a;
    float haze=.13+.42*smoothstep(.39,1.,uv.y);
    gl_FragColor=vec4(mix(fog,mix(color,fog,haze),tex.a),1.);
    return;
  }
  if((mode>9.5 && mode<10.5) || (mode>12.5 && mode<14.5)) {
    vec3 nn=normalize(n);
    float diffuse=max(0.,dot(nn,vec3(-.33,.84,-.43)));
    float fog=smoothstep(21.,101.,distance(w,u_eye));
    bool cutout=mode>12.5 && mode<13.5, mist=mode>13.5 && mode<14.5;
    if(cutout && tex.a<.48) discard;
    vec3 albedo=tex.rgb;
    if(u_style.w>.5 && tex.a>.002) albedo/=tex.a;
    vec3 color=albedo*u_tint.rgb*(.72+.23*diffuse+.09*max(0.,nn.y));
    if(mist) color=mix(color,vec3(.71,.84,.95),.68);
    gl_FragColor=vec4(mix(color,vec3(.54,.69,.83),.72*fog),mist?tex.a*u_tint.a:1.);
    return;
  }
  vec2 p=(uv-.5)*2.;
  if(mode>4.5 && mode<5.5) {
    // A hot, bright core inside a curved soft orange envelope.
    float y=uv.y;
    float sway=.16*sin(y*5.-u_time*12.)+.10*sin(y*8.+u_time*17.);
    float f=length(vec2((p.x+sway*(1.-y))/(.25+.44*y), (y-.53)*1.93));
    float a=(1.-smoothstep(.17,1.,f))*(1.-.70*smoothstep(.68,1.,y));
    vec3 fire=mix(vec3(1.,.26,.025),vec3(1.,.91,.42),1.-smoothstep(.07,.86,f));
    gl_FragColor=vec4(fire*u_tint.rgb,a*u_tint.a); return;
  }
  if(mode>5.5 && mode<6.5) {
    // Ray / ellipsoid chord through a world-space cloud cell. The cards only
    // bound the pixels to shade. Lobe breakup, thickness and light vary within it.
    vec3 ray=normalize(w-u_eye), origin=(u_eye-u_puff_centre)/u_puff_radii;
    vec3 direction=ray/u_puff_radii;
    float qa=dot(direction,direction), qb=dot(origin,direction);
    float qc=dot(origin,origin)-1.;
    float discriminant=qb*qb-qa*qc;
    if(discriminant<=0.) discard;
    float mid=-qb/qa, halfChord=sqrt(discriminant)/qa;
    vec3 core=u_eye+ray*mid;
    if(core.y<.027 || core.x>u_unroll_x) discard;
    vec2 mapUV=core.xz/vec2(3.90,2.60)+.5;
    float stencil=texture2D(u_fog_stencil,mapUV).r;
    float rim=1.-smoothstep(.455,.50,max(abs(mapUV.x-.5),abs(mapUV.y-.5)));
    float ribbon=smoothstep(0.,.15,u_unroll_x-core.x);
    // The generous proxy is larger than the ellipsoid even at the edge of
    // the frame. Scale the lobe artwork independently of that guard margin.
    vec2 puffUV=(uv-.5)*1.35+.5;
    vec4 puff=texture2D(u_texture,puffUV);
    float lobe=pow(clamp(puff.a,0.,1.),.70);
    vec2 drift=vec2(core.y*13.5-u_time*.68*u_cold,u_time*(.085+.28*u_cold));
    float shape=noise(core.xz*15.+drift);
    float curls=noise(core.zx*34.+drift*.73);
    float strata=.56+.42*shape+.18*curls;
    float chord=halfChord*sqrt(qa);
    float depth=chord*chord*lobe*strata;
    float a=(1.-exp(-depth*u_tint.a))*stencil*rim*ribbon*smoothstep(.027,.058,core.y);
    vec3 lit=core-ray*halfChord*.42;
    float height=clamp(.51+(lit.y-u_puff_centre.y)/u_puff_radii.y*.29
                        +(u_puff_centre.y-.16)*1.53,0.,1.);
    vec3 shade=mix(vec3(.716,.657,.578),vec3(.49,.64,.80),u_cold);
    vec3 cream=mix(vec3(.993,.972,.920),vec3(.882,.955,1.),u_cold);
    if(u_forge>.5) {
      shade=vec3(.284,.269,.282);
      cream=vec3(.707,.649,.584);
    }
    float warm=clamp(lightInMist(u_left,lit)+lightInMist(u_right,lit),0.,.84);
    float relief=dot(puff.rgb,vec3(.30,.56,.14));
    if(u_style.w>.5) relief/=max(.012,puff.a);
    vec3 c=mix(shade,cream,clamp(height+.15*relief+.13*chord+.19*(shape-.5),0.,1.));
    c=mix(c,c*vec3(1.065,1.005,.854),warm*mix(.78,.23,u_cold));
    gl_FragColor=vec4(c,a); return;
  }
  if(mode>3.5 && mode<8.5) {
    float a=tex.a;
    vec3 col=tex.rgb*u_tint.rgb;
    if(u_style.w>.5 && a>.002) col/=a; // PNG loaders may premultiply RGBA.
    if(mode>7.5) {
      a*=1.-smoothstep(.36,.53,texture2D(u_aperture,uv).r);
    } else if(mode>6.5) {
      float r=length(p);
      a*=1.-smoothstep(.09,1.,r+.14*noise(p*10.));
      col*=.82+.24*noise(p*17.);
    }
    gl_FragColor=vec4(col,a*u_tint.a); return;
  }
  vec3 base=tex.rgb*u_tint.rgb;
  bool glass=mode>15.5;
  if(glass && u_style.w>.5 && tex.a>.002) base/=tex.a;
  if(mode>.5 && mode<1.5 && u_forge>.5) {
    // Hammered, soot-darkened iron. Preserve authored wear and nail heads.
    float hammer=noise(w.xz*69.)-.5;
    if (u_style.y<.5) base*=.87+.27*hammer;
    base=mix(base,vec3(dot(base,vec3(.27,.6,.13)))*vec3(.95,.982,1.08),.58);
  } else if(mode>.5 && mode<1.5 && u_style.y<.5) {
    vec2 d=vec2(w.x*.88,w.z*27.);
    float stave=floor((w.z+.21)*6.6);
    float grain=noise(d*1.7)*.62+noise(d*vec2(6.,4.3))*.38;
    float seam=smoothstep(.0,.036,abs(fract((w.z+.21)*6.6)-.50));
    base*= (.55+.61*grain+.14*hash(vec2(stave,2.))) * mix(.32,1.,seam);
    base+=vec3(.020,.007,.001)*(1.-abs(sin(d.y*4.9+noise(d*.36)*4.)));
  }
  if(paper) {
    if(tex.a<.28) discard;
    float dist=2.;
    // Both parchment and the separate burn decal leave the same hole. No
    // black filler mesh or painted-in wood hides the actual desk.
    if (u_hasAperture>.5) {
      if(max(aperture(u_holeA),max(aperture(u_holeB),aperture(u_holeC)))>.50) discard;
    } else {
      dist=min(hole(u_holeA),min(hole(u_holeB),hole(u_holeC)));
      if(dist<.72) discard;
    }
    float fibre=noise(vec2(w.x*217.+w.z*23.,w.z*104.))-.5;
    base*=1.+fibre*.12;
    // A narrow rolling contact shadow moves with the leading edge. The
    // positions and UVs of every paper vertex stay fixed throughout.
    base*=mix(.68,1.,smoothstep(.014,.105,u_unroll_x-w.x));
    if(u_style.y<.5) {
      float fibres=noise(w.xz*214.)*.08+noise(w.xz*24.)*.14+noise(w.xz*4.)*.19;
      base*=.76+fibres;
      vec2 edge=min(uv,1.-uv);
      float wear=smoothstep(.0,.092,min(edge.x,edge.y)+.012*noise(w.xz*55.));
      base*=mix(mix(vec3(.62,.44,.33),vec3(.44,.61,.76),u_cold),vec3(1.07,1.05,1.),wear);
      // Faint relief engraving in the fallback paper, with no baked paths.
      float vv=uv.y+.039*sin(uv.x*16.)+.022*sin(uv.x*39.);
      float engraving=step(.965,fract(vv*79.))*(1.-smoothstep(.04,.38,uv.y))*
          smoothstep(.11,.4,uv.x)*(1.-smoothstep(.72,.98,uv.x));
      base*=1.-engraving*.19;
      if(u_cold>.5) {
        float spine=.35+.12*sin(uv.x*17.)+.064*sin(uv.x*41.)+.030*sin(uv.x*91.);
        float ridge=abs(uv.y-spine);
        float peak=(1.-smoothstep(.026,.24,ridge))*smoothstep(.02,.18,uv.x)*
                   (1.-smoothstep(.79,.98,uv.x));
        float hatch=1.-smoothstep(.010,.042,abs(fract((ridge+.024*noise(uv*17.))*42.)-.5));
        base=mix(base,vec3(.40,.64,.82),peak*.50);
        base=mix(base,vec3(.92,.97,1.),(1.-smoothstep(.007,.085,ridge))*peak*.78);
        base*=1.-hatch*peak*.31;
      }
    }
    base=mix(vec3(.105,.038,.016),base,smoothstep(.76,1.10,dist));
    base+=vec3(.76,.22,.038)*(1.-smoothstep(.004,.034,abs(dist-.755)))*
          (.21+.60*noise(w.xz*74.+u_time*.30))*(.8+.2*sin(10.*w.x+16.*w.z+u_time*4.));
  }
  if(ink) { gl_FragColor=vec4(base,u_tint.a*smoothstep(0.,.14,u_unroll_x-w.x)); return; }
  vec3 nn=normalize(n);
  vec3 key=normalize(vec3(-.54,.74,-.39));
  float diffuse=max(0.,dot(nn,key));
  float sky=.52+.48*max(0.,nn.y);
  float candles=lightAt(u_left,nn)+lightAt(u_right,nn);
  vec3 light=sky*vec3(.51,.50,.49) + diffuse*vec3(.47,.435,.384) +
      candles*vec3(.98,.57,.252);
  if(u_cold>.5) light=sky*vec3(.54,.67,.81)+diffuse*vec3(.39,.49,.58)+
      candles*vec3(1.02,.50,.19);
  if(u_forge>.5) light=sky*vec3(.47,.47,.51)+diffuse*vec3(.53,.51,.47)+
      candles*vec3(.91,.48,.18);
  float glaze=pow(max(0.,dot(nn,normalize(key+normalize(u_eye-w)))),paper?11.:23.);
  if(mode<.5 && u_style.y<.5)
    base*=.89+.15*noise(local.xz*179.+local.y*211.)+.095*noise(local.xz*66.+local.y*71.);
  if(mode<.5 && u_style.w>.5) {
    float luma=dot(base,vec3(.30,.54,.16));
    base=mix(base,(vec3(luma)*.77+.115)*vec3(1.035,.99,.94),.62);
    light=mix(light,vec3(.88,.855,.82),.37);
  }
  if(mode>.5 && mode<1.5) {
    float grain=u_forge>.5 ? noise(w.xz*97.) : noise(vec2(w.x*4.3,w.z*94.+.8*noise(w.xz*4.)));
    float vignette=1.-.47*smoothstep(.78,2.97,length(w.xz*vec2(.74,1.08)));
    base*=vignette*(.875+.23*grain);
    glaze*=1.2*grain;
  }
  vec3 col=base*light + glaze*base*vec3(.12,.093,.064) + u_style.z*vec3(.21,.126,.047);
  gl_FragColor=vec4(col,glass?tex.a*u_tint.a:u_tint.a);
}
)GLSL";

struct Lamps {
  std::array<Position, 2> points{{{-2.24f, .365f, -1.20f}, {2.30f, .337f, -.96f}}};
  Vec4 left, right;
  std::array<Vec4, 3> holes{{{100, 100, 0, 0}, {100, 100, 0, 0}, {100, 100, 0, 0}}};
  Texture2D* aperture = nullptr;
  RefPtr<Texture2D> fog_stencil;
  Vec3 eye;
  float unroll_x = kRoller;
  float time = 0;
  float cold = 0, forge = 0;
};

class MeshPiece final : public Sprite3D {
 public:
  static MeshPiece* Make(const std::vector<Triangle>& data, size_t begin, size_t end,
                         backend::Program* shader, Texture2D* texture, const Lamps& lamps,
                         Vec4 style, Vec4 tint, bool translucent) {
    std::vector<float> xyz, normal, uv;
    Mesh::IndexArray indices;
    xyz.reserve((end - begin) * 9);
    normal.reserve((end - begin) * 9);
    uv.reserve((end - begin) * 6);
    indices.reserve((end - begin) * 3);
    for (size_t i = begin; i < end; ++i)
      for (const auto& v : data[i]) {
        xyz.insert(xyz.end(), {v.p.x, v.p.y, v.p.z});
        normal.insert(normal.end(), {v.n.x, v.n.y, v.n.z});
        uv.insert(uv.end(), {v.uv.x, v.uv.y});
        indices.push_back(static_cast<unsigned short>(indices.size()));
      }
    auto* mesh = Mesh::create(xyz, normal, uv, indices);
    auto* state = new backend::ProgramState(shader);
    auto* material = Material::createWithProgramState(state);
    auto* node = new MeshPiece(state, lamps, style, tint);
    state->release();
    if (!mesh || !material || !node->init()) {
      node->release();
      throw std::runtime_error("Cannot allocate war-table geometry");
    }
    node->autorelease();
    node->addMesh(mesh);
    node->setMaterial(material);
    mesh->setTexture(texture);
    auto& block = material->getStateBlock();
    block.setCullFace(false);
    block.setDepthTest(true);
    node->setForceDepthWrite(!translucent);
    if (translucent) {
      node->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
      node->setOpacity(254);  // Routes through the Cocos depth-sorted transparent queue.
    }
    node->setCameraMask(kMask);
    return node;
  }
  void draw(Renderer* renderer, const Mat4& transform, uint32_t flags) override {
    Uniform(state_, "u_model", transform);
    Uniform(state_, "u_time", lamps_.time);
    Uniform(state_, "u_cold", lamps_.cold);
    Uniform(state_, "u_forge", lamps_.forge);
    Uniform(state_, "u_left", lamps_.left);
    Uniform(state_, "u_right", lamps_.right);
    Uniform(state_, "u_style", style);
    Uniform(state_, "u_tint", tint);
    Uniform(state_, "u_eye", lamps_.eye);
    Uniform(state_, "u_unroll_x", lamps_.unroll_x);
    Uniform(state_, "u_reveal", reveal);
    Uniform(state_, "u_clip_front", clip_front);
    if (style.x == 6 && lamps_.fog_stencil) {
      Uniform(state_, "u_puff_centre", puff_centre);
      Uniform(state_, "u_puff_radii", puff_radii);
      state_->setTexture(state_->getUniformLocation("u_fog_stencil"), 2,
                         lamps_.fog_stencil->getBackendTexture());
    }
    if (style.x > 1.5f && style.x < 2.5f) {
      Uniform(state_, "u_holeA", lamps_.holes[0]);
      Uniform(state_, "u_holeB", lamps_.holes[1]);
      Uniform(state_, "u_holeC", lamps_.holes[2]);
      const float authored = lamps_.aperture ? 1.f : 0.f;
      Uniform(state_, "u_hasAperture", authored);
    }
    if (lamps_.aperture &&
        ((style.x > 1.5f && style.x < 2.5f) || (style.x > 7.5f && style.x < 8.5f)))
      state_->setTexture(state_->getUniformLocation("u_aperture"), 1,
                         lamps_.aperture->getBackendTexture());
    Sprite3D::draw(renderer, transform, flags);
  }
  Vec4 style, tint;
  float reveal = 1, clip_front = 0;
  Vec3 puff_centre, puff_radii;

 private:
  MeshPiece(backend::ProgramState* state, const Lamps& lights, Vec4 material, Vec4 color)
      : style(material), tint(color), state_(state), lamps_(lights) {}
  backend::ProgramState* state_;
  const Lamps& lamps_;
};

struct Model {
  Node* root = nullptr;
  std::vector<MeshPiece*> pieces;
  Bounds box{};
  bool art = false;
  float axle = 0, roll_radius = .068f, footprint = 0;
  void Tone(Vec4 color, float glow = 0) const {
    for (auto* p : pieces) {
      p->tint = color;
      p->style.z = glow;
    }
  }
  void Conceal(bool concealed = true) const {
    for (auto* p : pieces) p->style.w = concealed ? 1.f : 0.f;
  }
  void Reveal(float amount) const {
    for (auto* p : pieces) {
      p->reveal = amount;
      p->clip_front = 1;
    }
  }
  void Volume(Vec3 centre, Vec3 radii) const {
    for (auto* p : pieces) {
      p->puff_centre = centre;
      p->puff_radii = radii;
    }
  }
};

inline Texture2D* Texture(int width, int height, const std::vector<unsigned char>& bytes,
                          bool pixel = false) {
  auto* t = new Texture2D();
  if (!t->initWithData(bytes.data(), bytes.size(), backend::PixelFormat::RGBA8888, width, height,
                       {float(width), float(height)})) {
    t->release();
    throw std::runtime_error("Cannot allocate war-table texture");
  }
  t->autorelease();
  using F = backend::SamplerFilter;
  using S = backend::SamplerAddressMode;
  const auto filter = pixel ? F::NEAREST : F::LINEAR;
  t->setTexParameters({filter, filter, S::CLAMP_TO_EDGE, S::CLAMP_TO_EDGE});
  return t;
}
inline Texture2D* ProceduralPuff() {
  constexpr int size = 96;
  std::vector<unsigned char> bytes;
  bytes.reserve(size * size * 4);
  const float lobes[][4] = {
      {0, .06f, .42f, 1},         {-.36f, .01f, .30f, .67f}, {.35f, -.05f, .30f, .76f},
      {-.16f, -.32f, .22f, .57f}, {.18f, -.29f, .29f, .65f}, {-.17f, .32f, .30f, .43f},
      {.29f, .28f, .22f, .49f},   {-.42f, .25f, .18f, .33f}, {.49f, .19f, .18f, .32f}};
  for (int j = 0; j < size; ++j)
    for (int i = 0; i < size; ++i) {
      const float x = (2 * i + 1.f) / size - 1, y = (2 * j + 1.f) / size - 1;
      float density = 0;
      for (const auto& l : lobes) {
        const float a = x - l[0], b = y - l[1];
        density += l[3] * std::exp(-(a * a + b * b) / (l[2] * l[2]));
      }
      const float fade = 1 - Ease((std::sqrt(x * x + y * y) - .43f) / .55f);
      const float strata = .84f + .060f * std::sin(x * 34 + y * 22) * std::sin(y * 33 - x * 13) +
                           .080f * std::sin(y * 13 + x * 12);
      const auto gray = static_cast<unsigned char>(
          209 + 42 * std::clamp(.56f - y * .35f + density * .15f, 0.f, 1.f));
      bytes.insert(
          bytes.end(),
          {gray, gray, gray,
           static_cast<unsigned char>(255 * fade * std::clamp(density * strata * .69f, 0.f, 1.f))});
    }
  return Texture(size, size, bytes);
}
inline Texture2D* SoftDisk(bool ring = false) {
  constexpr int size = 64;
  std::vector<unsigned char> bytes;
  for (int j = 0; j < size; ++j)
    for (int i = 0; i < size; ++i) {
      const float x = (2 * i + 1.f) / size - 1, y = (2 * j + 1.f) / size - 1,
                  r = std::sqrt(x * x + y * y);
      const float a = ring ? std::exp(-std::pow((r - .74f) * 27.f, 2.f)) +
                                 .25f * std::exp(-std::pow((r - .69f) * 9, 2.f))
                           : std::max(0.f, std::exp(-3.8f * r * r) - .025f);
      bytes.insert(bytes.end(),
                   {255, 255, 255, static_cast<unsigned char>(255 * std::min(1.f, a))});
    }
  return Texture(size, size, bytes);
}

inline Geometry Quad(bool upright) {
  Geometry g;
  const auto corner = [&](float x, float y, float u, float v) {
    return upright ? Corner{{x, y, 0}, {0, 0, 1}, {u, v}} : Corner{{x, 0, y}, {0, 1, 0}, {u, v}};
  };
  const auto a = corner(-.5f, -.5f, 0, upright ? 1.f : 0.f),
             b = corner(-.5f, .5f, 0, upright ? 0.f : 1.f),
             c = corner(.5f, .5f, 1, upright ? 0.f : 1.f),
             d = corner(.5f, -.5f, 1, upright ? 1.f : 0.f);
  g.tris = {{a, b, c}, {a, c, d}};
  return g;
}

class Workshop {
 public:
  explicit Workshop(Lamps& lamps, bool assets) : lamps_(lamps), external_assets_(assets) {}
  void AssetRoot(std::string path, std::string fallback = {}) {
    asset_root_ = std::move(path);
    fallback_root_ = std::move(fallback);
  }
  std::string FindAsset(const std::string& name) const {
    if (!external_assets_ || name.empty()) return {};
    for (const auto* root : {&asset_root_, &fallback_root_}) {
      if (root->empty()) continue;
      auto path = *root + name;
      if (FileUtils::getInstance()->isFileExist(path)) return path;
    }
    return {};
  }
  void Init() {
    auto* prog = backend::Device::getInstance()->newProgram(kVertexShader, kFragmentShader);
    if (prog) prog->autorelease();
    if (!prog || prog->getAttributeLocation("a_position") < 0 ||
        !prog->getUniformLocation("u_model"))
      throw std::runtime_error("Cannot link war-table shaders");
    shader_ = prog;
    white_ = Texture(1, 1, {255, 255, 255, 255}, true);
    std::vector<unsigned char> colors;
    for (const unsigned color : kPalette)
      colors.insert(colors.end(), {static_cast<unsigned char>(color >> 16),
                                   static_cast<unsigned char>(color >> 8),
                                   static_cast<unsigned char>(color), 255});
    palette_ = Texture(static_cast<int>(kPalette.size()), 1, colors, true);
    disk_ = SoftDisk();
    ring_ = SoftDisk(true);
    smoke_ = ProceduralPuff();
  }
  Texture2D* Image(const std::string& file, bool mipmaps = false) const {
    const auto path = FindAsset(file);
    if (path.empty()) return nullptr;
    auto* t = Director::getInstance()->getTextureCache()->addImage(path);
    if (t) {
      using F = backend::SamplerFilter;
      using S = backend::SamplerAddressMode;
      const auto pow2 = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
      const bool mip = mipmaps && pow2(t->getPixelsWide()) && pow2(t->getPixelsHigh());
      if (mip && !t->hasMipmaps()) t->generateMipmap();
      t->setTexParameters({F::LINEAR, mip ? F::LINEAR_MIPMAP_LINEAR : F::LINEAR, S::CLAMP_TO_EDGE,
                           S::CLAMP_TO_EDGE});
    }
    return t;
  }
  bool HasMesh(const std::string& stem, const std::string& texture) {
    return ReadAsset(stem, texture).authored;
  }
  bool HasTexture(const std::string& stem, const std::string& texture) {
    return ReadAsset(stem, texture).texture != nullptr;
  }
  template <class F>
  Model Asset(Node* owner, const std::string& stem, const std::string& texture, F fallback,
              float mode = 0, Vec4 tint = {1, 1, 1, 1}, bool world_roller = false,
              bool allow_untextured = false, bool texture_on_fallback = false) {
    auto& cached = ReadAsset(stem, texture);
    if (texture_on_fallback && !cached.texture) cached.texture = Image(texture, true);
    const bool use_obj = cached.authored && (cached.texture || allow_untextured || lamps_.cold > .5f);
    const bool use_texture = cached.texture && (use_obj || texture_on_fallback);
    if (world_roller && !cached.centred) {
      if (!use_obj) cached.tris = fallback().tris;
      float minimum = INFINITY, maximum = -INFINITY, low_y = INFINITY, high_y = -INFINITY;
      for (const auto& t : cached.tris)
        for (const auto& v : t) {
          minimum = std::min(minimum, v.p.x);
          maximum = std::max(maximum, v.p.x);
          low_y = std::min(low_y, v.p.y);
          high_y = std::max(high_y, v.p.y);
        }
      // Normalize the authoring offset while keeping the axle height and scale.
      const float centre = (minimum + maximum) * .5f;
      cached.axle = (low_y + high_y) * .5f;
      for (auto& t : cached.tris)
        for (auto& v : t) {
          v.p.x -= centre;
          v.p.y -= cached.axle;
          if (std::abs(v.p.z) < 1.25f)
            cached.roll_radius = std::max(cached.roll_radius, std::hypot(v.p.x, v.p.y));
        }
      cached.centred = true;
    }
    if (!use_obj && !world_roller && !cached.procedural) cached.procedural = fallback();
    const auto& mesh = use_obj || world_roller ? cached.tris : cached.procedural->tris;
    auto result = Make(owner, mesh,
                       use_texture ? cached.texture : use_obj || mode != 0 ? white_.get() : palette_.get(),
                       {mode, use_texture ? 1.f : 0.f, 0, 0},
                       use_texture ? Vec4(1, 1, 1, 1) : tint);
    result.art = use_texture;
    result.axle = cached.axle;
    result.roll_radius = std::max(cached.roll_radius, .068f);
    return result;
  }

 private:
  struct Cached {
    std::vector<Triangle> tris;
    std::optional<Geometry> procedural;
    Texture2D* texture = nullptr;
    bool checked = false, authored = false, centred = false;
    float axle = 0, roll_radius = 0;
  };
  Cached& ReadAsset(const std::string& stem, const std::string& texture) {
    auto& cached = assets_[stem];
    if (!cached.checked) {
      // FileUtils uses UTF-8/native wide paths, including a Chinese package directory.
      const auto path = FindAsset(stem + ".obj");
      auto* files = FileUtils::getInstance();
      if (!path.empty()) {
        std::istringstream source(files->getStringFromFile(path));
        cached.tris = ReadObj(source);
      }
      cached.authored = !cached.tris.empty();
      if (cached.authored) cached.texture = Image(texture, true);
      cached.checked = true;
    }
    return cached;
  }

 public:
  Model Make(Node* parent, const std::vector<Triangle>& geometry, Texture2D* texture,
             Vec4 style = {}, Vec4 tint = {1, 1, 1, 1}, bool transparent = false) const {
    Model model;
    model.root = Node::create();
    model.root->setCameraMask(kMask);
    parent->addChild(model.root);
    if (geometry.empty()) return model;
    model.box = {geometry.front()[0].p, geometry.front()[0].p};
    auto& [a, b] = model.box;
    for (const auto& tri : geometry)
      for (const auto& v : tri) {
        a = {std::min(a.x, v.p.x), std::min(a.y, v.p.y), std::min(a.z, v.p.z)};
        b = {std::max(b.x, v.p.x), std::max(b.y, v.p.y), std::max(b.z, v.p.z)};
      }
    for (const auto& tri : geometry)
      for (const auto& v : tri)
        if (v.p.y <= a.y + .038f)
          model.footprint = std::max(model.footprint, std::hypot(v.p.x, v.p.z));
    constexpr size_t chunk = 20000;  // GLES/Win32 Mesh uses 16-bit indices.
    for (size_t i = 0; i < geometry.size(); i += chunk) {
      auto* mesh = MeshPiece::Make(geometry, i, std::min(geometry.size(), i + chunk), shader_.get(),
                                   texture, lamps_, style, tint, transparent);
      model.root->addChild(mesh);
      model.pieces.push_back(mesh);
    }
    return model;
  }
  Model Sprite(Node* parent, Texture2D* texture, bool upright, Vec4 rgba, float mode = 4) const {
    return Make(parent, Quad(upright).tris, texture,
                {mode, 0, 0, texture->hasPremultipliedAlpha() ? 1.f : 0.f}, rgba, true);
  }
  Texture2D* disk() const { return disk_.get(); }
  Texture2D* ring() const { return ring_.get(); }
  Texture2D* smoke() const { return smoke_.get(); }
  Texture2D* white() const { return white_.get(); }
  Texture2D* palette() const { return palette_.get(); }

 private:
  Lamps& lamps_;
  bool external_assets_;
  std::string asset_root_ = kAssetRoot, fallback_root_;
  RefPtr<backend::Program> shader_;
  RefPtr<Texture2D> white_, palette_, disk_, ring_, smoke_;
  std::unordered_map<std::string, Cached> assets_;
};
}  // namespace market::wartable
