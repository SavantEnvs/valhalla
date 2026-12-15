// Fuzzes the routing graph tile format (.gph): baldr::GraphTile::Create from raw bytes, which
// validates the header and lays out the sections, then walks nodes, directed edges, edge info
// (names, encoded shape), signs, restrictions and lane connectivity through the public accessors.
// The tile id used is the one valhalla's own loader would derive from the tile header.
#include <cstdint>
#include <cstring>
#include <exception>
#include <vector>

#include "common.h"
#include <valhalla/baldr/graphtile.h>
#include <valhalla/baldr/graphtileheader.h>

using namespace valhalla::baldr;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzz_common::quiet_logging();
  if (size < sizeof(GraphTileHeader))
    return -1; // GraphTile::Initialize's own minimum; it throws below this.
  GraphTileHeader hdr;
  std::memcpy(&hdr, data, sizeof(hdr));
  GraphId id = hdr.graphid();
  if (!id.is_valid() || id.level() > TileHierarchy::get_max_level())
    return -1;
  try {
    auto tile = GraphTile::Create(id, std::vector<char>(data, data + size));
    if (!tile)
      return 0;
    const GraphTileHeader* h = tile->header();
    const uint32_t nodes = h->nodecount() < 256 ? h->nodecount() : 256;
    const uint32_t edges = h->directededgecount() < 256 ? h->directededgecount() : 256;
    for (uint32_t i = 0; i < nodes; ++i) {
      const NodeInfo* n = tile->node(i);
      (void)tile->get_node_ll(GraphId(id.tileid(), id.level(), i));
      (void)n->edge_count();
    }
    for (uint32_t i = 0; i < edges; ++i) {
      const DirectedEdge* de = tile->directededge(i);
      auto ei = tile->edgeinfo(de);
      (void)ei.GetNames();
      (void)ei.shape();
      (void)ei.GetTaggedValues();
      if (de->sign())
        (void)tile->GetSigns(i);
      if (de->access_restriction())
        (void)tile->GetAccessRestrictions(i, kAllAccess);
      if (de->laneconnectivity())
        (void)tile->GetLaneConnectivity(i);
    }
  } catch (const std::exception&) {
  }
  return 0;
}
