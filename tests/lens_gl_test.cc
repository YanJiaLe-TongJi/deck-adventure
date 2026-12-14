// Exercise the shipped GLSL with synthetic linear-depth discontinuities. No
// dependence on screenshots, a particular level export or a visible window.
#include <GL/glew.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "canyon_shaders.h"
#include "glfw3.h"
#include "scene/chapter1/Source/runtime/chapter_profile.h"

namespace {
using Pixel = std::array<unsigned char, 4>;
using namespace market;
void Check(bool pass, const char* why) {
  if (!pass) throw std::runtime_error(why);
}
GLuint Compile(GLenum type, const char* source) {
  const GLuint id = glCreateShader(type);
  glShaderSource(id, 1, &source, nullptr);
  glCompileShader(id);
  GLint ok;
  glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char reason[2048]{};
    glGetShaderInfoLog(id, sizeof(reason), nullptr, reason);
    throw std::runtime_error(reason);
  }
  return id;
}
GLuint Link(const char* vertex, const char* fragment) {
  const auto id = glCreateProgram();
  const auto vs = Compile(GL_VERTEX_SHADER, vertex);
  const auto fs = Compile(GL_FRAGMENT_SHADER, fragment);
  glAttachShader(id, vs);
  glAttachShader(id, fs);
  glBindAttribLocation(id, 0, "a_position");
  glBindAttribLocation(id, 1, "a_texCoord");
  glBindAttribLocation(id, 2, "a_normal");
  glLinkProgram(id);
  GLint ok;
  glGetProgramiv(id, GL_LINK_STATUS, &ok);
  Check(ok, "shader link failed");
  glDeleteShader(vs);
  glDeleteShader(fs);
  return id;
}
struct Frame {
  int w, h, tw, th;
};
void Measure(const ChapterProfile& profile, GLuint program, Frame size) {
  const auto [w, h, tw, th] = size;
  const float focus = profile.focus_distance, range = profile.depth_range;
  const auto z = [&](float metres) {
    return static_cast<unsigned char>(std::lround(255 * metres / range));
  };
  const auto near_z = z(5), far_z = z(focus + 38), sharp = z(focus);
  // Paint the padded area a forbidden colour at the same depth to detect
  // taps outside the active rectangle even when depth rejection works.
  std::vector<Pixel> source(tw * th, Pixel{255, 0, 255, near_z});
  const auto at = [&](int x, int y) -> Pixel& { return source[(h / 2 + y) * tw + w / 2 + x]; };
  for (int y = 0; y < h; ++y) std::fill_n(source.begin() + y * tw, w, Pixel{0, 0, 0, near_z});
  for (int y = -40; y <= 40; ++y)
    for (int x = -40; x <= 40; ++x) {
      at(x - 126, y)[3] = far_z;
      at(x, y + 96) = x < 0 ? Pixel{0, 0, 0, near_z} : Pixel{255, 150, 20, far_z};
      at(x, y - 96) = x < 0 ? Pixel{0, 0, 0, sharp} : Pixel{255, 150, 20, sharp};
    }
  at(-126, 0) = {245, 245, 245, far_z};
  at(126, 0) = {245, 245, 245, near_z};
  at(0, 0) = {251, 175, 60, near_z};  // occluded gold rim, wall alpha
  // Three same-depth glow probes: sub-.88 furnace, azure and violet.
  for (int y = -22; y <= 22; ++y)
    for (int x = -22; x <= 22; ++x) {
      // The only hot, textured, far patch in the lower half. Repeat at
      // focus and beside the actor so a blanket distortion is detectable.
      const auto stripe = static_cast<unsigned char>(x % 3 ? 237 : 133);
      at(x + 215, y - 100) = {stripe, 75, 19, far_z};
      at(x - 215, y - 100) = {stripe, 75, 19, sharp};
      if (x >= 10 && y > 0 && y <= 12) at(x, y) = {stripe, 75, 19, far_z};
      at(x + 116, y - 96) = x < 0 ? Pixel{0, 0, 0, sharp} : Pixel{220, 109, 27, sharp};
      at(x - 116, y - 96) = x < 0 ? Pixel{0, 0, 0, sharp} : Pixel{70, 204, 225, sharp};
      at(x + 116, y + 96) = x < 0 ? Pixel{0, 0, 0, sharp} : Pixel{175, 98, 226, sharp};
    }
  GLuint textures[2]{}, framebuffer = 0;
  glGenTextures(2, textures);
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glBindTexture(GL_TEXTURE_2D, textures[1]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[1], 0);
  Check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "incomplete FBO");
  glViewport(0, 0, w, h);
  glUseProgram(program);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, textures[0]);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, source.data());
  const auto u = [&](const char* name) { return glGetUniformLocation(program, name); };
  const float identity[16]{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  glUniformMatrix4fv(u("u_MVPMatrix"), 1, GL_FALSE, identity);
  glUniform1i(u("u_texture"), 0);
  glUniform1f(u("u_focusOffset"), 0);
  glUniform1f(u("u_farBlur"), 1);
  if (profile.Chunked()) {
    Check(u("u_chapterTheme") >= 0 && u("u_time") >= 0, "missing lens theme or time");
    glUniform1f(u("u_chapterTheme"), float(profile.kind));
    glUniform1f(u("u_time"), 1.37f);
  }
  glUniform2f(u("u_optics"), focus, range);
  glUniform2f(u("u_texel"), 1.f / tw, 1.f / th);
  const float ex = float(w) / tw, ey = float(h) / th;
  glUniform2f(u("u_extent"), ex, ey);
  glUniform4f(u("u_actorBounds"), .5f, .5f, .055f, focus);
  const float xy[]{-1, -1, 1, -1, -1, 1, 1, 1};
  const float uv[]{0, 0, ex, 0, 0, ey, ex, ey};
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, xy);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, uv);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  std::vector<Pixel> result(w * h);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, result.data());
  Check(glGetError() == GL_NO_ERROR, "lens draw error");
  const auto red = [&](int x, int y) { return int(result[(h / 2 + y) * w + w / 2 + x][0]); };
  const auto ratio = [&](int center) {
    double xx = 0, yy = 0;
    for (int y = -18; y <= 18; ++y)
      for (int x = -18; x <= 18; ++x) {
        const int power = red(center + x, y);
        xx += x * x * power;
        yy += y * y * power;
      }
    Check(xx > 0 && yy > 0, "blur not applied");
    return std::sqrt(xx / yy);
  };
  const double front = ratio(126), back = ratio(-126);
  const int rim = red(0, 0), leak = red(-1, 96), glow = red(-1, -96);
  const int copper = red(115, -96);
  const int azure = result[(h / 2 - 96) * w + w / 2 - 117][2];
  const int violet = result[(h / 2 + 96) * w + w / 2 + 115][2];
  if (profile.Chunked()) glUniform1f(u("u_time"), 2.63f);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  std::vector<Pixel> later(w * h);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, later.data());
  Check(glGetError() == GL_NO_ERROR, "second lens draw error");
  int distortion = 0;
  for (int i = 0; i < w * h; ++i) {
    if (later[i] == result[i]) continue;
    const int x = i % w - w / 2, y = i / w - h / 2;
    Check(profile.Forge(), "heat outside the forge");
    Check((std::abs(x - 215) <= 22 && std::abs(y + 100) <= 22) ||
              (x >= 0 && x <= 40 && std::abs(y - 96) <= 40),
          "heat moved the subject, focus plane, wall or cold background");
    if (x > 170) ++distortion;
  }
  if (profile.Forge()) Check(distortion > 200, "no heat refraction on the far lava");
  std::cout << "chapter " << int(profile.kind) << " " << w << "x" << h << " on " << tw << "x" << th
            << " near/far axis ratios " << front << '/' << back << " rim=" << rim
            << " wall=" << leak << " bloom=" << glow << " copper/azure/violet=" << copper << '/'
            << azure << '/' << violet << " heat=" << distortion << '\n';
  Check(std::abs(front - 1) < .03 && std::abs(back - 1) < .03, "anisotropic bokeh");
  Check(rim >= 235 && red(1, 0) < 4, "gold outline lost contrast");
  Check(glow >= 8 && leak <= 1, "bloom disabled or leaked through wall");
  if (profile.Forge()) {
    Check(copper >= 4 && azure >= 8 && violet >= 8 && glow < 60, "forge glow missing or too hot");
  } else {
    Check(copper == 0 && azure == 0 && violet == 0, "forge grading reached an earlier chapter");
  }
  Check(red(w / 2 - 1, 0) == 0 && red(0, h / 2 - 1) == 0, "padding sampled");
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteTextures(2, textures);
}

