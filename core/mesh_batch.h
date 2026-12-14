#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

namespace deck {
// All town mesh versions store eight floats followed by unsigned 16-bit triangles.
// Validate untrusted 64-bit JSON values *before* narrowing or doing pointer math.
struct MeshBatch {
  static constexpr std::size_t stride = 8 * sizeof(float);
  std::size_t offset, vertices, indices;

  template <typename Json>
  static bool Number(const Json& number) {
    return number.IsNumber() && std::abs(number.GetDouble()) <= std::numeric_limits<float>::max();
  }

  template <typename Json>
  static bool Vector(const Json& value, std::size_t n) {
    if (!value.IsArray() || value.Size() < n) return false;
    for (std::size_t i = 0; i < n; ++i)
      if (!Number(value[static_cast<unsigned>(i)])) return false;
    return true;
  }

  template <typename Json>
  static bool Material(const Json& name) {
    if (!name.IsString()) return false;
    const std::string_view key(name.GetString(), name.GetStringLength());
    return !key.empty() && key.front() != '/' && key.find_first_of("\\:") == key.npos &&
           key.find("..") == key.npos && key.find('\0') == key.npos;
  }

  template <typename Json>
  static bool Textured(const Json& batch) {
    return batch.IsObject() && batch.HasMember("texture") && Material(batch["texture"]) &&
           batch.HasMember("tag") && batch["tag"].IsString() && batch.HasMember("origin") &&
           Vector(batch["origin"], 3) && batch.HasMember("center") && Vector(batch["center"], 3) &&
           batch.HasMember("repeat") && batch["repeat"].IsBool();
  }

  static bool Range(std::size_t bytes, std::uint64_t at, std::uint64_t n, std::uint64_t count,
                    MeshBatch& result) {
    if (at > bytes || !n || n > 65535 || !count || count % 3) return false;
    auto remaining = bytes - static_cast<std::size_t>(at);
    if (n > remaining / stride) return false;
    remaining -= static_cast<std::size_t>(n) * stride;
    if (count > remaining / sizeof(std::uint16_t)) return false;
    result = {static_cast<std::size_t>(at), static_cast<std::size_t>(n),
              static_cast<std::size_t>(count)};
    return true;
  }

  template <typename Json>
  static bool Read(const Json& b, const unsigned char* data, std::size_t bytes, MeshBatch& out) {
    if (!data || !b.IsObject() || !b.HasMember("offset") || !b["offset"].IsUint64() ||
        !b.HasMember("vertices") || !b["vertices"].IsUint64() || !b.HasMember("indices") ||
        !b["indices"].IsUint64())
      return false;
    return Validate(data, bytes, b["offset"].GetUint64(), b["vertices"].GetUint64(),
                    b["indices"].GetUint64(), out);
  }

  static bool Validate(const unsigned char* data, std::size_t bytes, std::uint64_t at,
                       std::uint64_t n, std::uint64_t count, MeshBatch& out) {
    MeshBatch batch{};
    if (!data || !Range(bytes, at, n, count, batch)) return false;
    const auto* p = data + batch.offset;
    for (std::size_t i = 0; i < batch.vertices; ++i, p += stride) {
      float vertex[8];
      std::memcpy(vertex, p, stride);
      for (float x : vertex)
        if (!std::isfinite(x)) return false;
    }
    for (std::size_t i = 0; i < batch.indices; ++i, p += sizeof(std::uint16_t)) {
      std::uint16_t value;
      std::memcpy(&value, p, sizeof(value));
      if (value >= batch.vertices) return false;
    }
    out = batch;
    return true;
  }
};
}  // namespace deck
