#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <string.h>

#include "melody.h"

static const uint8_t kLedcChannel = 2;
static const int kSampleRate = 22050;
static const int kChunkFrames = 128;

static SoundConfig sound = defaultSound();
static int8_t buzzerPin = kPinNone;
static bool buzzerOn = false;
static bool i2sOn = false;
static Note notes[kMaxNotes];
static MelodyPlayer player;
static uint16_t sounding = 0;  // частота, которая звучит сейчас
static uint32_t phase = 0;     // фаза прямоугольной волны I2S, в отсчётах * 65536

// Звук анимации (PCM 8 кГц) на I2S: отсчёт вывода n берёт отсчёт источника n * 8000 / 22050.
static const uint8_t* pcm = nullptr;
static uint32_t pcmSize = 0;
static uint8_t pcmRepeats = 0;
static uint32_t pcmOut = 0;           // сколько отсчётов вывода уже подготовлено в этом повторе
static int16_t pcmFrames[kChunkFrames * 2];
static size_t pcmPending = 0;         // сколько байт pcmFrames ещё не ушло в очередь I2S
static const size_t kClipMelodyMax = 400;
static char clipMelody[kClipMelodyMax + 1];

static void stopOutputs() {
  pcm = nullptr;
  if (buzzerOn) {
    ledcWrite(kLedcChannel, 0);
    ledcDetachPin(buzzerPin);
    buzzerOn = false;
  }
  if (i2sOn) {
    i2s_driver_uninstall(I2S_NUM_0);
    i2sOn = false;
  }
}

uint16_t audioFrequency() { return sounding; }

void audioBegin(const DeviceConfig& board, const SoundConfig& s) {
  stopOutputs();
  sound = s;
  buzzerPin = board.buzzer;
  sounding = 0;
  if (sound.out == SOUND_BUZZER && buzzerPin != kPinNone) {
    ledcSetup(kLedcChannel, 1000, 10);
    ledcAttachPin(buzzerPin, kLedcChannel);
    ledcWrite(kLedcChannel, 0);
    buzzerOn = true;
  } else if (sound.out == SOUND_I2S) {
    i2s_config_t config{};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    config.sample_rate = kSampleRate;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.dma_buf_count = 4;
    config.dma_buf_len = kChunkFrames;
    config.tx_desc_auto_clear = true;  // нечего играть — усилитель получает тишину
    i2s_pin_config_t pins{};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = sound.bck;
    pins.ws_io_num = sound.lrck;
    pins.data_out_num = sound.din;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    i2sOn = i2s_driver_install(I2S_NUM_0, &config, 0, nullptr) == ESP_OK && i2s_set_pin(I2S_NUM_0, &pins) == ESP_OK;
  }
}

bool audioPlay(const char* melody) {
  int n = parseMelody(melody, notes, kMaxNotes);
  if (n < 0) return false;
  player.start(notes, n, millis());
  return true;
}

void audioStop() {
  player.stop();
  pcm = nullptr;
}

bool audioPlayClip(const DasaiSound& clip) {
  if (clip.kind == DASAI_SOUND_MELODY) {
    size_t n = clip.size < kClipMelodyMax ? clip.size : kClipMelodyMax;
    memcpy(clipMelody, clip.data, n);
    clipMelody[n] = '\0';
    pcm = nullptr;
    return audioPlay(clipMelody);
  }
  if (clip.kind != DASAI_SOUND_PCM || !i2sOn || clip.size == 0) return false;
  player.stop();
  pcm = clip.data;
  pcmSize = clip.size;
  pcmRepeats = clip.repeats ? clip.repeats : 1;
  pcmOut = 0;
  pcmPending = 0;
  return true;
}

// Подкладывает в очередь I2S следующие отсчёты звука анимации, не дожидаясь места.
static void feedPcm() {
  const int32_t gain = sound.volume * 25;  // 128 * 250 — почти полная шкала 16 бит
  for (int round = 0; round < 4 && pcm; round++) {
    if (pcmPending == 0) {
      for (int i = 0; i < kChunkFrames; i++) {
        uint32_t src = static_cast<uint32_t>(static_cast<uint64_t>(pcmOut) * kDasaiPcmRate / kSampleRate);
        if (src >= pcmSize && pcmRepeats > 1) {
          pcmRepeats--;
          pcmOut = 0;
          src = 0;
        }
        int16_t v = 0;
        if (src < pcmSize) {
          v = static_cast<int16_t>((static_cast<int32_t>(pcm[src]) - 128) * gain);
          pcmOut++;
        }
        pcmFrames[2 * i] = pcmFrames[2 * i + 1] = v;
      }
      pcmPending = sizeof pcmFrames;
    }
    size_t written = 0;
    const uint8_t* from = reinterpret_cast<const uint8_t*>(pcmFrames) + (sizeof pcmFrames - pcmPending);
    i2s_write(I2S_NUM_0, from, pcmPending, &written, 0);
    pcmPending -= written;
    if (pcmPending) break;  // очередь полна — допишем на следующем проходе
    uint32_t src = static_cast<uint32_t>(static_cast<uint64_t>(pcmOut) * kDasaiPcmRate / kSampleRate);
    if (src >= pcmSize && pcmRepeats <= 1) pcm = nullptr;  // всё ушло
  }
}

// Пищалка: частота — нотой, громкость — скважностью ШИМ.
static void driveBuzzer(uint16_t freq) {
  if (freq == sounding) return;
  sounding = freq;
  if (freq) {
    ledcWriteTone(kLedcChannel, freq);
    ledcWrite(kLedcChannel, buzzerDuty(sound.volume));
  } else {
    ledcWrite(kLedcChannel, 0);
  }
}

// Усилитель I2S: подкладываем прямоугольную волну, пока в очереди есть место (без ожидания).
static void feedI2s(uint16_t freq) {
  static int16_t frames[kChunkFrames * 2];
  const int16_t amplitude = static_cast<int16_t>(sound.volume * 1500);
  for (int round = 0; round < 2; round++) {
    for (int i = 0; i < kChunkFrames; i++) {
      int16_t v = 0;
      if (freq) {
        phase += static_cast<uint32_t>(freq) * 65536u / kSampleRate;
        v = (phase & 0x8000u) ? amplitude : static_cast<int16_t>(-amplitude);
      }
      frames[2 * i] = frames[2 * i + 1] = v;
    }
    size_t written = 0;
    i2s_write(I2S_NUM_0, frames, sizeof frames, &written, 0);
    if (written < sizeof frames) break;  // очередь полна — продолжим на следующем проходе
  }
}

void audioUpdate(uint32_t nowMs) {
  if (pcm && i2sOn) {
    feedPcm();
    return;
  }
  uint16_t freq = player.playing() ? player.update(nowMs) : 0;
  if (buzzerOn) driveBuzzer(freq);
  else if (i2sOn && (freq || player.playing() || sounding)) {
    sounding = freq;
    feedI2s(freq);
  }
}