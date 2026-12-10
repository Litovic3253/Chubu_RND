#pragma once
#include <stdint.h>

// Карта трассы, которую устройство рисует само: запоминает координаты машины
// по мере прохождения круга. После одного полного круга контур замкнут.
class TrackMap {
 public:
  static const int kBuckets = 120;  // точек на круг

  TrackMap() { reset(); }
  void reset();
  // trackId — любое число, разное для разных трасс: при его смене карта начинается заново.
  // posPermille — позиция на круге 0..1000; x, z — мировые координаты в метрах.
  // Отсчёты вне круга и с координатами (0, 0) игнорируются.
  void add(int32_t trackId, int32_t posPermille, int32_t x, int32_t z);
  int count() const { return count_; }

  // Переводит мировые координаты в пиксели области w×h с сохранением пропорций.
  // Точка за пределами записанного контура прижимается к краю. false — карта пуста.
  bool project(int32_t x, int32_t z, int w, int h, int& px, int& py) const;
  // Экранные координаты записанной точки i. false — точки нет.
  bool point(int i, int w, int h, int& px, int& py) const;

 private:
  int16_t x_[kBuckets];
  int16_t z_[kBuckets];
  bool valid_[kBuckets];
  int count_;
  int32_t trackId_;
};
