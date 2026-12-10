#include <unity.h>
#include <string.h>

#include <vector>

#include "dasaipack.h"

void setUp() {}
void tearDown() {}

// --- Сборка набора, как это делает программа (app/src/core/dasaipack.ts) ---

typedef std::vector<uint8_t> Bytes;

static void put16(Bytes& b, uint32_t v) { b.push_back(v & 0xFF); b.push_back((v >> 8) & 0xFF); }
static void put32(Bytes& b, uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }

// Кадр «как есть»: 8 серий по 128 байт подряд (порядок столбцов).
static void rawFrame(Bytes& b, const uint8_t* columns) {
  b.push_back(1);
  for (int i = 0; i < 8; i++) {
    b.push_back(0xFF);
    b.insert(b.end(), columns + i * 128, columns + i * 128 + 128);
  }
}

// Кадр XOR с прошлым: меняется один байт (номер k в порядке столбцов) на value.
static void deltaFrame(Bytes& b, int k, uint8_t value) {
  b.push_back(0);
  int left = k;
  while (left > 0) { int n = left > 64 ? 64 : left; b.push_back(n - 1); left -= n; }
  b.push_back(0x80);  // один байт как есть
  b.push_back(value);
  left = 1024 - k - 1;
  while (left > 0) { int n = left > 64 ? 64 : left; b.push_back(n - 1); left -= n; }
}

// sound — номер в таблице звуков или 0xFF; repeats — сколько раз подряд.
struct Clip {
  uint8_t id;
  std::vector<uint16_t> ms;
  Bytes frames;
  uint8_t sound;
  uint8_t repeats;
  Clip(uint8_t i, std::vector<uint16_t> m, Bytes f, uint8_t s = 0xFF, uint8_t r = 0) : id(i), ms(m), frames(f), sound(s), repeats(r) {}
};
struct Sound { uint8_t kind; Bytes data; };

static Bytes pack(const std::vector<Clip>& clips, const std::vector<Sound>& sounds = {}) {
  Bytes table, soundTable, body;
  uint32_t head = 16 + 8 * clips.size() + 12 * sounds.size();
  for (const Clip& c : clips) {
    table.push_back(c.id);
    table.push_back(static_cast<uint8_t>(c.ms.size()));
    table.push_back(c.sound);
    table.push_back(c.repeats);
    put32(table, head + body.size());
    for (uint16_t ms : c.ms) put16(body, ms);
    body.insert(body.end(), c.frames.begin(), c.frames.end());
  }
  for (const Sound& s : sounds) {
    soundTable.push_back(s.kind);
    soundTable.insert(soundTable.end(), 3, 0);
    put32(soundTable, head + body.size());
    put32(soundTable, s.data.size());
    body.insert(body.end(), s.data.begin(), s.data.end());
  }
  Bytes rest = table;
  rest.insert(rest.end(), soundTable.begin(), soundTable.end());
  rest.insert(rest.end(), body.begin(), body.end());
  Bytes out = {'D', 'S', 'A', 'I', 2, kDasaiSlots, static_cast<uint8_t>(clips.size()), static_cast<uint8_t>(sounds.size())};
  put32(out, 16 + rest.size());
  put32(out, dasaiCrc32(rest.data(), rest.size()));
  out.insert(out.end(), rest.begin(), rest.end());
  return out;
}

static void fixCrc(Bytes& b) {
  uint32_t crc = dasaiCrc32(b.data() + 16, b.size() - 16);
  for (int i = 0; i < 4; i++) b[12 + i] = (crc >> (8 * i)) & 0xFF;
}

static uint8_t columns[1024];

// Набор: анимация 3 из двух кадров (100 и 250 мс), анимация 10 из одного (80 мс).
static Bytes sample() {
  for (int k = 0; k < 1024; k++) columns[k] = static_cast<uint8_t>(k * 7 + 1);
  Clip a{3, {100, 250}, {}};
  rawFrame(a.frames, columns);
  deltaFrame(a.frames, 64 * 5 + 2, 0xF0);  // столбец 5, строка 2
  Clip b{10, {80}, {}};
  rawFrame(b.frames, columns);
  return pack({a, b});
}

