#include "rotate/used_units.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

using outrun::rotate::UsedUnits;
int main(int argc, char** argv) {
  // Synthetic instructions: two constant indices and a descriptor array.
  uint32_t m[] = {0x07230203,0x10000,0,20,0,
    4u<<16|43,1,2,0, 4u<<16|43,1,3,15, 4u<<16|59,4,5,0,
    5u<<16|65,6,7,5,2, 5u<<16|66,6,8,5,3};
  std::span<const uint8_t> bytes(reinterpret_cast<uint8_t*>(m),sizeof(m));
  assert(UsedUnits(bytes) == 0x8001);
  assert(UsedUnits(bytes.first(20)) == 0);
  assert(UsedUnits(bytes.first(sizeof(m)-4)) == 0xffff);
  m[26] = 9;
  assert(UsedUnits(bytes) == 0xffff);
  m[26] = 150;
  assert(UsedUnits(bytes) == 0xffff);
  m[5] = 0;
  assert(UsedUnits(bytes) == 0xffff);
  for (int i=1;i<argc;++i) {
    std::ifstream in(argv[i], std::ios::binary);
    if (!in) return 1;
    std::vector<uint8_t> code(std::istreambuf_iterator<char>{in}, {});
    std::cout << argv[i] << " " << UsedUnits(code) << "\n";
  }
}
