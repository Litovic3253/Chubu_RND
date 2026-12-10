#include "pages.h"

static uint32_t allPages(int count) { return count >= 32 ? 0xFFFFFFFFu : ((1u << count) - 1); }

static bool enabled(uint32_t mask, int page) { return (mask >> page) & 1; }

uint32_t pagesNormalize(uint32_t mask, int count) {
  uint32_t all = allPages(count);
  uint32_t valid = mask & all;
  return valid ? valid : all;
}

int pagesNearest(int current, uint32_t mask, int count) {
  mask = pagesNormalize(mask, count);
  if (current < 0 || current >= count) current = 0;
  for (int i = 0; i < count; i++) {
    int page = (current + i) % count;
    if (enabled(mask, page)) return page;
  }
  return 0;
}

int pagesNext(int current, uint32_t mask, int count) {
  if (current < 0 || current >= count) current = 0;
  return pagesNearest((current + 1) % count, mask, count);
}

uint32_t pagesUpgrade(uint32_t oldMask, int oldCount, int count) {
  uint32_t old = pagesNormalize(oldMask, oldCount);
  return old == allPages(oldCount) ? allPages(count) : old;
}