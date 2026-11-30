#ifndef EWSLOCATION_H
#define EWSLOCATION_H

#include <string>

namespace ews {

// WGS84 degrees, west > east if crossing the antimeridian
struct BoundingBox {
  double south;
  double west;
  double north;
  double east;
};

// Location code like "Z10:B6" (ETSI TS 104 089 annex F), false if invalid
bool boundingBox(const std::string &code, BoundingBox &box);

std::string toString(const BoundingBox &box);

} // namespace ews

#endif // EWSLOCATION_H
