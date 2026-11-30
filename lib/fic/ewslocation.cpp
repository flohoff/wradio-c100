#include "fic/ewslocation.h"

#include <iomanip>
#include <sstream>

namespace ews {

static int hexValue(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

bool boundingBox(const std::string &code, BoundingBox &box) {
  const size_t colon = code.find(':');
  if (code.empty() || code[0] != 'Z' || colon == std::string::npos ||
      colon < 2 || colon > 3)
    return false;

  int zone = 0;
  for (size_t i = 1; i < colon; i++) {
    if (code[i] < '0' || code[i] > '9')
      return false;
    zone = zone * 10 + code[i] - '0';
  }

  const std::string digits = code.substr(colon + 1);
  if (zone > 41 || digits.empty() || digits.size() > 6)
    return false;
  for (char c : digits) {
    if (hexValue(c) < 0)
      return false;
  }

  // North west corner and size in degrees
  double north, west, height, width;
  size_t next = 0;

  if (zone == 0 || zone == 41) {
    const bool isNorth = zone == 0;
    const int first = hexValue(digits[next++]);
    if (first == 0) {
      if (digits.size() != 1)
        return false;
      box = isNorth ? BoundingBox{72, -180, 90, 180}
                    : BoundingBox{-90, -180, -72, 180};
      return true;
    }
    // Digits 11..15 are the cap around the pole, 1..10 the ring outside
    const bool isCap = first > 10;
    height = 9;
    width = isCap ? 72 : 36;
    west = (isCap ? first - 11 : first - 1) * width;
    if (isNorth)
      north = isCap ? 90 : 81;
    else
      north = isCap ? -81 : -72;
  } else {
    height = width = 36;
    north = 72 - (zone - 1) / 10 * 36;
    west = (zone - 1) % 10 * 36;
  }

  // Each digit selects a cell of a 4x4 grid
  for (; next < digits.size(); next++) {
    const int digit = hexValue(digits[next]);
    height /= 4;
    width /= 4;
    north -= (digit >> 2) * height;
    west += (digit & 3) * width;
  }

  double east = west + width;
  if (west >= 180)
    west -= 360;
  if (east > 180)
    east -= 360;

  box = BoundingBox{north - height, west, north, east};
  return true;
}

std::string toString(const BoundingBox &box) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(6) << "lat " << box.south << " to "
    << box.north << ", lon " << box.west << " to " << box.east;
  return s.str();
}

} // namespace ews
