#include "rotate/vertex_layout.h"
#include <cassert>
#include <random>
#include <unordered_map>

struct Element { uint16_t stream; uint32_t type; };
struct Format { uint32_t size; };

int main() {
  outrun::rotate::VertexLayout<Format> layout;
  std::mt19937 rng(55);
  // Reuse a single layout while the game changes a shader's fetch words.
  for (int n = 0; n < 10000; ++n) {
    std::vector<Element> inputs;
    std::unordered_map<uint16_t, uint32_t> strides;
    for (size_t count = rng() % 33; count; --count) {
      uint16_t s = rng() % 8 + 88;
      inputs.push_back({s, static_cast<uint32_t>(rng() & 1023)});
      if (rng() & 1) strides[s] = rng() % 8 * 4;
    }
    auto convert = [](Element el) { return Format{4u + (el.type & 3) * 4}; };
    layout.Prepare(inputs, strides, convert);
    assert(layout.has_template == std::any_of(inputs.begin(), inputs.end(),
                                              [](Element el) { return !(el.type & 63); }));
    std::vector<uint16_t> streams;
    uint32_t offset = 0;
    assert(layout.offsets.size() == inputs.size() && layout.formats.size() == inputs.size());
    for (size_t k = 0; k < inputs.size(); ++k) {
      auto s = inputs[k].stream;
      if (std::find(streams.begin(), streams.end(), s) == streams.end()) streams.push_back(s);
      assert(layout.offsets[k] == offset && layout.formats[k].size == convert(inputs[k]).size);
      offset += convert(inputs[k]).size;
    }
    assert(layout.size == offset && layout.streams == streams && layout.strides.size() == streams.size());
    for (size_t k = 0; k < streams.size(); ++k) assert(layout.strides[k] == strides[streams[k]]);
  }
}
