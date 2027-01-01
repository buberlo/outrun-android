#pragma once
#include <stdexcept>
#include <string>
#include <string_view>

namespace outrun::rotate {
// XenosRecomp lists the four types by sampler, so successive members can
// jump from c12 back to c0. DXC rejects that cbuffer layout for SPIR-V.
// Every set on this renderer already maps a unit to the same array index
// in all four heaps. Resolve those indices when translating the shader.
inline void FixedUnits(std::string& text) {
  constexpr std::string_view suffix = "DescriptorIndex : packoffset(c";
  constexpr std::string_view channels = "xyzw";
  size_t cursor = 0;
  while ((cursor = text.find(suffix, cursor)) != std::string::npos) {
    const auto start = text.rfind("uint ", cursor);
    const auto reg = cursor + suffix.size();
    const auto dot = text.find('.', reg);
    if (start == std::string::npos || dot == std::string::npos || dot + 3 >= text.size() ||
        text.compare(dot + 2, 2, ");") || text.find_first_of("\r\n", start) < dot)
      throw std::runtime_error("Unexpected shader unit declaration");
    const auto channel = channels.find(text[dot + 1]);
    const unsigned row = std::stoul(text.substr(reg, dot - reg));
    if (row >= 16 || channel == std::string_view::npos)
      throw std::runtime_error("Out of range shader unit");
    const auto name = text.substr(start + 5, cursor + std::string_view("DescriptorIndex").size() - (start + 5));
    const auto definition = "#define " + name + " " + std::to_string((row % 4) * 4 + channel) + "u";
    text.replace(start, dot + 4 - start, definition);
    cursor = start + definition.size();
  }
}
} // namespace outrun::rotate
