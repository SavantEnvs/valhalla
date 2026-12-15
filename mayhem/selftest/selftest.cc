// Known-answer checks over the code the harnesses fuzz, built with the project's normal flags.
// Each check prints "PASS <name>" or "FAIL <name>"; test.sh turns that into CTRF.
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include <valhalla/baldr/datetime.h>
#include <valhalla/baldr/graphid.h>
#include <valhalla/baldr/graphtile.h>
#include <valhalla/baldr/openlr.h>
#include <valhalla/midgard/encoded.h>
#include <valhalla/midgard/logging.h>
#include <valhalla/midgard/pointll.h>

using namespace valhalla::baldr;
using namespace valhalla::midgard;

static int failures = 0;
static void check(const std::string& name, bool ok) {
  std::cout << (ok ? "PASS " : "FAIL ") << name << std::endl;
  if (!ok)
    ++failures;
}
static bool near(double a, double b) {
  return std::fabs(a - b) < 1e-5;
}

int main(int argc, char** argv) {
  logging::Configure({{"type", ""}});
  const std::string data_dir = argc > 1 ? argv[1] : "test/data";

  // Google's reference polyline (precision 1e5).
  {
    auto pts = decode<std::vector<PointLL>>(std::string("_p~iF~ps|U_ulLnnqC_mqNvxq`@"), 1e-5);
    check("polyline5_decode", pts.size() == 3 && near(pts[0].lat(), 38.5) &&
                                  near(pts[0].lng(), -120.2) && near(pts[1].lat(), 40.7) &&
                                  near(pts[1].lng(), -120.95) && near(pts[2].lat(), 43.252) &&
                                  near(pts[2].lng(), -126.453));
    check("polyline5_encode", encode(pts, 1e5) == "_p~iF~ps|U_ulLnnqC_mqNvxq`@");
    const std::string e7 = encode7(pts);
    auto p7 = decode7<std::vector<PointLL>>(e7.data(), e7.size());
    check("shape7_roundtrip", p7.size() == 3 && near(p7[2].lat(), 43.252) &&
                                  near(p7[2].lng(), -126.453));
  }
  // Tile path <-> id.
  {
    check("file_suffix", GraphTile::FileSuffix(GraphId(501523, 2, 0)) == "2/000/501/523.gph");
    bool ok = false;
    try {
      GraphId id = GraphId::FromTilePath("/tiles/2/000/501/523.gph");
      ok = id.level() == 2 && id.tileid() == 501523;
    } catch (...) {
    }
    check("from_tile_path", ok);
    bool threw = false;
    try {
      (void)GraphId::FromTilePath("/tiles/9/zzz.gph");
    } catch (...) {
      threw = true;
    }
    check("from_tile_path_rejects", threw);
    GraphId s("2/501523/7");
    check("graphid_string", s.level() == 2 && s.tileid() == 501523 && s.id() == 7);
  }
  // A real tile from upstream's test data.
  {
    std::ifstream f(data_dir + "/bin_tiles/no_bin/2/000/501/523.gph", std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    bool ok = false;
    try {
      auto t = GraphTile::Create(GraphId(501523, 2, 0), std::move(bytes));
      ok = t && t->header()->graphid() == GraphId(501523, 2, 0) &&
           t->header()->end_offset() == 2800 && t->header()->nodecount() > 0;
    } catch (...) {
    }
    check("graphtile_load", ok);
  }
  // OpenLR round trip.
  {
    using namespace valhalla::baldr::OpenLR;
    std::vector<LocationReferencePoint> lrps;
    lrps.reserve(2);
    lrps.emplace_back(5.12, 52.09, 90, 0,
                      LocationReferencePoint::MOTORWAY, nullptr, 250, 0);
    lrps.emplace_back(5.125, 52.091, 270, 0,
                      LocationReferencePoint::MOTORWAY, &lrps.back());
    OpenLr a(lrps, 0, 0);
    OpenLr b(a.toBase64(), true);
    check("openlr_roundtrip", b.lrps.size() == 2 && std::fabs(b.lrps[0].longitude - 5.12) < 1e-4 &&
                                  std::fabs(b.lrps[1].latitude - 52.091) < 1e-4);
  }
  // Date/time parsing.
  {
    check("iso_valid", DateTime::is_iso_valid("2015-05-06T08:00"));
    check("iso_invalid", !DateTime::is_iso_valid("2015-13-06T08:00x"));
    // 2015-05-06 is a Wednesday: bit 3 of the Sunday-first mask.
    check("day_of_week_mask", DateTime::day_of_week_mask("2015-05-06T08:00") == (1u << 3));
    check("seconds_from_midnight", DateTime::seconds_from_midnight("2015-05-06T08:30") == 30600);
  }
  std::cout << "failures=" << failures << std::endl;
  return failures == 0 ? 0 : 1;
}
