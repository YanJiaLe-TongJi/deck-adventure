#include <iostream>
#include <stdexcept>

#include "scene/chapter1/Source/runtime/blockade_obj.h"

namespace {
void Check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}
auto Parse(const std::string& input) {
  std::istringstream stream(input);
  return market::ParseBlockadeObj(stream);
}
}  // namespace

int main() {
  const std::string geometry =
      "v -0.5 0 0\nv 0.5 0 0\nv 0.5 1 0\nv -0.5 1 0\n"
      "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n";
  const auto faces = Parse(geometry +
      "f 1/1/1 2/2/1 3/3/1 4/4/1 # quad\n"
      "f -4/-4 -3/-3 -2/-2\n"
      "f 1//-1 2//-1 3//-1\n"
      "f 1 2 3\n"
      "f 1/1/1 2//1 3\n");
  Check(faces.size() == 6, "quad triangulation and all face forms");
  Check(faces[1][2].position[1] == 1 && faces[1][2].uv[0] == 0 &&
            faces[1][2].uv[1] == 1 && faces[1][2].normal[2] == 1,
        "independent positions, UVs and normals preserved");
  Check(faces[2][0].has_uv && !faces[2][0].has_normal && faces[2][1].uv[0] == 1,
        "negative position and UV indices");
  Check(!faces[3][0].has_uv && faces[3][0].has_normal, "v//vn has no UV");
  Check(!faces[4][0].has_uv && !faces[4][0].has_normal, "plain v supports color fallback");
  Check(faces[5][0].has_uv && !faces[5][1].has_uv && !faces[5][2].has_normal,
        "partial face attributes remain absent");
  for (const auto* face : {"f 0 2 3", "f 1/9 2/2 3/3", "f 1//-2 2 3", "f 1/ 2 3",
                           "f -5 2 3", "f 1x 2 3", "f 1 2"})
    Check(Parse(geometry + face).empty(), "malformed OBJ must fall back safely");
  Check(Parse("\xef\xbb\xbf" "v 0 0 0\nv 0 1 0\nv 1 0 0\nf 1 2 3# wall\n").size() == 1,
        "legacy OBJ with no UV data, optional BOM and trailing comment");
  std::cout << "PASS optional blockade OBJ UVs and normals\n";
}
