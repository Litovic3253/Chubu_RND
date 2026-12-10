#include "dasai.h"

static DasaiPack pack;

bool dasaiBegin(const uint8_t* data, size_t size) { return pack.open(data, size); }
const DasaiPack& dasaiPack() { return pack; }
bool dasaiAvailable(int id) { return pack.has(id); }
uint32_t dasaiLength(int id) { return pack.length(id); }

const uint8_t* dasaiFrame(int id, uint32_t t) { return pack.frame(id, pack.frameAt(id, t)); }

void drawDasai(Gfx& d, int id, uint32_t t) {
  const uint8_t* bits = pack.frame(id, pack.frameAt(id, t));
  if (bits) d.drawBitmap(0, 0, 16, 64, bits);
}
