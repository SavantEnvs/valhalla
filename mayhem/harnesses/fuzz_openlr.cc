// Fuzzes the OpenLR line location reference decoder (valhalla/baldr/openlr.h), used for traffic
// segment references. First byte: whether the reference is base64 encoded. Malformed references
// throw std::invalid_argument by contract.
#include <cstdint>
#include <exception>
#include <string>

#include <valhalla/baldr/openlr.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < 1)
    return -1;
  const bool base64 = data[0] & 1;
  std::string ref(reinterpret_cast<const char*>(data + 1), size - 1);
  try {
    valhalla::baldr::OpenLR::OpenLr o(ref, base64);
    (void)o.getLength();
    std::string bin = o.toBinary();
    std::string b64 = o.toBase64();
    valhalla::baldr::OpenLR::OpenLr again(bin, false);
    (void)again.getLength();
    (void)b64;
  } catch (const std::exception&) {
  }
  return 0;
}
