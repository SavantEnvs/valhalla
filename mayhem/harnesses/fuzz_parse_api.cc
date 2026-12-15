// Fuzzes valhalla::ParseApi: the JSON request parser every HTTP/actor request goes through
// (rapidjson + src/worker.cc from_json: locations, costing options via sif, date_time, shapes,
// encoded polylines, exclude polygons). The first byte selects the Options::Action the request is
// parsed for; the rest is the JSON body. Bad requests throw valhalla_exception_t (a
// std::exception) by design, so those are caught.
#include <cstdint>
#include <exception>
#include <string>

#include "common.h"
#include <valhalla/proto/api.pb.h>
#include <valhalla/worker.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzz_common::quiet_logging();
  if (size < 1)
    return -1;
  // Actions 1..13 (route .. tile) are the ones ParseApi accepts.
  const auto action = static_cast<valhalla::Options::Action>(1 + data[0] % 13);
  std::string request(reinterpret_cast<const char*>(data + 1), size - 1);
  valhalla::Api api;
  try {
    valhalla::ParseApi(request, action, api);
    std::string out;
    api.SerializeToString(&out);
  } catch (const std::exception&) {
  }
  return 0;
}
