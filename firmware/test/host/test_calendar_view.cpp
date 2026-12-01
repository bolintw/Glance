// Host-side tests for how the calendar writes an event's days. Build and
// run: `make -C firmware/test/host`.

#include <cstdio>
#include <string>

#include "calendar_view.hpp"
#include "ics_datetime.hpp"

namespace {

int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                \
        }                                                              \
    } while (0)

constexpr int32_t kTaipei = 8 * 3600;

int64_t at(int year, int month, int day, int hour = 0, int minute = 0) {
    return ics::toUnix({year, month, day}, hour * 3600 + minute * 60, kTaipei);
}

// An all-day event from `first` through `last`, as the collector gives it
// (DTEND the day after).
ics::Occurrence allDay(int month, int first, int lastMonth, int last) {
    return {at(2026, month, first), at(2026, lastMonth, last) + 86400, true, "旅行"};
}

void testOneDay() {
    using calendar_view::eventDates;
    const int64_t now = at(2026, 10, 12, 7);
    const ics::Occurrence dentist{at(2026, 10, 13, 14, 30), at(2026, 10, 13, 15, 30), false, "牙醫"};
    CHECK(eventDates(dentist, now, kTaipei, false).date == "10/13");
    CHECK(eventDates(dentist, now, kTaipei, true).date == "10/13");
    CHECK(eventDates(dentist, now, kTaipei, true).from.empty());
    // One all-day day: DTEND is the next midnight.
    CHECK(eventDates(allDay(10, 13, 10, 13), now, kTaipei, false).date == "10/13");
    CHECK(eventDates(allDay(10, 13, 10, 13), now, kTaipei, true).from.empty());
    // Into the night, out by morning: still one day.
    const ics::Occurrence party{at(2026, 10, 13, 22), at(2026, 10, 14, 2), false, "派對"};
    CHECK(eventDates(party, now, kTaipei, false).date == "10/13");
    CHECK(eventDates(party, now, kTaipei, true).from.empty());
    // Ending on the stroke of midnight ends the day before.
    const ics::Occurrence evening{at(2026, 10, 13, 18), at(2026, 10, 14), false, "晚餐"};
    CHECK(eventDates(evening, now, kTaipei, false).date == "10/13");
}

void testSpansDays() {
    using calendar_view::eventDates;
    const ics::Occurrence trip = allDay(10, 13, 10, 15);
    const int64_t before = at(2026, 10, 12, 7), firstDay = at(2026, 10, 13, 7), during = at(2026, 10, 14, 7);

    CHECK(eventDates(trip, before, kTaipei, false).date == "10/13~15");
    CHECK(eventDates(trip, firstDay, kTaipei, false).date == "10/13~15");
    CHECK(eventDates(trip, during, kTaipei, false).date == "~10/15");

    auto withTimes = eventDates(trip, before, kTaipei, true);
    CHECK(withTimes.date == "10/13" && withTimes.from == "10/13" && withTimes.until == "10/15");
    withTimes = eventDates(trip, during, kTaipei, true);
    CHECK(withTimes.date == "10/14" && withTimes.from == "10/13" && withTimes.until == "10/15");

    // Across months.
    const ics::Occurrence autumn = allDay(10, 30, 11, 2);
    CHECK(eventDates(autumn, before, kTaipei, false).date == "10/30~11/2");
    CHECK(eventDates(autumn, at(2026, 11, 1, 7), kTaipei, false).date == "~11/2");

    // A timed one of a day or more spans days too: 10/13 20:00 to 10/15 10:00.
    const ics::Occurrence conference{at(2026, 10, 13, 20), at(2026, 10, 15, 10), false, "研討會"};
    CHECK(eventDates(conference, before, kTaipei, false).date == "10/13~15");
    withTimes = eventDates(conference, during, kTaipei, true);
    CHECK(withTimes.date == "10/14" && withTimes.from == "10/13" && withTimes.until == "10/15");
}

}  // namespace

int main() {
    testOneDay();
    testSpansDays();
    if (failures) {
        std::printf("%d calendar_view test(s) failed\n", failures);
        return 1;
    }
    std::printf("all calendar_view tests passed\n");
    return 0;
}
