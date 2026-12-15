// Fuzzes the encoded-shape decoders (valhalla/midgard/encoded.h): polyline5/polyline6 (the
// encoded_polyline request field and edge shapes) and the varint-7 shape encoding used in tiles,
// then re-encodes the result. Truncated input throws std::runtime_error by contract.
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

#include <valhalla/midgard/encoded.h>
#include <valhalla/midgard/pointll.h>

using valhalla::midgard::PointLL;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string s(reinterpret_cast<const char*>(data), size);
  try {
  auto p6 = valhalla::midgard::decode<std::vector<PointLL>>(s, 1e-6);
  auto p5 = valhalla::midgard::decode<std::vector<PointLL>>(s, 1e-5);
  auto p7 = valhalla::midgard::decode7<std::vector<PointLL>>(s.data(), s.size());
  std::string e6 = valhalla::midgard::encode(p6, 1e6);
  std::string e7 = valhalla::midgard::encode7(p7);
  (void)p5;
  (void)e6;
  (void)e7;
  } catch (const std::exception&) {
  }
  return 0;
}