// Точка (x, y) кадра, распакованного в строки по 16 байт.
static uint8_t rowByte(const uint8_t* f, int col, int row) { return f[row * 16 + col]; }

void test_crc_is_zlib_crc32() {
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, dasaiCrc32(reinterpret_cast<const uint8_t*>("123456789"), 9));
}

void test_opens_pack_and_lists_its_animations() {
  Bytes b = sample();
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size() + 100));  // раздел больше набора — это нормально
  TEST_ASSERT_EQUAL_UINT8(2, p.count());
  TEST_ASSERT_EQUAL_INT(3, p.idAt(0));
  TEST_ASSERT_EQUAL_INT(10, p.idAt(1));
  TEST_ASSERT_TRUE(p.has(3));
  TEST_ASSERT_TRUE(p.has(10));
  TEST_ASSERT_FALSE(p.has(4));
  TEST_ASSERT_EQUAL_UINT32(350, p.length(3));
  TEST_ASSERT_EQUAL_UINT32(80, p.length(10));
  TEST_ASSERT_EQUAL_UINT32(0, p.length(4));  // нет на плате — длина 0
}

void test_frame_at_time() {
  Bytes b = sample();
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size()));
  TEST_ASSERT_EQUAL_INT(0, p.frameAt(3, 0));
  TEST_ASSERT_EQUAL_INT(0, p.frameAt(3, 99));
  TEST_ASSERT_EQUAL_INT(1, p.frameAt(3, 100));
  TEST_ASSERT_EQUAL_INT(1, p.frameAt(3, 10000));  // после конца — последний кадр
  TEST_ASSERT_EQUAL_INT(-1, p.frameAt(4, 0));
}

void test_unpacks_raw_and_delta_frames_in_any_order() {
  Bytes b = sample();
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size()));
  const uint8_t* f = p.frame(3, 0);
  TEST_ASSERT_NOT_NULL(f);
  for (int k = 0; k < 1024; k++) TEST_ASSERT_EQUAL_HEX8(columns[k], rowByte(f, k / 64, k % 64));
  f = p.frame(3, 1);
  TEST_ASSERT_EQUAL_HEX8(columns[64 * 5 + 2] ^ 0xF0, rowByte(f, 5, 2));
  TEST_ASSERT_EQUAL_HEX8(columns[64 * 5 + 3], rowByte(f, 5, 3));
  // другая анимация, затем назад к первому кадру — распаковка с начала
  f = p.frame(10, 0);
  TEST_ASSERT_EQUAL_HEX8(columns[64 * 5 + 2], rowByte(f, 5, 2));
  f = p.frame(3, 1);
  TEST_ASSERT_EQUAL_HEX8(columns[64 * 5 + 2] ^ 0xF0, rowByte(f, 5, 2));
  f = p.frame(3, 0);
  TEST_ASSERT_EQUAL_HEX8(columns[64 * 5 + 2], rowByte(f, 5, 2));
  TEST_ASSERT_NULL(p.frame(3, 2));
  TEST_ASSERT_NULL(p.frame(4, 0));
}

void test_empty_pack_is_valid() {
  Bytes b = pack({});
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size()));
  TEST_ASSERT_EQUAL_UINT8(0, p.count());
}

void test_rejects_broken_packs() {
  DasaiPack p;
  TEST_ASSERT_FALSE(p.open(nullptr, 0));
  Bytes erased(4096, 0xFF);  // чистый раздел флеша
  TEST_ASSERT_FALSE(p.open(erased.data(), erased.size()));

  Bytes b = sample();
  TEST_ASSERT_FALSE(p.open(b.data(), b.size() - 1));  // набор записан не до конца

  Bytes bad = b;
  bad[bad.size() - 1] ^= 1;  // испорчен байт — CRC не сходится
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));

  bad = b;
  bad[5] = kDasaiSlots + 1;  // каталог другой прошивки
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));

  bad = b;
  bad[4] = 1;  // прежняя версия (без звуков) — набор нужно записать заново
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));

  bad = b;
  bad[16] = 10;  // номера не по возрастанию (10, 10)
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));

  bad = b;
  bad[16 + 8] = kDasaiSlots;  // номер за пределами каталога
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));

  bad = b;
  bad[16 + 8 + 4] = 0xFF;  // начало анимации за концом набора
  bad[16 + 8 + 5] = 0xFF;
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));
  TEST_ASSERT_EQUAL_UINT8(0, p.count());  // после отказа набор пуст
  TEST_ASSERT_FALSE(p.has(3));
}

