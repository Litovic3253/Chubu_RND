/**
 * Приборные панели прошивки SimHub OLED: названия, превью и маска выбора.
 * Порядок совпадает с порядком страниц в прошивке (src/screens.cpp): бит i маски — панель i.
 * Панелей 32, поэтому маска занимает все 32 бита и считается без знака.
 */
export interface PanelInfo {
  title: string
  hint: string
  image: string // файл превью в public/panels
  source?: string // панель SimHub (папка DashTemplates), с которой сделана эта
}

export const PANELS: PanelInfo[] = [
  { title: 'SimpleDash', hint: 'Передача, скорость, три времени', image: '00-simple.png', source: 'SimHub - SimpleDash' },
  { title: 'Вождение', hint: 'Крупная передача, скорость, обороты', image: '01-drive.png' },
  { title: 'Круги', hint: 'Времена, дельта, позиция', image: '02-laps.png' },
  { title: 'Стрелочный тахометр', hint: 'Полукруглая шкала со стрелкой', image: '03-analog.png' },
  { title: 'Гоночный руль', hint: 'Шифт-индикаторы и полоса дельты', image: '04-wheel.png' },
  { title: 'Карта трассы', hint: 'Контур трассы и положение машины', image: '05-map.png', source: 'SimHub - Global map' },
  { title: 'Круглый тахометр', hint: 'Дуга оборотов, передача в центре', image: '06-round.png', source: 'MYTEC' },
  { title: 'Шины', hint: 'Температура, давление, износ', image: '07-tyres.png', source: 'SimHub - Wheels Infos' },
  { title: 'Передача и глазки', hint: 'На отсечке глаза превращаются в кресты', image: '08-eyes.png' },
  { title: 'Civic Type R', hint: 'Приборка в духе EK9', image: '09-civic.png' },
  { title: 'Картинки по оборотам', hint: '17 кадров от холостых до отсечки', image: '10-frames.png' },
  { title: 'AIM GS-DASH', hint: 'ЖК-панель: скорость, обороты, отрыв, время круга', image: '11-aim-gs.png', source: 'AIM GS-DASH' },
  { title: 'AIM MXS', hint: 'Передача в рамке, вода и масло, прошлый круг', image: '12-aim-mxs.png', source: 'AIM MXS' },
  { title: 'Audi Concept', hint: 'Два круглых прибора: тахометр и спидометр', image: '13-audi.png', source: 'AudiConcept' },
  { title: 'ConceptDash', hint: 'Кольцо оборотов, отрыв, температуры шин', image: '14-concept.png', source: 'ConceptDash_v4' },
  { title: 'ControlCenter', hint: 'Отрыв, передача, скорость, топливо', image: '15-control.png', source: 'ControlCenter' },
  { title: 'Ferrari 599XX', hint: 'Сетка окон: вода, масло, круг, расход', image: '16-ferrari.png', source: 'Ferrari-599xx' },
  { title: 'GaugeLand', hint: 'Три прибора внахлёст: обороты, скорость, топливо', image: '17-gaugeland.png', source: 'GaugeLand' },
  { title: 'MYTEC C127', hint: 'Изогнутая шкала оборотов, время и скорость', image: '18-mytec-c127.png', source: 'MYTEC C127' },
  { title: 'MYTEC D153', hint: 'Сегментная шкала, температура двигателя', image: '19-mytec-d153.png', source: 'MYTEC D153' },
  { title: 'MobileDash', hint: 'Шифт-огни, педали, запас топлива', image: '20-mobile.png', source: 'MobileDash' },
  { title: 'Соперники рядом', hint: 'Кто впереди и позади на трассе, с отрывами', image: '21-relative.png', source: 'MobileDashWithRelativeTimings' },
  { title: 'Перегрузки', hint: 'Круг перегрузок: разгон, торможение, повороты', image: '22-accel.png', source: 'SimHub - Accelerometer' },
  { title: 'BOSCH DDU8', hint: 'Шифт-сегменты, шины, прошлый круг', image: '23-bosch.png', source: 'SimHub - BOSCH DDU8' },
  { title: 'Ford GT', hint: 'Шкала оборотов дугой, топливо, TC и ABS', image: '24-fordgt.png', source: 'SimHub - FordGT' },
  { title: 'Топливо', hint: 'Остаток, на сколько кругов и минут, расход', image: '25-fuel.png', source: 'SimHub - Fuel Box' },
  { title: 'HUD', hint: 'Вода, масло, отрыв, остаток сессии, огни', image: '26-hud.png', source: 'SimHub - Hud 1' },
  { title: 'Таблица гонки', hint: 'Позиции и отрывы машин вокруг вас', image: '27-board.png', source: 'SimHub - Leaderboard' },
  { title: 'Мини-таблица', hint: 'Крупно: машина впереди, вы, машина позади', image: '28-mini-board.png', source: 'SimHub - Mini Leaderboard' },
  { title: 'Секторы', hint: 'Время сектора и разница с лучшим', image: '29-sectors.png', source: 'SimHub - Sector Box' },
  { title: 'Грузовик', hint: 'Только ETS2 и ATS: лимит скорости, путь, отдых', image: '30-truck.png', source: 'SimHub - Truck Route Advisor' },
  { title: 'Компьютер', hint: 'Процессор, видеокарта, память, FPS (плагин System Info)', image: '31-system.png', source: 'System Info' },
]

/** Сколько панелей было в программе и прошивке до появления панелей SimHub. */
export const LEGACY_PANELS = 11

/** Маска «все count панелей»; битовые операции JS знаковые, поэтому считаем арифметикой. */
const allOf = (count: number) => (count >= 32 ? 0xffffffff : 2 ** Math.max(0, count) - 1)

export const ALL_MASK = allOf(PANELS.length)

/** Номера панелей (с нуля) → маска. Несуществующие номера игнорируются. */
export function maskOf(selected: Iterable<number>): number {
  let mask = 0
  for (const i of selected) if (Number.isInteger(i) && i >= 0 && i < PANELS.length) mask |= 1 << i
  return mask >>> 0
}

/** Маска → номера включённых панелей по возрастанию. */
export function selectedOf(mask: number): number[] {
  return PANELS.map((_, i) => i).filter((i) => (mask >>> i) & 1)
}

/** Маска для платы, в прошивке которой boardPanels панелей: остальные биты ей неизвестны. */
export function maskForBoard(mask: number, boardPanels: number): number {
  return ((mask & allOf(boardPanels)) >>> 0)
}

/** Выбор, сделанный, когда панелей было oldCount: «все» остаётся «всеми», остальное не меняется. */
export function upgradeMask(mask: number, oldCount: number): number {
  if (oldCount >= PANELS.length) return (mask & ALL_MASK) >>> 0
  const old = maskForBoard(mask, oldCount)
  return old === allOf(oldCount) ? ALL_MASK : old
}