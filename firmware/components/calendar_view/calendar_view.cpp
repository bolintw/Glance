#include "calendar_view.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <utility>

#include "fonts.hpp"
#include "icons.hpp"
#include "ics_datetime.hpp"
#include "qrcodegen.h"

namespace calendar_view {

namespace {

// Layout carried over from the Raspberry Pi version (ePaper-Google-Calendar,
// drawing.py + its base BMP): white on black, date header on top, a rounded
// box with two columns of five events.
//
// The header is placed by baseline rather than by the Pi's top-left text
// coordinates: those were tuned for Helvetica/Avant Garde, and Noto Sans
// TC's ascent is much taller (116px at 100px vs. a 75px digit height), so
// the same coordinates pushed the day number down into the event box. In the
// Pi layout the month, day and weekday all sit on the line where the header
// dividers end.
// The dark theme's; the light theme swaps them (see colorsFor).
constexpr Color kBackground = Color::black;
constexpr Color kInk = Color::white;

constexpr int kYearX = 50, kYearBaseline = 58;
constexpr int kHeaderBaseline = 126;
constexpr int kMonthRight = 350;
constexpr int kDayCenter = 425;
constexpr int kWeekdayX = 500;
// CJK glyphs hang ~4px below the Latin baseline at 40px; lift the weekday so
// its bottom lines up with the digits'.
constexpr int kWeekdayBaseline = kHeaderBaseline - 4;
constexpr int kHeaderDividerX[] = {357, 494};
constexpr int kHeaderDividerTop = 69, kHeaderDividerBottom = 126;

// Weather, top right. The icon box and raindrop are where the Pi's
// background images had them (see tools/icons/); the text sits on the
// raindrop's baseline.
constexpr int kWeatherIconX = 615, kWeatherIconBaseline = 110;
constexpr int kRaindropX = 716, kRaindropBaseline = 130;
constexpr int kWeatherTextBaseline = 127;
constexpr int kTemperatureCenter = 668;
constexpr int kRainChanceX = 735;

// Status icons (24x24), top right: right-aligned with the weather text and
// above the weather icon, which starts at y=37. The battery goes rightmost,
// like on a phone.
constexpr int kStatusIconRight = 777, kStatusIconBaseline = 32, kStatusIconSize = 24, kStatusIconGap = 8;

constexpr int kBoxX = 32, kBoxY = 160, kBoxWidth = 738, kBoxHeight = 288, kBoxRadius = 15;
constexpr int kColumnDividerX = 401;
constexpr int kColumnTextX[] = {55, 420};
constexpr int kColumnRuleX[] = {50, 419};
constexpr int kRuleWidth = 333;
constexpr int kFirstRowY = 165;
constexpr int kRowPitch = 48;
// Within an event row (kRowPitch tall, from its top): the 26px date and
// title sit on kEventBaseline. With times shown, the start and the end are
// stacked in small digits between the date and the title, and an all-day
// event has "ALL" over "DAY" there instead: the same block as the times,
// told apart from them at a glance by being letters.
constexpr int kEventBaseline = 32;
constexpr int kStartBaseline = 19, kEndBaseline = 37;
constexpr int kTimesGap = 8;  // date to times, times to title
constexpr int kRowsPerColumn = 5;
constexpr int kMaxTextWidth = 331;

// Privacy mode: the photo fills the screen, with a white label in the
// bottom-right corner -- two squares stacked, the date, then the weather or
// a QR code (a guest WiFi, a link...). Placed from the screen's corner, so
// the same code serves landscape (800x480) and portrait (480x800).
constexpr int kLabelSquare = 150, kLabelMargin = 16, kLabelRadius = 15;
constexpr int kLabelDividerInset = 16;
constexpr int kLabelMonthBaseline = 44, kLabelDayBaseline = 132;  // within the date square
constexpr int kLabelIconBaseline = 78, kLabelTempBaseline = 108, kLabelRainBaseline = 134;  // within the weather square
constexpr int kLabelQrMaxSize = kLabelSquare - 16;
constexpr int kQrQuietZone = 2;  // modules; the white around the code
constexpr int kLabelStatusRow = kStatusIconSize + 12;  // on top of the label, only when something is wrong

// Portrait (480x800): the same header pieces with the weather stacked in a
// column on the right, and one column of events under it.
namespace portrait {
constexpr int kYearX = 32, kYearBaseline = 58;
constexpr int kHeaderBaseline = 140;
constexpr int kMonthX = 32;
constexpr int kDayCenter = 212;
constexpr int kWeekdayX = 286;
constexpr int kHeaderDividerX[] = {150, 274};
constexpr int kHeaderDividerTop = 83, kHeaderDividerBottom = 140;
constexpr int kWeatherCenter = 400;
constexpr int kWeatherIconBaseline = 100, kTempBaseline = 130, kRainBaseline = 156;
constexpr int kStatusIconRight = 330, kStatusIconBaseline = 50;
constexpr int kBoxX = 24, kBoxY = 180, kBoxWidth = 432, kBoxHeight = 596;
constexpr int kTextX = 44, kRuleX = 40, kRuleWidth = 400;
constexpr int kFirstRowY = 185;
constexpr int kRows = 12;
constexpr int kMaxTextWidth = 392;
}  // namespace portrait

constexpr const char* kMonths[] = {"Jan.", "Feb.", "Mar.", "Apr.", "May.", "Jun.",
                                   "Jul.", "Aug.", "Sep.", "Oct.", "Nov.", "Dec."};
constexpr const char* kWeekdays[] = {"一", "二", "三", "四", "五", "六", "日"};  // Monday first

int64_t floorDiv(int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0)) ? 1 : 0); }

