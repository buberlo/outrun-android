#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace outrun::rotate {

// Only depends on the parsed vertex fetches. Buffer addresses, endian mode,
// data and fallback strides from SetStreamSource are dynamic on every draw.
template<class Format>
struct VertexLayout {
  std::vector<uint16_t> streams;
  std::vector<uint32_t> strides;
  std::vector<Format> formats;
  std::vector<uint32_t> offsets;
  uint32_t size = 0;
  bool has_template = false;

  template<class Elements, class Strides, class Convert>
  void Prepare(const Elements& elements, const Strides& fetch, Convert convert) {
    streams.clear();
    strides.clear();
    formats.clear();
    offsets.clear();
    size = 0;
    has_template = false;
    for (const auto& el : elements) {
      if (std::find(streams.begin(), streams.end(), el.stream) == streams.end()) {
        streams.push_back(el.stream);
        const auto it = fetch.find(el.stream);
        strides.push_back(it == fetch.end() ? 0u : it->second);
      }
      has_template |= (el.type & 63) == 0;
      offsets.push_back(size);
      formats.push_back(convert(el));
      size += formats.back().size;
    }
  }
};
}  // namespace outrun::rotate
