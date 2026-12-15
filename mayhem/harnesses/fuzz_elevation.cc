// Fuzzes elevation tile loading in skadi::sample (src/skadi/sample.cc): the data directory scan,
// .hgt file-name parsing, gzip (baldr::inflate) decompression of the tile, and bilinear sampling
// of the decoded heights. The first byte picks an extra sample point; the rest is the tile file
// N00/N00E000.hgt.gz, written to a fresh directory under $TMPDIR per input and removed afterwards,
// so nothing carries over between inputs.
//
// The .hgt.lz4 path is deliberately not fuzzed: cache_item_t::unpack (sample.cc) calls
// LZ4F_decompress in a loop without advancing src/dst, so any truncated LZ4 frame (even an empty
// file) spins forever. Every few seconds the fuzzer re-found that one hang, and Mayhem's
// 5-iteration sanity check failed the run.
// The gzip path has the same class of hang: baldr::inflate (compression_utils.cc) re-feeds the
// whole input from the start whenever zlib has consumed it without reaching Z_STREAM_END, so a
// truncated stream decompresses forever. complete_stream() below skips such inputs (a zlib pass
// over the bytes that must reach Z_STREAM_END), so the fuzzer explores the decoder and sampler
// instead of re-finding that one hang.
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "common.h"
#include <zlib.h>
#include <valhalla/midgard/pointll.h>
#include <valhalla/skadi/sample.h>

using valhalla::midgard::PointLL;

namespace {
// True when the gzip/zlib stream in [p, p+n) ends (Z_STREAM_END) within the input, with at most
// max_out bytes of output, i.e. when baldr::inflate is guaranteed to terminate on it.
bool complete_stream(const uint8_t* p, size_t n, size_t max_out) {
  z_stream z{};
  if (inflateInit2(&z, MAX_WBITS + 32) != Z_OK)
    return false;
  static std::vector<unsigned char> out(1 << 16);
  z.next_in = const_cast<Bytef*>(p);
  z.avail_in = static_cast<uInt>(n);
  size_t total = 0;
  int code = Z_OK;
  while (code == Z_OK && total <= max_out) {
    z.next_out = out.data();
    z.avail_out = static_cast<uInt>(out.size());
    code = inflate(&z, Z_NO_FLUSH);
    total += out.size() - z.avail_out;
  }
  inflateEnd(&z);
  return code == Z_STREAM_END && total <= max_out;
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fuzz_common::quiet_logging();
  if (size < 1)
    return -1;
  // A full .hgt tile is 3601*3601 int16 = ~25.9 MB; allow some slack past it.
  if (!complete_stream(data + 1, size - 1, 32u << 20))
    return 0;
  const char* tmp = std::getenv("TMPDIR");
  std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/valhalla-elev-XXXXXX";
  std::vector<char> buf(tmpl.begin(), tmpl.end());
  buf.push_back('\0');
  if (!mkdtemp(buf.data()))
    return 0;
  const std::filesystem::path dir(buf.data());
  std::filesystem::create_directories(dir / "N00");
  const double extra = data[0] / 256.0;
  {
    std::ofstream f(dir / "N00" / "N00E000.hgt.gz", std::ios::binary);
    f.write(reinterpret_cast<const char*>(data + 1), size - 1);
  }
  try {
    valhalla::skadi::sample s(dir.string());
    (void)s.get(PointLL(0.5, 0.5));
    std::vector<PointLL> pts{{0.0001, 0.0001}, {0.25, 0.75}, {0.9999, 0.9999}, {0.5, 0.5001}, {extra, 1.0 - extra}};
    (void)s.get_all(pts);
  } catch (const std::exception&) {
  }
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  return 0;
}