ics::Date localDate(int64_t unix, int32_t utcOffset) { return ics::civilFromDays(floorDiv(unix + utcOffset, 86400)); }

// "14:30": the local time of day.
std::string clockText(int64_t unix, int32_t utcOffset) {
    const int64_t minutes = (unix + utcOffset - floorDiv(unix + utcOffset, 86400) * 86400) / 60;
    char text[8];
    std::snprintf(text, sizeof(text), "%02d:%02d", static_cast<int>(minutes / 60), static_cast<int>(minutes % 60));
    return text;
}

// "10/5"
std::string dateText(ics::Date date) {
    char text[16];
    std::snprintf(text, sizeof(text), "%d/%d", date.month, date.day);
    return text;
}

// The Pi version's row separators were grey; on a 1bpp panel a dotted line
// reads as the lighter rule.
void dottedRule(Canvas& canvas, int x, int y, int width, Color ink) {
    for (int i = 0; i < width; i += 2) {
        canvas.setPixel(x + i, y, ink);
    }
}

void drawOnBaseline(Canvas& canvas, int x, int baseline, std::string_view text, const Font& font, Color ink) {
    canvas.drawText(x, baseline - font.ascent, text, font, ink);
}

// An event's title as the list shows it: without the emoji the font can't
// draw, and "(無標題)" if nothing is left.
std::string title(const ics::Occurrence& event) {
    std::string text = dropUndrawable(event.summary, kNotoSansTcBold26);
    return text.empty() ? "(無標題)" : text;
}

void drawHeader(Canvas& canvas, ics::Date today, Color ink) {
    char text[8];

    std::snprintf(text, sizeof(text), "%d", today.year);
    drawOnBaseline(canvas, kYearX, kYearBaseline, text, kNotoSansTcBold40, ink);

    const char* month = kMonths[today.month - 1];
    drawOnBaseline(canvas, kMonthRight - measureText(month, kNotoSansTcMedium50), kHeaderBaseline, month,
                   kNotoSansTcMedium50, ink);

    std::snprintf(text, sizeof(text), "%d", today.day);
    drawOnBaseline(canvas, kDayCenter - measureText(text, kNotoSansTcRegular100) / 2, kHeaderBaseline, text,
                   kNotoSansTcRegular100, ink);

    drawOnBaseline(canvas, kWeekdayX, kWeekdayBaseline, kWeekdays[ics::weekdayOf(today)], kNotoSansTcBold40, ink);

    for (int x : kHeaderDividerX) {
        canvas.fillRect(x, kHeaderDividerTop, 1, kHeaderDividerBottom - kHeaderDividerTop, ink);
    }
}

const char* iconFor(weather::Condition condition) {
    switch (condition) {
        case weather::Condition::sunny: return icons::kSunny;
        case weather::Condition::partlyCloudy: return icons::kPartlyCloudy;
        case weather::Condition::cloudy: return icons::kCloudy;
        case weather::Condition::windy: return icons::kWindy;
        case weather::Condition::rainy: return icons::kRainy;
    }
    return icons::kPartlyCloudy;
}

