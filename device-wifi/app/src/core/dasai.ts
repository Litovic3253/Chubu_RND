import type { Mode } from './mode'

/**
 * Анимации Kawaichi из прошивки The Mochi (автор — Huy Không): названия и превью (public/dasai, делает
 * tools/make_app_assets.py из симулятора). Порядок совпадает с каталогом firmware/dasai.bin, который
 * делает tools/dasai/make_dasai.py из дампа The Mochi; анимации с чужими персонажами и логотипами не взяты.
 *
 * Других эмоций у глазок нет: номер здесь — номер эмоции для команды #EMO и настроек.
 */

export interface DasaiInfo {
  title: string
  name: string // имя в прошивке The Mochi
}

export const DASAI: DasaiInfo[] = [
  { title: 'Злюка', name: 'angry2' },
  { title: 'Сердитый взгляд', name: 'angry3' },
  { title: 'Пчела', name: 'bee' },
  { title: 'Плач', name: 'cry' },
  { title: 'Слёзы ручьём', name: 'cry2' },
  { title: 'Презрительная усмешка', name: 'cuoi_khinh_bi' },
  { title: 'Головокружение', name: 'chong_mat' },
  // Reserved firmware slots. Never shift IDs used in saved actions and masks.
  { title: '', name: '-' },
  { title: '', name: '-' },
  { title: 'Обычные глазки', name: 'mac_dinh' },
  { title: 'Светофор', name: 'den_giao_thong' },
  { title: 'Дальний свет', name: 'den_pha' },
  { title: 'Чертёнок', name: 'devil' },
  { title: 'Демон', name: 'devil_2' },
  { title: 'Дьявольские глаза', name: 'devil_eyes' },
  { title: 'Отвлёкся', name: 'distracted' },
  { title: 'Яйцо', name: 'egg' },
  { title: 'Гнев', name: 'gian_du' },
  { title: 'Якура', name: 'yakura' },
  { title: 'Красавчик', name: 'hand_some' },
  { title: 'Счастье', name: 'happy_2' },
  { title: 'Чих', name: 'hat_xi' },
  { title: 'Сильный чих', name: 'hat_xi_2' },
  { title: 'Хе-хе', name: 'hehe' },
  { title: 'Конничива', name: 'intro' },
  { title: 'Так держать!', name: 'keep_it_up' },
  { title: 'Дразнилка', name: 'leu_leu' },
  { title: 'Любовь', name: 'love' },
  { title: 'Сердечки', name: 'love2' },
  { title: 'Mochi', name: 'mochi' },
  { title: 'MochiDoo', name: 'mochidoo' },
  { title: 'Музыка', name: 'music' },
  { title: 'Неон', name: 'neon' },
  { title: 'Вспышка', name: 'noname' },
  { title: 'Прищур', name: 'nheo_mat' },
  { title: 'Взгляд вправо', name: 'nhin_ben_phai' },
  { title: 'Взгляд влево', name: 'nhin_ben_trai' },
  { title: 'Взгляд вниз', name: 'nhin_xuong' },
  { title: 'Полиция', name: 'police' },
  { title: 'Пинг-понг', name: 'pong' },
  { title: 'Дождь', name: 'rain' },
  { title: 'Сакура', name: 'sakura' },
  { title: 'Самурай', name: 'samurai' },
  { title: 'Испуг', name: 'scared' },
  { title: 'Сонливость', name: 'sleepy' },
  { title: 'Улыбка', name: 'smile' },
  { title: 'Скорость', name: 'speed' },
  { title: 'Звёзды', name: 'star' },
  { title: 'Водяной пистолет', name: 'sung_nuoc' },
  { title: 'Водяной пистолет 2', name: 'sung_nuoc_2' },
  { title: 'Суши', name: 'sushi' },
  { title: 'Турбо', name: 'turbo' },
  { title: 'Лассо', name: 'thong_long' },
  { title: 'Уменьшение', name: 'thu_nho' },
  { title: 'Вверх-вниз', name: 'up_size_down' },
  { title: 'UwU', name: 'UwU' },
  { title: 'Колёса', name: 'wheels' },
  { title: 'Выхлоп', name: 'xi_khoi' },
  { title: 'Огонь из выхлопа', name: 'xi_lua' },
  { title: 'Скорость 2', name: 'speed2' },
  { title: 'Крик', name: 'yelling' },
  { title: 'Машина', name: 'car' },
  { title: 'Токио — Осака', name: 'intro_3' },
  { title: 'Скорость 3', name: 'speed3' },
]

/** Номер эмоции первой анимации Kawaichi (#EMO, настройки, ответ #DASAI?). */
export const DASAI_FIRST = 0

/** Файл превью анимации Kawaichi i (относительно страницы). */
export function dasaiImage(i: number): string {
  if (!DASAI[i]?.title) return ''
  return `./dasai/${String(i).padStart(2, '0')}-${DASAI[i].name}.gif`
}

/** Эмоция по номеру из прошивки (все они — анимации Kawaichi). */
export interface AnyEmotion {
  title: string
  image: string // путь к превью относительно страницы
}

export const ALL_EMOTIONS: AnyEmotion[] = DASAI.map((d, i) => ({ title: d.title, image: dasaiImage(i) }))

export function matchesEmotion(index: number, query: string): boolean {
  if (!DASAI[index]?.title) return false
  const normalize = (text: string) => text.trim().toLowerCase().replace(/ё/g, 'е')
  const term = normalize(query)
  return /^\d+$/.test(term) ? index + 1 === Number(term) : normalize(DASAI[index].title).includes(term)
}

// --- Какие анимации пользователь отметил для записи на плату (запоминается в окне, у каждой прошивки своё) ---

/** «Обычные глазки» — идут в покое между эмоциями (kIdleEmotion в прошивке), на плату пишутся всегда. */
export const IDLE_DASAI = 9
const SELECTION_KEYS: Record<Mode, string> = { simhub: 'pauluk-chubu-simhub-emotions', dasai: 'pauluk-chubu-dasai' }
export const ALL_DASAI_IDS = DASAI.flatMap((clip, i) => clip.title ? [i] : [])

/** Выбор всегда с «Обычными глазками», без повторов, по порядку. */
export function withIdle(ids: number[]): number[] {
  return [...new Set([...ids.filter(id => ALL_DASAI_IDS.includes(id)), IDLE_DASAI])].sort((a, b) => a - b)
}

/** Повреждённый или чужой выбор — все анимации. */
export function parseDasaiSelection(text: string | null): number[] {
  try {
    const raw: unknown = JSON.parse(text ?? '')
    const ids = (raw as { ids?: unknown })?.ids
    if (!Array.isArray(ids) || !ids.every((i) => Number.isInteger(i) && i >= 0 && i < DASAI.length)) return ALL_DASAI_IDS
    return withIdle(ids as number[])
  } catch {
    return ALL_DASAI_IDS
  }
}

export function loadDasaiSelection(mode: Mode): number[] {
  try {
    return parseDasaiSelection(localStorage.getItem(SELECTION_KEYS[mode]))
  } catch {
    return ALL_DASAI_IDS
  }
}

export function saveDasaiSelection(mode: Mode, ids: number[]): void {
  try {
    localStorage.setItem(SELECTION_KEYS[mode], JSON.stringify({ ids: withIdle(ids) }))
  } catch {
    // не смогли запомнить — не повод ронять программу
  }
}
