// Fuzzes loading a routing tile extract (the tar valhalla_build_extract writes, configured as
// mjolnir.tile_extract): midgard::tar header walking over a memory-mapped file, the optional
// index.bin fast path (midgard::sequence), tile-path -> GraphId parsing, and then loading every
// tile it found through baldr::GraphReader::GetGraphTile. The input is written to a fresh file
// under $TMPDIR per run and removed afterwards; the reader is built per input.
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

#include <boost/property_tree/ptree.hpp>

#include "common.h"
#include <valhalla/baldr/graphreader.h>

using namespace valhalla::baldr;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzz_common::quiet_logging();
  const char* tmp = std::getenv("TMPDIR");
  std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/valhalla-extract-XXXXXX";
  std::vector<char> buf(tmpl.begin(), tmpl.end());
  buf.push_back('\0');
  int fd = mkstemp(buf.data());
  if (fd < 0)
    return 0;
  close(fd);
  const std::string path(buf.data());
  {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data), size);
  }
  try {
    boost::property_tree::ptree pt;
    pt.put("tile_extract", path);
    pt.put("tile_dir", "");
    GraphReader reader(pt);
    size_t n = 0;
    for (const auto& id : reader.GetTileSet()) {
      if (++n > 16)
        break;
      auto tile = reader.GetGraphTile(id);
      if (tile && tile->header()->nodecount())
        (void)tile->node(0)->edge_count();
    }
  } catch (const std::exception&) {
  }
  std::error_code ec;
  std::filesystem::remove(path, ec);
  return 0;
}