// Test radiance before the native RGBA8 store clamps highlight cores. Use
// the same vertex data and uniforms as the OBJ pass, independent of the
// artist's latest texture export. Alpha must always equal linear depth.
void ForgeMaterials() {
  const auto program = Link(canyon_shaders::winter_vert, canyon_shaders::winter_frag);
  glUseProgram(program);
  constexpr int side = 96;
  using Sample = std::array<float, 4>;
  GLuint textures[2]{}, framebuffer = 0;
  glGenTextures(2, textures);
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glBindTexture(GL_TEXTURE_2D, textures[1]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, side, side, 0, GL_RGBA, GL_FLOAT, nullptr);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[1], 0);
  Check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "float FBO");
  glViewport(0, 0, side, side);
  glBindTexture(GL_TEXTURE_2D, textures[0]);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  const auto u = [&](const char* name) { return glGetUniformLocation(program, name); };
  const auto paint = [&](auto color) {
    std::vector<Pixel> tile;
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) tile.push_back(color(x, y));
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, tile.data());
  };
  const float xy[]{-1, -1, 1, -1, -1, 1, 1, 1}, uv[]{0, 0, 1, 0, 0, 1, 1, 1};
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, xy);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, uv);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttrib3f(2, 0, -1, 0);
  float model[16]{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  glUniformMatrix4fv(u("u_MVPMatrix"), 1, GL_FALSE, model);
  glUniform1f(u("u_chapterTheme"), 3);
  glUniform1f(u("u_depthRange"), 120);
  glUniform2f(u("u_diffuseSize"), side, side);
  glUniform3f(u("u_light"), 0, 1, 0);
  glUniform3f(u("u_forward"), 0, 0, -1);
  glUniform4f(u("u_aoBounds"), -50, -50, 100, 100);
  glUniform4f(u("u_shadowAtlas"), 128, 128, 128, 1536);
  glUniform4f(u("u_tint"), 1, 1, 1, 1);
  const auto draw = [&](float kind, float t, float height = 0, float x = 0) {
    model[12] = x;
    model[13] = height;
    model[14] = -6.9f;
    glUniformMatrix4fv(u("u_model"), 1, GL_FALSE, model);
    glUniform3f(u("u_eye"), x, height, model[14] + 30);
    glUniform1f(u("u_kind"), kind);
    glUniform1f(u("u_time"), t);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    std::vector<Sample> frame(side * side);
    glReadPixels(0, 0, side, side, GL_RGBA, GL_FLOAT, frame.data());
    Check(glGetError() == GL_NO_ERROR, "forge material draw error");
    for (auto p : frame)
      Check(std::abs(p[3] - .25f) < .0005f && std::isfinite(p[0] + p[1] + p[2]),
            "incorrect material depth or invalid colour");
    return frame;
  };
  paint([](int x, int y) {
    return (x + y) % 19 < 4 ? Pixel{255, 196, 40, 255} : Pixel{52, 34, 22, 255};
  });
  const auto a = draw(17, 0), b = draw(17, 1.17f);
  int hot = 0, dark = 0, moved = 0;
  for (size_t i = 0; i < a.size(); ++i) {
    hot += a[i][0] > 1 && a[i][1] > .32f;
    dark += a[i][0] < .17f;
    moved += std::abs(a[i][0] - b[i][0]) > .58f;
  }
  Check(hot > 800 && dark > 5400 && moved > 500, "lost lava veins, dark crust or flow");
  // Constant red is common in the artist's tap paint. The flow must
  // preserve the green-channel variation even when all the reds clip.
  paint([](int, int y) {
    return Pixel{255, static_cast<unsigned char>(y % 16 < 8 ? 45 : 218), 9, 255};
  });
  for (int mode : {1, 3}) {
    glUniform1f(u("u_lavaMode"), float(mode));
    const auto stream = draw(17, 0);
    const auto falling = draw(17, .25f);
    int bands = 0;
    for (size_t i = 0; i < stream.size(); ++i)
      bands += std::abs(stream[i][1] - falling[i][1]) > .18f;
    Check(bands > 1500, "flat or frozen lava stream");
  }
  glUniform1f(u("u_lavaMode"), 0);
  const float low = draw(15, 0)[0][0], high = draw(15, 0, 37)[0][0];
  Check(low > high + .28f && std::abs(low - draw(15, 1.35f)[0][0]) > .01f,
        "missing pulsing magma beneath the bridge");
  glVertexAttrib3f(2, -1, 0, 0);
  const float inward = draw(15, 0, 4, 14)[0][0];
  glVertexAttrib3f(2, 1, 0, 0);
  Check(inward > draw(15, 0, 4, 14)[0][0] + .10f, "cavern wall light faces outward");
  glUniform4f(u("u_altars[0]"), 0, 0, -6.9f, -2);
  const float sealed = draw(21, 0)[0][2];
  glUniform4f(u("u_altars[0]"), 0, 0, -6.9f, 2);
  Check(sealed < .12f && draw(21, 0)[0][2] > .70f, "sealed inlay remained luminous");
  paint([](int, int) { return Pixel{111, 72, 45, 255}; });
  constexpr int center = side * (side / 2) + side / 2;
  const float shade = draw(15, 0, 0, 37)[center][0];
  glUniform4f(u("u_fireX"), 39, 0, -6.9f, 1.5f);
  const float facing = draw(15, 0, 0, 37)[center][0];
  glVertexAttrib3f(2, -1, 0, 0);
  const float wrapped = draw(15, 0, 0, 37)[center][0];
  Check(facing > wrapped + .25f && wrapped > shade + .035f, "last light slot or wrap inactive");
  glUniform4f(u("u_fireX"), 0, 0, 0, 0);
  glVertexAttrib3f(2, 0, .7071f, .7071f);
  const float glint = draw(16, 0, 0, 37)[center][0];
  Check(glint > draw(15, 0, 0, 37)[center][0] + .23f, "no specular on metal");
  // A quarter turn around the cog spindle must rotate the metal normal
  // into the same highlight. All draws also verify the linear depth above.
  glVertexAttrib3f(2, .7071f, 0, .7071f);
  const float unturned = draw(16, 0, 0, 37)[center][0];
  model[0] = model[5] = 0;
  model[1] = 1;
  model[4] = -1;
  const float turned = draw(16, 0, 0, 37)[center][0];
  Check(turned > unturned + .2f && std::abs(turned - glint) < .03f, "stationary gear normal");
  model[0] = model[5] = 1;
  model[1] = model[4] = 0;
  glUniform4f(u("u_impact"), 37, 0, -6.4f, 1.f);
  Check(draw(16, 0, 0, 37)[center][0] > unturned + .2f, "missing anvil spill");
  glUniform4f(u("u_impact"), 0, 0, 0, 0);
  std::cout << "metal before/after rotation=" << unturned << '/' << turned << '\n';
  glVertexAttrib3f(2, 1, 0, 0);
  paint([](int, int) { return Pixel{255, 218, 103, 255}; });
  for (int kind : {18, 22}) {
    const auto peak = draw(float(kind), .32f)[side * side / 2];
    const auto dim = draw(float(kind), .82f)[side * side / 2];
    Check(peak[0] > 1.14f && peak[0] < 1.45f && dim[0] > .9f && std::abs(peak[0] - dim[0]) > .01f &&
              peak[1] > 2 * peak[2],
          "missing amber pulse or clipped emissive core");
    std::cout << "kind " << kind << " peak=" << peak[0] << " dim=" << dim[0] << '\n';
  }
  paint(
      [](int x, int) { return Pixel{255, static_cast<unsigned char>(28 + x / 16 * 40), 9, 255}; });
  float green = 0;
  for (int i = 0; i < 6; ++i) {
    const auto frame = draw(12, (i + .5f) / 9.f);
    Check(frame.front()[1] > green + .04f, "fire atlas frozen or frame out of order");
    for (auto p : frame)
      Check(std::abs(p[1] - frame.front()[1]) < .034f, "split frame within a fire card");
    green = frame.front()[1];
  }
  std::cout << "PASS lava hot=" << hot << " cold=" << dark << " flow=" << moved
            << " underglow=" << low << '/' << high << " sealed=" << sealed << " wrap=" << wrapped
            << " glint=" << glint << " fire_frames=6 linear_depth=.25\n";
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteTextures(2, textures);
  glUseProgram(0);
  glDeleteProgram(program);
}
}  // namespace