void drawWeather(Canvas& canvas, const weather::Forecast& forecast, Color ink) {
    drawOnBaseline(canvas, kWeatherIconX, kWeatherIconBaseline, iconFor(forecast.condition), kWeatherIcons, ink);

    char text[24];
    std::snprintf(text, sizeof(text), "%d° - %d°", forecast.minTemp, forecast.maxTemp);
    drawOnBaseline(canvas, kTemperatureCenter - measureText(text, kNotoSansTcBold20) / 2, kWeatherTextBaseline, text,
                   kNotoSansTcBold20, ink);

    drawOnBaseline(canvas, kRaindropX, kRaindropBaseline, icons::kRaindrop, kWeatherIcons, ink);
    std::snprintf(text, sizeof(text), "%d%%", forecast.rainChance);
    drawOnBaseline(canvas, kRainChanceX, kWeatherTextBaseline, text, kNotoSansTcBold20, ink);
}

// Right to left: the battery goes rightmost, like on a phone.
std::array<std::pair<bool, const char*>, 4> statusIcons(Status status) {
    return {{{status.lowBattery, icons::kBatteryLow},
             {status.offline, icons::kWifiOff},
             {status.calendarError, icons::kCalendarError},
             {status.weatherError, icons::kWeatherError}}};
}

void drawStatus(Canvas& canvas, Status status, Color ink, int right = kStatusIconRight,
                int baseline = kStatusIconBaseline) {
    for (auto [shown, icon] : statusIcons(status)) {
        if (shown) {
            drawOnBaseline(canvas, right - kStatusIconSize, baseline, icon, kWeatherIcons, ink);
            right -= kStatusIconSize + kStatusIconGap;
        }
    }
}

int statusIconsShown(Status status) {
    int shown = 0;
    for (auto [on, icon] : statusIcons(status)) {
        shown += on ? 1 : 0;
    }
    return shown;
}

// A QR code on white, centered at (centerX, centerY) and at most maxSize
// square. False (nothing drawn) if the payload doesn't fit version 10.
bool drawQr(Canvas& canvas, std::string_view payload, int centerX, int centerY, int maxSize) {
    std::string text(payload);
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    if (!qrcodegen_encodeText(text.c_str(), temp, qr, qrcodegen_Ecc_LOW, qrcodegen_VERSION_MIN, 10,
                              qrcodegen_Mask_AUTO, true)) {
        return false;  // too long for version 10; can't happen for an SSID + password
    }
    int modules = qrcodegen_getSize(qr);
    int scale = maxSize / (modules + 2 * kQrQuietZone);
    int size = (modules + 2 * kQrQuietZone) * scale;
    int left = centerX - size / 2, top = centerY - size / 2;
    canvas.fillRect(left, top, size, size, Color::white);
    for (int y = 0; y < modules; y++) {
        for (int x = 0; x < modules; x++) {
            if (qrcodegen_getModule(qr, x, y)) {
                canvas.fillRect(left + (kQrQuietZone + x) * scale, top + (kQrQuietZone + y) * scale, scale,
                                scale, Color::black);
            }
        }
    }
    return true;
}

void drawCentered(Canvas& canvas, int centerX, int baseline, std::string_view text, const Font& font, Color ink) {
    drawOnBaseline(canvas, centerX - measureText(text, font) / 2, baseline, text, font, ink);
}

// The label's date square: month over the day of the month.
void drawLabelDate(Canvas& canvas, ics::Date today, int left, int top) {
    const int center = left + kLabelSquare / 2;
    drawCentered(canvas, center, top + kLabelMonthBaseline, kMonths[today.month - 1], kNotoSansTcBold30,
                 Color::black);
    char day[4];
    std::snprintf(day, sizeof(day), "%d", today.day);
    drawCentered(canvas, center, top + kLabelDayBaseline, day, kNotoSansTcRegular100, Color::black);
}

// The label's weather square: the icon, the temperatures, the
// chance of rain.
void drawLabelWeather(Canvas& canvas, const weather::Forecast& forecast, int left, int top) {
    const int center = left + kLabelSquare / 2;
    drawCentered(canvas, center, top + kLabelIconBaseline, iconFor(forecast.condition), kWeatherIcons, Color::black);
    char text[24];
    std::snprintf(text, sizeof(text), "%d° - %d°", forecast.minTemp, forecast.maxTemp);
    drawCentered(canvas, center, top + kLabelTempBaseline, text, kNotoSansTcBold20, Color::black);
    std::snprintf(text, sizeof(text), "%d%%", forecast.rainChance);
    const int dropWidth = measureText(icons::kRaindrop, kWeatherIcons);
    const int rainLeft = center - (dropWidth + 2 + measureText(text, kNotoSansTcBold20)) / 2;
    drawOnBaseline(canvas, rainLeft, top + kLabelRainBaseline + 3, icons::kRaindrop, kWeatherIcons, Color::black);
    drawOnBaseline(canvas, rainLeft + dropWidth + 2, top + kLabelRainBaseline, text, kNotoSansTcBold20, Color::black);
}

