// Fuzzes the request date_time string handling in baldr::DateTime (src/baldr/datetime.cc and the
// vendored date/tz parsing): ISO validation, parsing, day-of-week masks, epoch conversion and
// duration/offset computation. The first byte picks a time zone from the built-in tz database.
#include <cstdint>
#include <exception>
#include <string>

#include <valhalla/baldr/datetime.h>

using namespace valhalla::baldr;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < 1)
    return -1;
  const auto& tzdb = DateTime::get_tz_db();
  const date::time_zone* tz = tzdb.from_index(1 + data[0] % 200);
  std::string s(reinterpret_cast<const char*>(data + 1), size - 1);
  try {
    (void)DateTime::is_iso_valid(s);
    (void)DateTime::get_formatted_date(s, true);
    (void)DateTime::day_of_week_mask(s);
    if (tz && DateTime::is_iso_valid(s)) {
      (void)DateTime::seconds_since_epoch(s, tz);
      (void)DateTime::get_duration(s, 3600, tz);
      (void)DateTime::offset_date(s, 1 + data[0] % 200, 2, 1800.f);
      (void)DateTime::day_of_week(s);
      (void)DateTime::seconds_from_midnight(s);
    }
  } catch (const std::exception&) {
  }
  return 0;
}
