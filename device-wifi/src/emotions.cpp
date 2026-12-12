#include "emotions.h"

#include "dasai.h"

const uint8_t kEmotionCount = kDasaiSlots;

bool emotionAvailable(int emotion) { return !retiredEmotion(emotion) && dasaiAvailable(emotion); }

uint16_t emotionLength(int emotion) { return static_cast<uint16_t>(dasaiLength(emotion)); }

void drawEmotion(Gfx& d, int emotion, uint32_t t) {
  if (!emotionAvailable(emotion)) return;
  d.ink(INK_ACCENT);
  drawDasai(d, emotion, t);
  d.setDrawColor(1);
  d.inkAuto();
}
