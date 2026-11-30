#include "fic/ewslocation.h"
#include "testutil.h"

static bool isBox(const std::string &code, double south, double west,
                  double north, double east) {
  ews::BoundingBox b;
  return ews::boundingBox(code, b) && b.south == south && b.west == west &&
         b.north == north && b.east == east;
}

static bool contains(const std::string &code, double lat, double lon) {
  ews::BoundingBox b;
  return ews::boundingBox(code, b) && lat >= b.south && lat <= b.north &&
         lon >= b.west && lon <= b.east && b.north - b.south < 0.01;
}

int main() {
  // Zones of ETSI TS 104 089 annex F
  CHECK(isBox("Z1:0", 63, 0, 72, 9));
  CHECK(isBox("Z10:F", 36, -9, 45, 0));
  CHECK(isBox("Z11:0", 27, 0, 36, 9));
  CHECK(isBox("Z40:F", -72, -9, -63, 0));
  CHECK(isBox("Z6:0", 63, -180, 72, -171));

  // Examples of annex C and F
  CHECK(isBox("Z10:B6", 49.5, -4.5, 51.75, -2.25));
  CHECK(contains("Z10:B736BB", 51.5187412, -0.1434571));
  CHECK(contains("Z0:152FF1", 78.222609, 15.651605));

  // Polar zones
  CHECK(isBox("Z0:0", 72, -180, 90, 180));
  CHECK(isBox("Z41:0", -90, -180, -72, 180));
  CHECK(isBox("Z0:1", 72, 0, 81, 36));
  CHECK(isBox("Z0:B", 81, 0, 90, 72));
  CHECK(isBox("Z41:A", -81, -36, -72, 0));
  CHECK(isBox("Z41:F", -90, -72, -81, 0));
  CHECK(isBox("Z0:D", 81, 144, 90, -144));

  ews::BoundingBox b;
  for (const char *code :
       {"", "Z1", "Z1:", "1:0", "Z:0", "Z42:0", "Z1:G", "Z1:1234567", "Z0:01"})
    CHECK(!ews::boundingBox(code, b));

  CHECK(ews::boundingBox("Z10:B6", b));
  CHECK(ews::toString(b) ==
        "lat 49.500000 to 51.750000, lon -4.500000 to -2.250000");

  return testResult();
}
