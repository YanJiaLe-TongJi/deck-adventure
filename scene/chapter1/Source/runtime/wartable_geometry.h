#pragma once

#include "wartable_obj.h"

namespace market::wartable {
enum Swatch {
  Ivory,
  Stone,
  LightStone,
  DarkStone,
  Mortar,
  Plaster,
  Stucco,
  Oak,
  Timber,
  GoldWood,
  Roof,
  RoofEdge,
  Slate,
  Grass,
  Moss,
  Leaf,
  Pine,
  Burgundy,
  Cloth,
  Gold,
  Copper,
  Brass,
  Iron,
  Charcoal,
  Water,
  Foam,
  Wax,
  Ink,
  Leather,
  Ember,
  Earth,
  Snow
};
inline constexpr std::array<unsigned, 32> kPalette{
    0xeecb8c, 0x88735b, 0xbbab88, 0x61534d, 0x504038, 0xc8a679, 0xa27a50, 0x5b351c,
    0x82502c, 0xb48543, 0x8c4433, 0xb35f41, 0x566269, 0x777848, 0x656d32, 0x68733d,
    0x3b5139, 0x932d23, 0xb76d4b, 0xd0a04c, 0xad5c27, 0xce8b39, 0x614a3a, 0x312321,
    0x44716a, 0x92b5a4, 0xf0c472, 0x241b21, 0x623221, 0xef7330, 0x795537, 0xd4c7ab};

struct Geometry {
  std::vector<Triangle> tris;
  static Point UV(Swatch c) { return {(float(c) + .5f) / kPalette.size(), .5f}; }
  void Face(Position a, Position b, Position c, Swatch color) {
    const auto n = Normal(Cross(Sub(b, a), Sub(c, a)));
    const auto uv = UV(color);
    tris.push_back({Corner{a, n, uv}, Corner{b, n, uv}, Corner{c, n, uv}});
  }
  void Quad(Position a, Position b, Position c, Position d, Swatch color) {
    Face(a, b, c, color);
    Face(a, c, d, color);
  }
  void Box(float x, float y, float z, float w, float h, float d, Swatch c) {
    const float l = x - w / 2, r = x + w / 2, f = z + d / 2, b = z - d / 2, t = y + h;
    Quad({l, t, b}, {l, t, f}, {r, t, f}, {r, t, b}, c);
    Quad({l, y, f}, {r, y, f}, {r, t, f}, {l, t, f}, c);
    Quad({r, y, b}, {l, y, b}, {l, t, b}, {r, t, b}, c);
    Quad({l, y, b}, {l, y, f}, {l, t, f}, {l, t, b}, c);
    Quad({r, y, f}, {r, y, b}, {r, t, b}, {r, t, f}, c);
    Quad({l, y, f}, {l, y, b}, {r, y, b}, {r, y, f}, c);
  }
  void Round(float x, float y, float z, float bottom, float top, float h, Swatch c, int sides = 14,
             float phase = 0, float oval = 1) {
    const auto p = [&](float theta, float height, float radius) {
      return Position{x + radius * std::cos(theta), y + height,
                      z + radius * oval * std::sin(theta)};
    };
    for (int i = 0; i < sides; ++i) {
      const float a = phase + 2 * kPi * i / sides, b = phase + 2 * kPi * (i + 1) / sides;
      const auto A = p(a, 0, bottom), B = p(b, 0, bottom), C = p(b, h, top), D = p(a, h, top);
      if (top > 0) {
        Face({x, y + h, z}, C, D, c);
        Quad(A, D, C, B, c);
      } else
        Face(A, D, B, c);
      Face({x, y, z}, A, B, c);
    }
  }
  void Rotate(size_t first, Position around, Position axis, float a) {
    const float co = std::cos(a), si = std::sin(a);
    const auto rot = [&](Position p) {
      const auto c = Cross(axis, p);
      const float d = Dot(axis, p) * (1 - co);
      return Position{co * p.x + si * c.x + d * axis.x, co * p.y + si * c.y + d * axis.y,
                      co * p.z + si * c.z + d * axis.z};
    };
    for (size_t i = first; i < tris.size(); ++i)
      for (auto& v : tris[i]) {
        auto p = rot(Sub(v.p, around));
        v.p = {p.x + around.x, p.y + around.y, p.z + around.z};
        v.n = rot(v.n);
      }
  }
  void Beam(Position a, Position b, float thickness, Swatch c) {
    const float len = std::sqrt(Dot(Sub(a, b), Sub(a, b)));
    if (len < 1e-5f) return;
    const auto dir = Normal(Sub(b, a)), axis = Cross({0, 1, 0}, dir);
    const size_t first = tris.size();
    Box(a.x, a.y, a.z, thickness, len, thickness, c);
    if (std::abs(dir.y) < .9999f)
      Rotate(first, a, Normal(axis), std::acos(dir.y));
    else if (dir.y < 0)
      Rotate(first, a, {1, 0, 0}, kPi);
  }
  void House(float x, float z, float w, float d, float h, Swatch wall, Swatch roof,
             float y = .019f) {
    const float l = x - w * .58f, r = x + w * .58f, b = z - d * .58f, f = z + d * .58f, e = y + h,
                ridge = e + w * .34f;
    Box(x, y, z, w, h, d, wall);
    Face({x, ridge, z + d / 2}, {x - w / 2, e, z + d / 2}, {x + w / 2, e, z + d / 2}, wall);
    Face({x, ridge, z - d / 2}, {x + w / 2, e, z - d / 2}, {x - w / 2, e, z - d / 2}, wall);
    Quad({l, e, b}, {l, e, f}, {x, ridge, f}, {x, ridge, b}, roof);
    Quad({x, ridge, b}, {x, ridge, f}, {r, e, f}, {r, e, b}, roof);
    Beam({x, ridge, b}, {x, ridge, f}, w * .045f, RoofEdge);
    for (int side : {-1, 1}) {
      for (int i = 1; i <= 4; ++i) {
        const float u = i / 5.f, yy = ridge + (e - ridge) * u + .0015f;
        Beam({x + (r - x) * u * side, yy, b}, {x + (r - x) * u * side, yy, f}, w * .021f,
             i % 2 ? RoofEdge : roof);
      }
      Box(x + side * w * .43f, y, z + d * .503f, w * .055f, h, .006f, Oak);
      Box(x + side * w * .27f, y + h * .57f, z + d * .506f, w * .15f, h * .22f, .007f, Charcoal);
    }
    Box(x, y, z + d * .502f, w * .23f, h * .62f, .008f, Oak);
    Box(x, y + h * .31f, z + d * .51f, w * .95f, .005f, .006f, Timber);
  }
  void Tower(float x, float z, float r, float h, bool roof, float y = .018f) {
    Round(x, y, z, r * 1.13f, r, .019f, DarkStone, 10);
    Round(x, y + .018f, z, r, r * .84f, h - .018f, Stone, 10);
    Round(x, y + h - .017f, z, r * .84f, r * 1.06f, .016f, LightStone, 10);
    Round(x, y + h - .002f, z, r * 1.06f, r * 1.06f, .013f, LightStone, 10);
    Box(x, y + h * .47f, z + r * .93f, r * .19f, h * .18f, .006f, Charcoal);
    if (roof) {
      Round(x, y + h + .01f, z, r * 1.14f, .004f, r * 1.2f, Slate, 9);
      Round(x, y + h + r * 1.2f, z, .007f, .003f, .014f, Brass, 8);
    } else
      for (int i = 0; i < 8; ++i) {
        const float a = i * kPi * .25f;
        Box(x + .84f * r * std::sin(a), y + h + .007f, z + .84f * r * std::cos(a), r * .39f, .021f,
            r * .39f, LightStone);
      }
  }
  void Arch(float x, float y, float z, float r, float rise, float depth,
            Swatch stone = LightStone) {
    const float thickness = r * .27f;
    for (float side : {-1.f, 1.f})
      Box(x + side * (r + thickness * .5f), y, z, thickness, rise, depth, Stone);
    for (int j = 0; j < 9; ++j) {
      const auto at = [&](float radius, float angle, float dz) {
        return Position{x + radius * std::cos(angle), y + rise + radius * std::sin(angle), z + dz};
      };
      const float a = kPi * j / 9 + .012f, b = kPi * (j + 1) / 9 - .012f;
      const auto A = at(r, a, depth / 2), B = at(r, b, depth / 2),
                 C = at(r + thickness, b, depth / 2), D = at(r + thickness, a, depth / 2);
      const auto E = at(r, a, -depth / 2), F = at(r, b, -depth / 2),
                 G = at(r + thickness, b, -depth / 2), H = at(r + thickness, a, -depth / 2);
      Quad(A, D, C, B, j % 3 ? stone : Stone);
      Quad(F, G, H, E, Stone);
      Quad(D, H, G, C, stone);
      Quad(E, A, B, F, Stone);
      Quad(A, E, H, D, Mortar);
      Quad(F, B, C, G, Mortar);
    }
  }
};

inline Geometry Sheet() {
  Geometry g;
  constexpr int nx = 92, nz = 56;
  const auto vert = [=](int i, int j) {
    const float u = float(i) / nx, v = float(j) / nz;
    const float edge = std::pow(std::abs(v - .5f) * 2, 12.f);
    const float fray =
        edge * (.010f * std::sin(71 * u) + .007f * std::sin(227 * u) + .006f * std::cos(121 * u));
    const float curl = .008f * edge * (1 + std::sin(34 * u + v * 2));
    return Corner{
        {(u - .5f) * kWidth, kPaper + curl, (v - .5f) * kDepth + fray}, {0, 1, 0}, {u, v}};
  };
  for (int j = 0; j < nz; ++j)
    for (int i = 0; i < nx; ++i) {
      const auto a = vert(i, j), b = vert(i, j + 1), c = vert(i + 1, j + 1), d = vert(i + 1, j);
      g.tris.push_back({a, b, c});
      g.tris.push_back({a, c, d});
    }
  return g;
}
inline Geometry Roller() {
  Geometry g;
  g.Round(0, .054f, 0, .068f, .068f, 2.72f, Timber, 24);
  for (float y : {-.06f, 2.78f}) {
    g.Round(0, y, 0, .053f, .087f, .049f, Oak, 20);
    g.Round(0, y + .034f, 0, .089f, .089f, .028f, Copper, 22);
    g.Round(0, y + .041f, 0, .092f, .092f, .010f, Brass, 22);
    g.Round(0, y + .062f, 0, .082f, .077f, .079f, Timber, 22);
    g.Round(0, y + .148f, 0, .074f, .053f, .046f, Oak, 20);
    g.Round(0, y + .100f, 0, .085f, .085f, .014f, Brass, 22);
    for (int i = 0; i < 14; ++i) {
      const float a = 2 * kPi * i / 14;
      g.Beam({.080f * std::cos(a), y + .067f, .080f * std::sin(a)},
             {.080f * std::cos(a + .22f), y + .097f, .080f * std::sin(a + .22f)}, .007f, Copper);
    }
  }
  g.Rotate(0, {0, 0, 0}, {1, 0, 0}, kPi / 2);
  for (auto& t : g.tris)
    for (auto& v : t) {
      v.p.y += .075f;
      v.p.z -= 1.41f;
    }
  return g;
}
inline Geometry Furniture(const std::array<Position, 2>& lights) {
  Geometry g;
  for (const auto p : lights) {
    const float x = p.x, z = p.z, y = p.y - .028f;
    g.Round(x, 0, z, .148f, .135f, .026f, Copper, 28);
    g.Round(x, .023f, z, .133f, .094f, .031f, Brass, 28);
    g.Round(x, .05f, z, .055f, .026f, y * .34f, Copper, 20);
    g.Round(x, y * .45f, z, .040f, .086f, .026f, Copper, 26);
    g.Round(x, y * .50f, z, .106f, .108f, .012f, Brass, 26);
    g.Round(x, y * .54f, z, .050f, .036f, y * .46f, Wax, 20);
    for (int k = 0; k < 7; ++k) {
      const float a = k * 2 * kPi / 7;
      g.Round(x + .041f * std::cos(a), y * (.55f + .038f * (k % 4)), z + .041f * std::sin(a), .010f,
              .007f, y * .11f, Ivory, 7);
    }
    g.Round(x, y, z, .004f, .003f, .020f, Charcoal, 6);
  }
  // Brass compass and needle, faceted inkwell, a ribbed quill and a wax seal.
  const float x = -2.09f, z = 1.52f;
  g.Round(x, 0, z, .136f, .136f, .030f, Oak, 36);
  g.Round(x, .029f, z, .135f, .13f, .015f, Brass, 36);
  g.Round(x, .044f, z, .118f, .118f, .002f, Ivory, 36);
  for (int i = 0; i < 16; ++i) {
    const float a = i * kPi / 8, c = std::cos(a), s = std::sin(a);
    g.Beam({x + c * .102f, .049f, z + s * .102f}, {x + c * .112f, .049f, z + s * .112f}, .0028f,
           Oak);
  }
  g.Face({x, .050f, z - .097f}, {x - .018f, .050f, z + .016f}, {x + .018f, .050f, z + .016f},
         Burgundy);
  g.Face({x, .051f, z + .076f}, {x + .013f, .051f, z - .013f}, {x - .013f, .051f, z - .013f}, Ink);
  g.Round(x, .050f, z, .011f, .008f, .009f, Brass, 12);
  g.Round(1.98f, .006f, 1.53f, .087f, .083f, .095f, Ink, 8, kPi / 8);
  g.Round(1.98f, .101f, 1.53f, .082f, .045f, .037f, Ink, 8, kPi / 8);
  g.Round(1.98f, .133f, 1.53f, .051f, .056f, .020f, Brass, 16);
  g.Round(1.98f, .152f, 1.53f, .044f, .044f, .005f, Charcoal, 16);
  const auto q = [](float u, float side) {
    const float w = .077f * std::sin(kPi * u) * side;
    return Position{1.98f + .47f * u + w * .66f, .146f + .164f * u + w * .22f,
                    1.53f - .53f * u + w * .74f};
  };
  g.Beam(q(0, 0), q(1, 0), .009f, GoldWood);
  for (int i = 3; i < 21; ++i) {
    const float u = i / 22.f;
    for (float side : {-1.f, 1.f})
      g.Quad(q(u, 0), q(u + .082f, 0), q(u + .12f, side), q(u + .089f, side),
             i % 3 ? Ivory : Stucco);
  }
  g.Round(1.49f, .006f, 1.51f, .094f, .085f, .013f, Burgundy, 18, .24f, .8f);
  g.Round(1.49f, .019f, 1.51f, .058f, .056f, .007f, Cloth, 18);
  g.Round(1.49f, .026f, 1.51f, .043f, .042f, .004f, Burgundy, 18);
  g.Beam({1.52f, .030f, 1.51f}, {1.45f, .031f, 1.51f}, .013f, Cloth);
  return g;
}

inline Geometry WinterLanterns(const std::array<Position, 2>& lights) {
  Geometry g;
  for (const auto p : lights) {
    const float y = p.y - .14f;
    g.Round(p.x, 0, p.z, .128f, .108f, y, Iron, 8);
    g.Round(p.x, y, p.z, .107f, .107f, .023f, Copper, 8);
    g.Round(p.x, p.y + .122f, p.z, .112f, .062f, .045f, Iron, 8);
    g.Round(p.x, p.y + .167f, p.z, .062f, .025f, .038f, Slate, 8);
    for (int j = 0; j < 6; ++j) {
      const float a = (j + .5f) * kPi / 3;
      g.Round(p.x + .085f * std::cos(a), y, p.z + .085f * std::sin(a),
              .010f, .009f, .27f, Copper, 7);
    }
  }
  return g;
}

inline Geometry WinterMiniature(std::string_view family) {
  Geometry g;
  g.Round(0, 0, 0, .106f, .101f, .020f, Slate, 12, .2f, .84f);
  if (family == "trifort") {
    for (int i = 0; i < 3; ++i) {
      const float x = (i - 1) * .092f, z = i == 1 ? -.052f : .029f;
      const float h = i == 1 ? .188f : .119f;
      g.Box(x, .02f, z, .079f, h, .105f, Slate);
      g.Round(x, h + .02f, z, .067f, .008f, .059f, Ivory, 4, kPi / 4);
    }
  } else if (family == "zipline_pylon") {
    for (float x : {-.052f, .052f})
      g.Beam({x, .02f, .03f}, {x, .187f, -.02f}, .017f, Iron);
    g.Beam({-.069f, .186f, -.021f}, {.069f, .186f, -.021f}, .018f, Copper);
    g.Round(0, .02f, 0, .065f, .060f, .012f, Ivory, 8);
  } else {
    g.Round(-.031f, .02f, .01f, .067f, .006f, .116f, Slate, 5, .3f);
    g.Round(-.031f, .104f, .01f, .023f, 0, .032f, Ivory, 5, .3f);
    g.Round(.038f, .02f, -.031f, .064f, .004f, .080f, Slate, 5);
    g.Round(.038f, .075f, -.031f, .025f, 0, .030f, Ivory, 5);
  }
  return g;
}

inline Geometry Miniature(std::string_view model) {
  Geometry g;
  if (model == "traveler_piece") {
    g.Round(0, 0, 0, .045f, .045f, .008f, Oak, 18);
    g.Round(0, .007f, 0, .044f, .036f, .010f, Brass, 18);
    g.Box(-.013f, .016f, .002f, .018f, .040f, .023f, Charcoal);
    g.Box(.013f, .016f, 0, .017f, .042f, .021f, Charcoal);
    g.Round(0, .047f, 0, .029f, .020f, .059f, Burgundy, 9, .2f, .76f);
    g.Round(0, .103f, 0, .015f, .014f, .022f, Ivory, 10);
    g.Round(0, .119f, 0, .020f, .003f, .019f, Slate, 10);
    g.Beam({.020f, .101f, 0}, {.042f, .073f, .006f}, .013f, Cloth);
    g.Beam({.044f, .015f, .007f}, {.042f, .139f, .007f}, .007f, GoldWood);
    g.Round(.042f, .134f, .007f, .008f, 0, .017f, Brass, 8);
    return g;
  }
  g.Round(0, 0, 0, .101f, .097f, .014f, Earth, 14, .31f, .75f);
  g.Round(0, .013f, 0, .096f, .09f, .006f, Grass, 14, .31f, .75f);
  if (model == "crossroads") {
    g.Round(0, .019f, 0, .062f, .056f, .009f, GoldWood, 12);
    g.Box(0, .027f, 0, .013f, .123f, .016f, Oak);
    g.Box(.015f, .102f, 0, .070f, .016f, .013f, Timber);
    g.Face({.061f, .111f, .008f}, {.046f, .097f, .008f}, {.046f, .125f, .008f}, GoldWood);
    g.Box(-.015f, .078f, 0, .063f, .017f, .013f, GoldWood);
  } else if (model == "watergate" || model == "twin_gate" || model == "northgate") {
    const bool north = model == "northgate";
    const bool roof = model == "twin_gate";
    g.Tower(-.071f, 0, north ? .041f : .033f, north ? .142f : .119f, roof);
    g.Tower(.071f, 0, north ? .041f : .033f, north ? .142f : .119f, roof);
    g.Arch(0, .019f, .004f, .041f, .029f, .064f);
    g.Box(0, .093f, 0, .095f, .019f, .046f, Stone);
    for (int i = -1; i <= 1; ++i) g.Box(i * .034f, .109f, 0, .019f, .016f, .042f, LightStone);
  } else if (model == "stone_bridge") {
    g.Arch(0, .020f, 0, .058f, .013f, .101f);
    g.Round(0, .019f, 0, .080f, .080f, .003f, Water, 16, 0, .66f);
    for (float z : {-.051f, .051f})
      for (int k = -3; k <= 3; ++k)
        g.Box(.022f * k, .097f - .005f * std::abs(k), z, .022f, .014f, .012f, Stone);
  } else if (model == "chapel") {
    g.House(.018f, -.012f, .094f, .103f, .098f, LightStone, Slate);
    g.Tower(-.041f, .038f, .029f, .163f, true);
    g.Beam({-.041f, .202f, .038f}, {-.041f, .229f, .038f}, .006f, Brass);
    g.Box(-.041f, .215f, .038f, .025f, .005f, .006f, Brass);
  } else if (model == "orchard") {
    for (int i = 0; i < 5; ++i) {
      const float x = .060f * std::cos(i * 2.35f), z = .050f * std::sin(i * 2.35f),
                  y = .073f + .013f * (i % 3);
      g.Round(x, .020f, z, .008f, .006f, y - .029f, Oak, 7);
      g.Round(x, y - .021f, z, .010f, .032f, .027f, Pine, 8, .3f);
      g.Round(x, y + .006f, z, .033f, .013f, .027f, i % 2 ? Leaf : Moss, 9, .6f);
      g.Round(x + .021f, y + .009f, z - .011f, .013f, .002f, .018f, Grass, 7, .4f);
    }
  } else if (model == "watchtower") {
    for (float x : {-.040f, .040f})
      for (float z : {-.033f, .033f})
        g.Beam({x, .019f, z}, {x * .87f, .151f, z * .87f}, .012f, Oak);
    for (float z : {-.032f, .032f}) {
      g.Beam({-.043f, .021f, z}, {.047f, .122f, z}, .009f, Timber);
      g.Beam({.043f, .021f, z}, {-.047f, .122f, z}, .009f, Timber);
    }
    g.Box(0, .104f, 0, .105f, .015f, .093f, GoldWood);
    g.House(0, 0, .096f, .075f, .041f, Timber, Roof, .118f);
  } else if (model == "watermill" || model == "windmill") {
    const bool wind = model == "windmill";
    g.House(wind ? 0 : -.021f, -.014f, .105f, .092f, wind ? .148f : .089f, Plaster, Roof);
    const float x = wind ? 0 : .057f, y = wind ? .146f : .067f, z = .052f;
    if (!wind) g.Round(.047f, .019f, .022f, .049f, .049f, .004f, Water, 14, 0, 1.20f);
    const size_t i = g.tris.size();
    g.Round(x, y, z, .014f, .012f, .013f, Timber, 12);
    g.Rotate(i, {x, y, z}, {1, 0, 0}, kPi / 2);
    for (int j = 0; j < (wind ? 4 : 10); ++j) {
      const float a = kPi * j * (wind ? .5f : .2f) + .49f, r = wind ? .075f : .041f;
      const float xx = x + r * std::cos(a), yy = y + r * std::sin(a);
      g.Beam({x, y, z + .011f}, {xx, yy, z + .011f}, wind ? .011f : .006f, GoldWood);
      if (wind) {
        const size_t i = g.tris.size();
        g.Box(xx, yy - .025f, z + .013f, .024f, .054f, .007f, Ivory);
        g.Rotate(i, {xx, yy, z}, {0, 0, 1}, a - kPi / 2);
      } else {
        const float b = a + .2f * kPi;
        g.Beam({xx, yy, z + .011f}, {x + r * std::cos(b), y + r * std::sin(b), z + .011f}, .010f,
               Oak);
      }
    }
  } else if (model == "market" || model == "dock") {
    const bool dock = model == "dock";
    if (dock) {
      g.Round(0, .019f, .017f, .104f, .104f, .004f, Water, 16, 0, .69f);
      for (int i = -4; i <= 4; ++i) g.Box(0, .033f, i * .016f, .078f, .010f, .014f, Timber);
    }
    for (float x : {-.045f, .045f}) {
      const float z = dock ? -.025f : (x > 0 ? .024f : -.015f);
      for (float dx : {-.028f, .028f})
        for (float dz : {-.026f, .026f}) g.Box(x + dx, .019f, z + dz, .007f, .080f, .007f, Oak);
      g.Box(x, .046f, z, .061f, .008f, .046f, Timber);
      for (int i = -2; i <= 2; ++i)
        g.Quad({x + i * .014f - .007f, .111f, z - .032f}, {x + i * .014f - .007f, .096f, z + .037f},
               {x + i * .014f + .007f, .096f, z + .037f}, {x + i * .014f + .007f, .111f, z - .032f},
               dock    ? Roof
               : i % 2 ? Cloth
                       : Ivory);
    }
  } else if (model == "stairs") {
    for (int i = 0; i < 7; ++i)
      g.Box(0, .018f, .056f - i * .018f, .138f, .012f + i * .013f, .0185f,
            i % 2 ? LightStone : Stone);
    for (float s : {-1.f, 1.f})
      g.Beam({s * .084f, .034f, .064f}, {s * .084f, .127f, -.065f}, .018f, DarkStone);
  } else if (model == "plaza") {
    for (int i = 0; i < 4; ++i)
      g.Round(0, .019f + i * .008f, 0, .076f - .013f * i, .076f - .013f * i, .009f, LightStone, 14);
    g.Tower(0, 0, .022f, .094f, false, .045f);
    g.Round(0, .169f, 0, .013f, .009f, .020f, DarkStone, 9);
  } else if (model == "waterfall") {
    g.Round(0, .019f, .025f, .084f, .084f, .005f, Water, 16, .2f, .73f);
    for (int i = 0; i < 6; ++i) {
      const float x = (i % 3 - 1) * .050f, z = -.034f + (i / 3) * .029f;
      g.Round(x, .021f, z, .042f, .026f, .133f - .048f * (i / 3), i % 2 ? DarkStone : Stone, 6,
              i * .38f);
    }
    g.Quad({-.022f, .154f, -.028f}, {-.026f, .023f, .031f}, {.024f, .023f, .029f},
           {.018f, .154f, -.028f}, Foam);
    g.Quad({-.032f, .113f, -.004f}, {-.039f, .028f, .058f}, {.019f, .028f, .053f},
           {.021f, .113f, -.004f}, Water);
  } else if (model == "cottages") {
    g.House(-.048f, -.017f, .071f, .080f, .065f, Stucco, Roof);
    g.House(.036f, .015f, .076f, .073f, .077f, Plaster, Roof);
  } else {
    const bool smith = model == "smithy";
    g.House(0, -.004f, smith ? .133f : .151f, .113f, smith ? .090f : .097f, smith ? Stone : Stucco,
            Roof);
    if (smith) {
      g.Box(-.043f, .084f, -.034f, .028f, .096f, .028f, DarkStone);
      g.Box(.058f, .019f, .076f, .042f, .025f, .037f, Oak);
      g.Box(.058f, .045f, .076f, .037f, .011f, .018f, Iron);
    } else {
      for (float x : {-.10f, .083f}) g.Round(x, .019f, .035f, .024f, .021f, .032f, GoldWood, 9);
    }
  }
  return g;
}

inline Geometry Wreck(Disaster kind) {
  Geometry g;
  if (kind == Disaster::kFire) {
    for (float s : {-1.f, 1.f}) {
      g.Box(.085f * s, .002f, 0, .055f, .080f, .126f, Charcoal);
      for (int j = 0; j < 4; ++j) {
        const float z = -.064f + j * .036f;
        g.Beam({s * .116f, .005f, z}, {s * .049f, .115f + std::abs(j - 1) * .012f, z - .016f},
               .019f, Charcoal);
        g.Beam({s * .093f, .041f, z}, {s * .027f, .065f, z + .037f}, .013f, Oak);
      }
    }
    for (int i = 0; i < 11; ++i) {
      const float r = .056f + .006f * i, a = 2.399f * i, x = std::cos(a) * r, z = std::sin(a) * r;
      g.Round(x, .003f, z, .019f, .013f, .010f, i % 3 ? Charcoal : Ember, 6, a);
    }
  } else if (kind == Disaster::kFlood) {
    g.Round(0, .008f, 0, .164f, .164f, .023f, Water, 20, .28f, 1.06f);
    for (float side : {-1.f, 1.f}) {
      for (int i = 0; i < 5; ++i) {
        const float x = side * (.057f + i * .019f);
        const auto n = g.tris.size();
        g.Box(x, .048f + i * .006f, .003f, .0185f, .009f, .135f, Timber);
        g.Rotate(n, {x, .048f + i * .006f, .003f}, {0, 0, 1}, side * .17f);
      }
      g.Beam({side * .093f, .006f, -.056f}, {side * .058f, .102f, -.046f}, .018f, Oak);
      g.Beam({side * .122f, .001f, .053f}, {side * .123f, .117f, .052f}, .024f, Oak);
    }
  } else if (kind == Disaster::kRubble) {
    g.Arch(-.074f, .006f, -.023f, .059f, .045f, .063f, LightStone);
    for (int i = 0; i < 21; ++i) {
      const float x = .145f * std::sin(i * 2.21f), z = .105f * std::cos(i * 3.55f);
      const auto n = g.tris.size();
      g.Box(x, .006f, z, .036f + .010f * (i % 3), .019f + .009f * (i % 4), .027f,
            i % 3 ? Stone : LightStone);
      g.Rotate(n, {x, .006f, z}, {0, 1, 0}, i * .69f);
    }
  } else {
    for (int i = -7; i <= 7; ++i) {
      const float x = i * .019f, z = .019f + .45f * x * x, h = .093f + .019f * (i % 3);
      g.Round(x, .006f, z, .011f, .010f, h, Timber, 7, .3f);
      g.Round(x, h + .006f, z, .010f, 0, .028f, GoldWood, 7, .3f);
    }
    g.Beam({-.142f, .051f, .035f}, {.142f, .059f, .043f}, .018f, Oak);
    g.Box(0, .006f, -.061f, .099f, .050f, .065f, Burgundy);
    g.Beam({-.079f, .006f, .102f}, {-.120f, .114f, -.060f}, .021f, Oak);
    g.Beam({.079f, .006f, .102f}, {.120f, .114f, -.060f}, .021f, Oak);
  }
  return g;
}
}  // namespace market::wartable
