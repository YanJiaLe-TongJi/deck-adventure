#pragma once
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/mesh_batch.h"
#include "third_party/rapidjson/document.h"

namespace market {
// Validate the survey before handing any data to the GL thread. The order
// in the file indexes the byte-sized region raster. The number indexes rules.
inline rapidjson::Document ParseTownManifest(std::string_view bytes) {
  using Json = rapidjson::Value;
  using Edge = std::pair<std::string, std::string>;
  const auto require = [](bool ok, const std::string& name) {
    if (!ok) throw std::invalid_argument("Invalid Assets/chapter.json: " + name);
  };
  rapidjson::Document doc;
  require(!bytes.empty() && bytes.size() <= 16 * 1024 * 1024 && bytes.find('\0') == bytes.npos &&
              !doc.Parse<rapidjson::kParseValidateEncodingFlag>(bytes.data(), bytes.size())
                   .HasParseError(),
          "size or encoding");
  const auto field = [&](const Json& obj, const char* key) -> const Json& {
    require(obj.IsObject() && obj.HasMember(key), key);
    return obj[key];
  };
  const auto array = [&](const Json& obj, const char* key, size_t limit) -> const Json& {
    const auto& v = field(obj, key);
    require(v.IsArray() && !v.Empty() && v.Size() <= limit, key);
    return v;
  };
  const auto text = [&](const Json& obj, const char* key) {
    const auto& v = field(obj, key);
    require(v.IsString() && v.GetStringLength() && v.GetStringLength() <= 1024, key);
    std::string value(v.GetString(), v.GetStringLength());
    require(value.find('\0') == value.npos, key);
    return value;
  };
  const auto point = [&](const Json& v, const char* name) {
    require(deck::MeshBatch::Vector(v, 2) && std::abs(v[0].GetDouble()) <= 1e6 &&
                std::abs(v[1].GetDouble()) <= 1e6,
            name);
  };
  const auto& nodes = array(doc, "nodes", 255);
  std::set<int> numbers;
  std::set<std::string> names;
  std::set<Edge> exits;
  for (const auto& n : nodes.GetArray()) {
    const auto from = text(n, "id");
    require(names.insert(from).second, "duplicate " + from);
    text(n, "name");
    const auto& num = field(n, "number");
    require(num.IsInt() && num.GetInt() > 0 && num.GetInt() <= int(nodes.Size()) &&
                numbers.insert(num.GetInt()).second,
            from + ".number");
    for (const auto key : {"pin", "hub"}) point(field(n, key), key);
    for (const auto& p : array(n, "ports", nodes.Size()).GetArray()) {
      text(p, "edge");
      const auto to = text(p, "to");
      require(from != to && exits.emplace(from, to).second, from + " -> " + to);
      for (const auto key : {"at", "arrival", "direction"}) point(field(p, key), key);
      const auto& d = p["direction"];
      require(std::abs(std::hypot(d[0].GetDouble(), d[1].GetDouble()) - 1.) < .01,
              from + ".direction");
      if (p.HasMember("half_width")) {
        const auto& w = p["half_width"];
        require(deck::MeshBatch::Number(w) && w.GetFloat() > 0 && w.GetFloat() < 1e6,
                from + ".half_width");
      }
      for (const auto& q : array(p, "route", 65535).GetArray()) point(q, "route");
    }
  }
  for (const auto& e : array(doc, "edges", nodes.Size() * nodes.Size()).GetArray()) {
    const auto a = text(e, "a"), b = text(e, "b");
    require(exits.erase({a, b}) == 1 && exits.erase({b, a}) == 1,
            "mismatched road " + a + " / " + b);
    const auto& line = array(e, "line", 65535);
    require(line.Size() >= 2, "short road " + a + " / " + b);
    for (const auto& q : line.GetArray()) point(q, "line");
  }
  require(exits.empty(), "unpaired exit");
  return doc;
}
}  // namespace market