// A column of events, one per row from the row at `top`, each cut to
// `maxWidth`: "10/5 : 牙醫回診"; with `showTimes`, the date, the start over
// the end (or ALL over DAY), and the title, in columns of their own so
// the titles line up.
// A column of events, one per row from the row at `top`, each cut to
// `maxWidth`: "10/5 : 牙醫回診"; with `showTimes`, the date, the start over
// the end (ALL over DAY, or the first day over the last), and the title, in
// columns of their own so the titles line up.
void drawEventRows(Canvas& canvas, int64_t now, int32_t utcOffset, std::span<const ics::Occurrence> events, int x,
                   int top, int maxWidth, bool showTimes, Color ink) {
    const Font& font = kNotoSansTcBold26;
    if (!showTimes) {
        for (size_t i = 0; i < events.size(); i++) {
            std::string line = eventDates(events[i], now, utcOffset, false).date + " : " + title(events[i]);
            drawOnBaseline(canvas, x, top + static_cast<int>(i) * kRowPitch + kEventBaseline,
                           ellipsize(line, font, maxWidth), font, ink);
        }
        return;
    }
    const Font& small = kNotoSansTcBold16;
    int dateWidth = 0;
    for (const ics::Occurrence& event : events) {
        dateWidth = std::max(dateWidth, measureText(eventDates(event, now, utcOffset, true).date, font));
    }
    const int timesX = x + dateWidth + kTimesGap;
    const int timesWidth = measureText("00:00", small);
    const int titleX = timesX + timesWidth + kTimesGap;
    auto stacked = [&](int rowTop, std::string_view upper, std::string_view lower) {
        for (auto [word, baseline] : {std::pair{upper, kStartBaseline}, std::pair{lower, kEndBaseline}}) {
            drawOnBaseline(canvas, timesX + (timesWidth - measureText(word, small)) / 2, rowTop + baseline, word,
                           small, ink);
        }
    };
    for (size_t i = 0; i < events.size(); i++) {
        const ics::Occurrence& event = events[i];
        const int rowTop = top + static_cast<int>(i) * kRowPitch;
        const EventDates dates = eventDates(event, now, utcOffset, true);
        drawOnBaseline(canvas, x, rowTop + kEventBaseline, dates.date, font, ink);
        if (!dates.from.empty()) {
            stacked(rowTop, dates.from, dates.until);
        } else if (event.allDay) {
            stacked(rowTop, "ALL", "DAY");
        } else {
            drawOnBaseline(canvas, timesX, rowTop + kStartBaseline, clockText(event.start, utcOffset), small, ink);
            if (event.end > event.start) {
                drawOnBaseline(canvas, timesX, rowTop + kEndBaseline, clockText(event.end, utcOffset), small, ink);
            }
        }
        drawOnBaseline(canvas, titleX, rowTop + kEventBaseline, ellipsize(title(event), font, maxWidth - (titleX - x)),
                       font, ink);
    }
}

void drawEventBox(Canvas& canvas, int64_t now, int32_t utcOffset, std::span<const ics::Occurrence> events,
                  bool showTimes, Color ink) {
    canvas.roundedRect(kBoxX, kBoxY, kBoxWidth, kBoxHeight, kBoxRadius, 2, ink);
    canvas.fillRect(kColumnDividerX, kBoxY, 2, kBoxHeight, ink);
    for (int column = 0; column < 2; column++) {
        for (int row = 1; row <= kRowsPerColumn; row++) {  // a rule under every row
            dottedRule(canvas, kColumnRuleX[column], kFirstRowY + row * kRowPitch - 5, kRuleWidth, ink);
        }
    }

    if (events.empty()) {
        drawOnBaseline(canvas, kColumnTextX[0], kFirstRowY + kEventBaseline, "沒有接下來的行程", kNotoSansTcBold26, ink);
        return;
    }
    for (size_t column = 0; column < 2 && column * kRowsPerColumn < events.size(); column++) {
        drawEventRows(canvas, now, utcOffset, events.subspan(column * kRowsPerColumn).first(
                                             std::min<size_t>(kRowsPerColumn, events.size() - column * kRowsPerColumn)),
                      kColumnTextX[column], kFirstRowY, kMaxTextWidth, showTimes, ink);
    }
}

