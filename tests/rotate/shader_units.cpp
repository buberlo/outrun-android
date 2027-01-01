#include "rotate/shader_units.h"
#include <cassert>
#include <string>

int main() {
  std::string source, expected;
  for (int unit = 0; unit < 16; ++unit) {
    for (int kind = 0; kind < 4; ++kind) {
      auto name = "tex" + std::to_string(unit) + "_" + std::to_string(kind) + "DescriptorIndex";
      source += "\tuint " + name + " : packoffset(c" + std::to_string(4 * kind + unit / 4) + "."
                + "xyzw"[unit % 4] + ");\n";
      expected += "\t#define " + name + " " + std::to_string(unit) + "u\n";
    }
  }
  outrun::rotate::FixedUnits(source);
  assert(source == expected);
  std::string bad = "uint s_Texture2DDescriptorIndex : packoffset(c16.x);\n";
  try {
    outrun::rotate::FixedUnits(bad);
    return 1;
  } catch (const std::runtime_error&) {}
}
