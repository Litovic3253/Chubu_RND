#include "trackmap.h"

#include <math.h>

static int16_t clamp16(int32_t v) {
  if (v > 32767) return 32767;
  if (v < -32767) return -32767;
  return static_cast<int16_t>(v);
}

static int clampInt(long v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return static_cast<int>(v);
}

void TrackMap::reset() {
  for (int i = 0; i < kBuckets; i++) valid_[i] = false;
  count_ = 0;
  trackId_ = 0;
}

void TrackMap::add(int32_t trackId, int32_t posPermille, int32_t x, int32_t z) {
  if (posPermille < 0 || posPermille > 1000) return;
  if (x == 0 && z == 0) return;
  if (count_ > 0 && trackId != trackId_) reset();
  trackId_ = trackId;

  int i = static_cast<int>(posPermille * kBuckets / 1000);
  if (i >= kBuckets) i = kBuckets - 1;
  if (!valid_[i]) {
    valid_[i] = true;
    count_++;
  }
  x_[i] = clamp16(x);
  z_[i] = clamp16(z);
}

bool TrackMap::project(int32_t x, int32_t z, int w, int h, int& px, int& py) const {
  if (count_ == 0) return false;

  int32_t minX = 32767, maxX = -32767, minZ = 32767, maxZ = -32767;
  for (int i = 0; i < kBuckets; i++) {
    if (!valid_[i]) continue;
    if (x_[i] < minX) minX = x_[i];
    if (x_[i] > maxX) maxX = x_[i];
    if (z_[i] < minZ) minZ = z_[i];
    if (z_[i] > maxZ) maxZ = z_[i];
  }
  float dx = static_cast<float>(maxX - minX);
  float dz = static_cast<float>(maxZ - minZ);

  // Один масштаб по обеим осям, чтобы трасса не сплющивалась.
  float scale = 0;
  if (dx > 0 || dz > 0) {
    float sx = dx > 0 ? (w - 1) / dx : 1e9f;
    float sz = dz > 0 ? (h - 1) / dz : 1e9f;
    scale = sx < sz ? sx : sz;
  }
  float offX = ((w - 1) - dx * scale) / 2;
  float offZ = ((h - 1) - dz * scale) / 2;

  float fx = (static_cast<float>(clamp16(x)) - minX) * scale + offX;
  float fz = (static_cast<float>(clamp16(z)) - minZ) * scale + offZ;
  px = clampInt(lroundf(fx), 0, w - 1);
  py = clampInt(lroundf(fz), 0, h - 1);
  return true;
}

bool TrackMap::point(int i, int w, int h, int& px, int& py) const {
  if (i < 0 || i >= kBuckets || !valid_[i]) return false;
  return project(x_[i], z_[i], w, h, px, py);
}
