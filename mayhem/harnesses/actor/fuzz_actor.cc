// Fuzzes the request path of the routing service through tyr::actor_t, over a small real graph
// (Utrecht, built from test/data/utrecht_netherlands.osm.pbf by mayhem/build.sh at image build):
// ParseApi/from_json -> loki location search -> sif costing -> thor (astar, bidirectional,
// isochrone, costmatrix/timedistancematrix, map matching via meili) -> odin narrative -> tyr
// serializers (incl. OSRM output). The input is the JSON request body; for targets that cover
// several actions the first byte picks the action.
//
// Built once per target with one of FUZZ_ACTOR_{ROUTE,TRACE,ISOCHRONE,MATRIX,MISC}.
// Bad requests throw valhalla_exception_t (a std::exception) by design, so those are caught.
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <unistd.h>

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>

#include "../common.h"
#include <valhalla/tyr/actor.h>

namespace {
// The graph and config live under <dir of this binary>/build-test/actor/, written by build.sh.
std::string exe_dir() {
  char buf[4096];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0)
    return ".";
  std::string p(buf, n);
  auto slash = p.rfind('/');
  return slash == std::string::npos ? "." : p.substr(0, slash);
}

valhalla::tyr::actor_t& actor() {
  static std::unique_ptr<valhalla::tyr::actor_t> a = [] {
    fuzz_common::quiet_logging();
    const std::string dir = exe_dir() + "/build-test/actor";
    boost::property_tree::ptree pt;
    boost::property_tree::read_json(dir + "/valhalla.json", pt);
    pt.put("mjolnir.tile_dir", dir + "/tiles");
    pt.erase("mjolnir.tile_extract");
    pt.put("mjolnir.tile_extract", "");
    pt.put("mjolnir.traffic_extract", "");
    return std::make_unique<valhalla::tyr::actor_t>(pt, true);
  }();
  return *a;
}
} // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  actor();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  auto& a = actor();
#if defined(FUZZ_ACTOR_ROUTE) || defined(FUZZ_ACTOR_ISOCHRONE)
  std::string req(reinterpret_cast<const char*>(data), size);
  const uint8_t sel = 0;
#else
  if (size < 1)
    return -1;
  const uint8_t sel = data[0];
  std::string req(reinterpret_cast<const char*>(data + 1), size - 1);
#endif
  try {
#if defined(FUZZ_ACTOR_ROUTE)
    (void)sel;
    a.route(req);
#elif defined(FUZZ_ACTOR_ISOCHRONE)
    (void)sel;
    a.isochrone(req);
#elif defined(FUZZ_ACTOR_TRACE)
    if (sel & 1)
      a.trace_route(req);
    else
      a.trace_attributes(req);
#elif defined(FUZZ_ACTOR_MATRIX)
    if (sel & 1)
      a.optimized_route(req);
    else
      a.matrix(req);
#elif defined(FUZZ_ACTOR_MISC)
    switch (sel % 6) {
      case 0: a.locate(req); break;
      case 1: a.expansion(req); break;
      case 2: a.centroid(req); break;
      case 3: a.height(req); break;
      case 4: a.status(req); break;
      default: a.transit_available(req); break;
    }
#else
#error "define one FUZZ_ACTOR_* target"
#endif
  } catch (const std::exception&) {
  }
  a.cleanup();
  return 0;
}
