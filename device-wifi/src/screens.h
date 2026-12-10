#pragma once
#include "gfx.h"

#include "protocol.h"
#include "trackmap.h"

// invert — инвертировать весь кадр (фаза мигания на шифт-пойнте).

// Раскладка как у SimHub SimpleDash: полоска оборотов слева, передача и скорость, справа три времени.
void drawSimple(Gfx& d, const Telemetry& t, bool invert);
// Крупная передача по центру, скорость и обороты по бокам, полоска оборотов внизу.
void drawDrive(Gfx& d, const Telemetry& t, bool invert);
// Времена кругов, дельта, номер круга и позиция.
void drawLaps(Gfx& d, const Telemetry& t);
// «Старый» стиль: стрелочный тахометр полукругом, справа передача и скорость.
void drawAnalog(Gfx& d, const Telemetry& t, bool invert);
// «Новый» стиль, как на гоночном руле: сверху полоса дельты, крупная скорость,
// передача в залитой плашке, внизу ряд шифт-индикаторов.
void drawWheel(Gfx& d, const Telemetry& t, bool invert);
// Карта трассы с положением машины; справа передача, скорость, позиция и круг.
void drawMap(Gfx& d, const Telemetry& t, const TrackMap& map, bool invert);
// Круглый тахометр с передачей в центре, справа скорость/обороты/круг, внизу три времени.
void drawRound(Gfx& d, const Telemetry& t, bool invert);
// Шины: температура, давление и износ по четырём колёсам.
void drawTyres(Gfx& d, const Telemetry& t, bool invert);

// Слева крупная передача, справа глазки: спокойные на низких оборотах, шире и с дрожью
// по мере раскрутки, на шифт-пойнте превращаются в кресты. now — для моргания и дрожи.
void drawGearEyes(Gfx& d, const Telemetry& t, uint32_t now);
// Приборка в духе Honda Civic Type R (EK9): большой тахометр до 10 по центру,
// спидометр справа, слева эмблема и надпись TYPE R.
void drawCivic(Gfx& d, const Telemetry& t, bool invert);

// Только картинки: кадр выбирается по оборотам — первый при нуле, последний на отсечке.
// На отсечке последний кадр мерцает инверсией, как остальные страницы.
void drawFrames(Gfx& d, const Telemetry& t, bool invert);

// Панели SimHub (папка DashTemplates), перерисованные под 128x64, — screens_simhub.cpp.
// x — дополнительные данные ("&"-строки); чего SimHub не прислал, показывается прочерком.
void drawAimGs(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawAimMxs(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawAudi(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawConcept(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawControl(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawFerrari(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawGaugeLand(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawMytecC127(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawMytecD153(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawMobile(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawRelative(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawAccel(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawBosch(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawFordGt(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawFuelBox(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawHud(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawBoard(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawMiniBoard(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawSectors(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawTruck(Gfx& d, const Telemetry& t, const Extras& x, bool invert);
void drawSystem(Gfx& d, const Telemetry& t, const Extras& x, bool invert);

// Сколько всего страниц приборки. Номера — в таблице в screens.cpp.
extern const uint8_t kPageCount;
// Рисует страницу page. flash — фаза мигания на шифт-пойнте, now — время для анимаций.
void drawPage(Gfx& d, int page, const Telemetry& t, const Extras& x, const TrackMap& map, bool flash, uint32_t now);

void drawToast(Gfx& d, const char* text);
void drawBadData(Gfx& d, const char* rawLine);