// The label grows up from the bottom-right corner: the date
// square, the weather or QR square under it if there is one, and a row of
// status icons on top when something is wrong.
struct Label {
    int x, top, bottom;
};

Label labelFor(int screenWidth, int screenHeight, Status status, bool lowerSquare) {
    const int bottom = screenHeight - kLabelMargin;
    return {screenWidth - kLabelMargin - kLabelSquare,
            bottom - kLabelSquare * (lowerSquare ? 2 : 1) - (statusIconsShown(status) > 0 ? kLabelStatusRow : 0),
            bottom};
}

struct Colors {
    Color background;
    Color ink;
};

Colors colorsFor(Theme theme) {
    return theme == Theme::light ? Colors{kInk, kBackground} : Colors{kBackground, kInk};
}

}  // namespace

EventDates eventDates(const ics::Occurrence& event, int64_t now, int32_t utcOffset, bool showTimes) {
    const int64_t firstDay = floorDiv(event.start + utcOffset, 86400);
    // DTEND is exclusive: an all-day event's is the day after its last.
    const int64_t lastDay = floorDiv(std::max(event.start, event.end - 1) + utcOffset, 86400);
    const int64_t today = floorDiv(now + utcOffset, 86400);
    const ics::Date first = ics::civilFromDays(firstDay);
    if (lastDay <= firstDay || (!event.allDay && event.end - event.start < 86400)) {
        return {.date = dateText(first)};
    }
    const ics::Date last = ics::civilFromDays(lastDay);
    const bool begun = firstDay < today;
    if (showTimes) {
        return {.date = dateText(begun ? ics::civilFromDays(today) : first),
                .from = dateText(first),
                .until = dateText(last)};
    }
    if (begun) {
        return {.date = "~" + dateText(last)};
    }
    const bool sameMonth = last.year == first.year && last.month == first.month;
    return {.date = dateText(first) + "~" + (sameMonth ? std::to_string(last.day) : dateText(last))};
}

void render(Canvas& canvas, int64_t now, int32_t utcOffset, std::span<const ics::Occurrence> events,
            const std::optional<weather::Forecast>& forecast, Status status, Theme theme, bool showTimes) {
    const auto [background, ink] = colorsFor(theme);
    canvas.fill(background);
    drawHeader(canvas, localDate(now, utcOffset), ink);
    if (forecast) {
        drawWeather(canvas, *forecast, ink);
    }
    drawStatus(canvas, status, ink);
    drawEventBox(canvas, now, utcOffset, events, showTimes, ink);
}

void renderPrivate(Canvas& canvas, std::optional<int64_t> now, int32_t utcOffset,
                   const std::optional<weather::Forecast>& forecast, const GrayBitmap& photo, Status status,
                   std::string_view cornerQr) {
    // The black-and-white stand-in: the two light levels white.
    for (int y = 0; y < photo.height; y++) {
        for (int x = 0; x < photo.width; x++) {
            canvas.setPixel(x, y, photo.level(x, y) >= 2 ? Color::white : Color::black);
        }
    }
    const bool lowerSquare = !cornerQr.empty() || forecast;
    const auto [x, top, bottom] = labelFor(static_cast<int>(canvas.frame().width),
                                           static_cast<int>(canvas.frame().height), status, lowerSquare);
    canvas.roundedRect(x, top, kLabelSquare, bottom - top, kLabelRadius, kLabelSquare / 2, Color::white);
    int y = top;
    if (statusIconsShown(status) > 0) {
        drawStatus(canvas, status, Color::black, x + kLabelSquare - kLabelDividerInset + 4, y + kLabelStatusRow - 2);
        y += kLabelStatusRow;
    }
    if (now) {
        drawLabelDate(canvas, localDate(*now, utcOffset), x, y);
    }
    if (!lowerSquare) {
        return;
    }
    y += kLabelSquare;
    canvas.fillRect(x + kLabelDividerInset, y, kLabelSquare - 2 * kLabelDividerInset, 2, Color::black);
    if (!cornerQr.empty()) {
        drawQr(canvas, cornerQr, x + kLabelSquare / 2, y + kLabelSquare / 2, kLabelQrMaxSize);
    } else {
        drawLabelWeather(canvas, *forecast, x, y);
    }
}