int main(int argc, char** argv) {
  try {
    Check(glfwInit() != 0, "GLFW init failed");
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    auto* view = glfwCreateWindow(64, 64, "Lens regression", nullptr, nullptr);
    Check(view, "OpenGL context unavailable");
    glfwMakeContextCurrent(view);
    Check(glewInit() == GLEW_OK, "GLEW init failed");
    glDisable(GL_DITHER);
    if (argc == 2 && std::string_view(argv[1]) == "--forge-materials") {
      ForgeMaterials();
    } else {
      for (const auto profile :
           {LegacyTownProfile(), Profile(ChapterKind::kRiverTown), Profile(ChapterKind::kGlacierCanyon),
            Profile(ChapterKind::kForgeDepths)}) {
        const auto program = Link(canyon_shaders::lens_vert,
                                  profile.Chunked() ? canyon_shaders::lens_frag : market_lens_frag);
        for (Frame f : {Frame{960, 540, 960, 540}, Frame{720, 540, 1024, 1024},
                        Frame{1920, 1080, 2048, 2048}})
          Measure(profile, program, f);
        glUseProgram(0);
        glDeleteProgram(program);
      }
    }
    glfwDestroyWindow(view);
    glfwTerminate();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    glfwTerminate();
    return 1;
  }
}
