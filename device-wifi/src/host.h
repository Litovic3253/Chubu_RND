#pragma once
#include <U8g2lib.h>

#include "face.h"
#include "menu.h"
#include "protocol.h"
#include "screen.h"
#include "trackmap.h"

// Кадр целиком для экрана любого размера. На OLED 128x64 это просто страница; на экранах
// крупнее страница увеличивается (см. gfx.h), а вокруг неё рисуется обвязка: шифт-огни сверху
// и дополнительные данные снизу, на круглом экране — кольцо оборотов по краю.

// Приборка: страница page и обвязка.
void drawDashFrame(U8G2& u, const ScreenGeometry& g, int page, const Telemetry& t, const Extras& x,
                   const TrackMap& map, bool flash, uint32_t now);
// Глазки, надпись и «BAD DATA» — по центру экрана в масштабе страницы.
// invert — глазки негативом (настройка «Анимации»).
void drawFaceFrame(U8G2& u, const ScreenGeometry& g, Face& face, uint32_t now, bool invert = false);
void drawToastFrame(U8G2& u, const ScreenGeometry& g, const char* text);
// Меню настроек (menu.h): строка подсказки и четыре пункта, выбранный — светлой полосой.
void drawMenuFrame(U8G2& u, const ScreenGeometry& g, const SettingsMenu& menu, uint32_t now);
void drawBadDataFrame(U8G2& u, const ScreenGeometry& g, const char* rawLine);