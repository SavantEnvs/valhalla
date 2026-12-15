// Fuzzes the tile path <-> GraphId mapping: baldr::GraphId::FromTilePath parses a tile file path
// (as found in tile directories and tar extracts), GraphId(string) parses "level/tile/id", and
// GraphTile::FileSuffix renders a path back. Invalid paths/ids throw std::exception by contract.
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>

#include <valhalla/baldr/graphid.h>
#include <valhalla/baldr/graphtile.h>

using namespace valhalla::baldr;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size >= 8) {
    uint64_t raw;
    std::memcpy(&raw, data, 8);
    try {
      (void)GraphTile::FileSuffix(GraphId(raw));
      (void)GraphTile::FileSuffix(GraphId(raw), SUFFIX_COMPRESSED);
    } catch (const std::exception&) {
    }
  }
  std::string path(reinterpret_cast<const char*>(data), size);
  try {
    GraphId id = GraphId::FromTilePath(path);
    (void)GraphTile::FileSuffix(id);
  } catch (const std::exception&) {
  }
  try {
    GraphId id(path);
    (void)GraphTile::FileSuffix(id.tile_base());
  } catch (const std::exception&) {
  }
  return 0;
}