GrayOverlay photoOverlay(const GrayBitmap& photo, const std::optional<weather::Forecast>& forecast, Status status,
                         std::string_view cornerQr) {
    // The photo is the screen's size; taller than wide, the screen is a
    // portrait one.
    const auto [x, top, bottom] = labelFor(photo.width, photo.height, status, !cornerQr.empty() || forecast);
    return {0, 0, photo, x, top, kLabelSquare, bottom - top, photo.height > photo.width};
}

void renderPortrait(Canvas& canvas, int64_t now, int32_t utcOffset, std::span<const ics::Occurrence> events,
                    const std::optional<weather::Forecast>& forecast, Status status, Theme theme, bool showTimes) {
    const auto [background, ink] = colorsFor(theme);
    canvas.fill(background);

    const ics::Date today = localDate(now, utcOffset);
    char text[24];
    std::snprintf(text, sizeof(text), "%d", today.year);
    drawOnBaseline(canvas, portrait::kYearX, portrait::kYearBaseline, text, kNotoSansTcBold40, ink);
    drawOnBaseline(canvas, portrait::kMonthX, portrait::kHeaderBaseline, kMonths[today.month - 1], kNotoSansTcMedium50, ink);
    std::snprintf(text, sizeof(text), "%d", today.day);
    drawCentered(canvas, portrait::kDayCenter, portrait::kHeaderBaseline, text, kNotoSansTcRegular100, ink);
    drawOnBaseline(canvas, portrait::kWeekdayX, portrait::kHeaderBaseline - 4, kWeekdays[ics::weekdayOf(today)], kNotoSansTcBold40, ink);
    for (int x : portrait::kHeaderDividerX) {
        canvas.fillRect(x, portrait::kHeaderDividerTop, 1, portrait::kHeaderDividerBottom - portrait::kHeaderDividerTop, ink);
    }

    if (forecast) {
        drawCentered(canvas, portrait::kWeatherCenter, portrait::kWeatherIconBaseline, iconFor(forecast->condition), kWeatherIcons, ink);
        std::snprintf(text, sizeof(text), "%d° - %d°", forecast->minTemp, forecast->maxTemp);
        drawCentered(canvas, portrait::kWeatherCenter, portrait::kTempBaseline, text, kNotoSansTcBold20, ink);
        std::snprintf(text, sizeof(text), "%d%%", forecast->rainChance);
        const int dropWidth = measureText(icons::kRaindrop, kWeatherIcons);
        const int left = portrait::kWeatherCenter - (dropWidth + 2 + measureText(text, kNotoSansTcBold20)) / 2;
        drawOnBaseline(canvas, left, portrait::kRainBaseline + 3, icons::kRaindrop, kWeatherIcons, ink);
        drawOnBaseline(canvas, left + dropWidth + 2, portrait::kRainBaseline, text, kNotoSansTcBold20, ink);
    }
    drawStatus(canvas, status, ink, portrait::kStatusIconRight, portrait::kStatusIconBaseline);

    canvas.roundedRect(portrait::kBoxX, portrait::kBoxY, portrait::kBoxWidth, portrait::kBoxHeight, kBoxRadius, 2, ink);
    for (int row = 1; row <= portrait::kRows; row++) {
        dottedRule(canvas, portrait::kRuleX, portrait::kFirstRowY + row * kRowPitch - 5, portrait::kRuleWidth, ink);
    }
    if (events.empty()) {
        drawOnBaseline(canvas, portrait::kTextX, portrait::kFirstRowY + kEventBaseline, "沒有接下來的行程",
                       kNotoSansTcBold26, ink);
        return;
    }
    drawEventRows(canvas, now, utcOffset, events.first(std::min<size_t>(portrait::kRows, events.size())), portrait::kTextX,
                  portrait::kFirstRowY, portrait::kMaxTextWidth, showTimes, ink);
}

void renderChargeReminder(Canvas& canvas) {
    canvas.fill(kBackground);
    constexpr int kWidth = 220, kHeight = 110, kStroke = 8, kTerminal = 18;
    int x = (800 - kWidth - kTerminal) / 2, y = 150;
    canvas.roundedRect(x, y, kWidth, kHeight, 14, kStroke, kInk);
    canvas.fillRect(x + kWidth + 4, y + kHeight / 2 - 22, kTerminal - 4, 44, kInk);
    canvas.fillRect(x + 2 * kStroke, y + 2 * kStroke, 22, kHeight - 4 * kStroke, kInk);  // the last sliver
    const char* text = "請充電";
    canvas.drawText((800 - measureText(text, kNotoSansTcBold30)) / 2, y + kHeight + 40, text, kNotoSansTcBold30, kInk);
}

}  // namespace calendar_view