void test_frame_running_past_the_end_is_not_drawn() {
  // CRC верный, но серия кадра обрывается: распаковка не читает за набором и кадр не отдаёт.
  Clip a{0, {80}, {1, 0xFF, 1, 2, 3}};
  Bytes b = pack({a});
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size()));
  TEST_ASSERT_NULL(p.frame(0, 0));
}

// Звуки: PCM у двух анимаций общий, у третьей — мелодия, у четвёртой звука нет.
static Bytes withSounds() {
  Clip a{1, {80}, {1, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F}, 0, 4};
  Clip b = a, c = a, d = a;
  b.id = 2; b.repeats = 1;
  c.id = 5; c.sound = 1; c.repeats = 1;
  d.id = 7; d.sound = 0xFF; d.repeats = 0;
  Sound pcm{DASAI_SOUND_PCM, {128, 200, 50, 128}};
  Sound tune{DASAI_SOUND_MELODY, {'C', '5', ' ', '9', '0', ' ', '0'}};
  return pack({a, b, c, d}, {pcm, tune});
}

void test_sounds_of_animations() {
  Bytes b = withSounds();
  DasaiPack p;
  TEST_ASSERT_TRUE(p.open(b.data(), b.size()));
  DasaiSound s1 = p.sound(1), s2 = p.sound(2), s5 = p.sound(5), s7 = p.sound(7), none = p.sound(3);
  TEST_ASSERT_EQUAL_UINT8(DASAI_SOUND_PCM, s1.kind);
  TEST_ASSERT_EQUAL_UINT8(4, s1.repeats);
  TEST_ASSERT_EQUAL_UINT32(4, s1.size);
  TEST_ASSERT_EQUAL_UINT8(200, s1.data[1]);
  TEST_ASSERT_TRUE(s1.data == s2.data);  // один звук на две анимации
  TEST_ASSERT_EQUAL_UINT8(1, s2.repeats);
  TEST_ASSERT_EQUAL_UINT8(DASAI_SOUND_MELODY, s5.kind);
  TEST_ASSERT_EQUAL_MEMORY("C5 90 0", s5.data, 7);
  TEST_ASSERT_EQUAL_UINT8(DASAI_SOUND_NONE, s7.kind);
  TEST_ASSERT_EQUAL_UINT8(DASAI_SOUND_NONE, none.kind);  // нет такой анимации
  TEST_ASSERT_NOT_NULL(p.frame(5, 0));  // таблица звуков не мешает кадрам
}

void test_rejects_broken_sounds() {
  DasaiPack p;
  Bytes good = withSounds();
  Bytes bad = good;
  bad[16 + 2] = 2;  // звука с таким номером нет
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));
  bad = good;
  bad[16 + 3] = 0;  // звук есть, а играет ноль раз
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));
  bad = good;
  bad[16 + 4 * 8] = 9;  // неизвестный вид звука
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));
  bad = good;
  bad[16 + 4 * 8 + 8] = 0xFF;  // длина звука за концом набора
  bad[16 + 4 * 8 + 9] = 0xFF;
  fixCrc(bad);
  TEST_ASSERT_FALSE(p.open(bad.data(), bad.size()));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_sounds_of_animations);
  RUN_TEST(test_rejects_broken_sounds);
  RUN_TEST(test_crc_is_zlib_crc32);
  RUN_TEST(test_opens_pack_and_lists_its_animations);
  RUN_TEST(test_frame_at_time);
  RUN_TEST(test_unpacks_raw_and_delta_frames_in_any_order);
  RUN_TEST(test_empty_pack_is_valid);
  RUN_TEST(test_rejects_broken_packs);
  RUN_TEST(test_frame_running_past_the_end_is_not_drawn);
  return UNITY_END();
}
