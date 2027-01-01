#include "refresh.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <ctime>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <sys/time.h>
#include <vector>

#include "app_state.hpp"
#include "board.hpp"
#include "calendar_fetch.hpp"
#include "calendar_view.hpp"
#include "canvas.hpp"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ics_event_collector.hpp"
#include "ota_update.hpp"
#include "peripherals.hpp"
#include "photo_store.hpp"
#include "photos.hpp"
#include "run_policy.hpp"
#include "settings.hpp"
#include "setup_page.hpp"
#include "time_sync.hpp"
#include "weather_fetch.hpp"
#include "wifi_manager.hpp"

namespace glance {
namespace {

constexpr uint32_t kNtpSyncTimeoutMs = 10000;
// The landscape layout shows two columns of five (same as the Raspberry Pi
// version), the portrait one a column of twelve.
constexpr size_t kMaxEvents = 12;

// Calendar hosts fetched at once (fetchUpcomingEvents), besides the weather:
// each connection is ~40KB of TLS buffers and a task's stack.
constexpr size_t kFetchWorkers = 2;
// TLS handshakes want room: on V3.0 a fetch task kept 3.4-3.9KB of 8KB
// unused (Google, the weather); 10KB leaves more for longer certificate
// chains elsewhere.
constexpr uint32_t kFetchTaskStackBytes = 10 * 1024;
constexpr UBaseType_t kFetchTaskPriority = 4;  // below the button task's

// The screen as the device stands: the panel, or turned upright.
FrameSize screenFor(const Settings& settings) {
    return settings.portrait ? portraitOf(board::kPanelSize) : board::kPanelSize;
}

// Privacy mode's photo, in four grays. When it's an upload, `mapping` keeps
// it readable from flash.
struct PrivacyPhoto {
    GrayBitmap gray;
    std::unique_ptr<photo_store::Photo> mapping;
};

// Photos go by an id: an upload's slot, or this plus a built-in's index
// (photos::kLandscape / kPortrait, the same prints both ways).
constexpr int kBuiltInPhotoId = static_cast<int>(photo_store::kMaxPhotos);
static_assert(kBuiltInPhotoId + 8 <= 32, "photo_rotation keeps a round in 32 bits");

// The photos of the screen's shape: the uploaded ones, and the built-in
// ones too if the settings say so or there are no uploads to show; a fresh
// upload first, then shuffled rounds (see photo_rotation).
PrivacyPhoto pickPhoto(const Settings& settings) {
    const FrameSize screen = screenFor(settings);
    const std::span<const GrayBitmap> builtIn = settings.portrait ? photos::kPortrait : photos::kLandscape;
    std::vector<int> ids;
    for (const photo_store::Entry& entry : photo_store::list()) {
        if (entry.width == static_cast<int>(screen.width) && entry.height == static_cast<int>(screen.height)) {
            ids.push_back(entry.slot);
        }
    }
    if (ids.empty() || settings.builtInPhotos) {
        for (size_t i = 0; i < builtIn.size(); i++) {
            ids.push_back(kBuiltInPhotoId + static_cast<int>(i));
        }
    }
    photo_rotation::State rotation = settings::loadPhotoRotation();
    const int prev = gBoot.lastPhoto != UINT8_MAX ? static_cast<int>(gBoot.lastPhoto) : rotation.lastShown;
    int id = photo_rotation::pick(ids, rotation, prev, [] { return esp_random(); });
    settings::savePhotoRotation(rotation);
    gBoot.lastPhoto = static_cast<uint8_t>(id);

    if (id < kBuiltInPhotoId) {
        if (auto mapping = photo_store::open(id)) {
            ESP_LOGI(kTag, "privacy photo: uploaded, slot %d (%s)", id, rotation.sequential ? "sequential" : "shuffle");
            GrayBitmap gray{mapping->width(), mapping->height(), mapping->gray()};
            return {gray, std::move(mapping)};
        }
        id = kBuiltInPhotoId;  // unreadable upload: fall back to a built-in
        rotation.lastShown = id;
        settings::savePhotoRotation(rotation);
        gBoot.lastPhoto = static_cast<uint8_t>(id);
    }
    const size_t index = static_cast<size_t>(id - kBuiltInPhotoId);
    ESP_LOGI(kTag, "privacy photo: built-in %zu (%s)", index, rotation.sequential ? "sequential" : "shuffle");
    return {builtIn[index], nullptr};
}

// The photo in four grays, when the panel is driven in 4-gray mode.
std::optional<GrayOverlay> grayOverlayFor([[maybe_unused]] const PrivacyPhoto& photo,
                                          [[maybe_unused]] const std::optional<weather::Forecast>& forecast,
                                          [[maybe_unused]] calendar_view::Status status,
                                          [[maybe_unused]] std::string_view cornerQr) {
#if CONFIG_GLANCE_PHOTO_4GRAY
    return calendar_view::photoOverlay(photo.gray, forecast, status, cornerQr);
#else
    return std::nullopt;
#endif
}

// The forecast (today's or tomorrow's daytime, see run_policy::forecastFor),
// kept in gBoot for privacy mode switched on later.
std::optional<weather::Forecast> fetchForecast(const Settings& settings) {
    auto forecast = weather_fetch::fetchForecast(run_policy::forecastFor(time(nullptr), time_sync::kUtcOffsetSeconds),
                                                 settings.cwaApiKey, settings.weatherLocation);
    if (forecast) {
        gBoot.forecastAt = time(nullptr);
        gBoot.forecastCondition = static_cast<uint8_t>(forecast->condition);
        gBoot.forecastRainChance = static_cast<int8_t>(std::clamp(forecast->rainChance, 0, 100));
        gBoot.forecastMinTemp = static_cast<int8_t>(std::clamp(forecast->minTemp, -99, 99));
        gBoot.forecastMaxTemp = static_cast<int8_t>(std::clamp(forecast->maxTemp, -99, 99));
    }
    return forecast;
}

// Weather is set up but no forecast came (a key CWA turns down, the service
// down): the crossed-out cloud, or the weather would just go missing.
bool weatherFailed(const Settings& settings, const std::optional<weather::Forecast>& forecast) {
    return !forecast && !settings.cwaApiKey.empty() && !settings.weatherLocation.empty();
}

// The forecast fetched earlier, if it's for today or later.
std::optional<weather::Forecast> cachedForecast() {
    if (!run_policy::forecastStillCurrent(gBoot.forecastAt, time(nullptr), time_sync::kUtcOffsetSeconds)) {
        return std::nullopt;
    }
    return weather::Forecast{.condition = static_cast<weather::Condition>(gBoot.forecastCondition),
                             .description = {},
                             .rainChance = gBoot.forecastRainChance,
                             .minTemp = gBoot.forecastMinTemp,
                             .maxTemp = gBoot.forecastMaxTemp};
}

// "calendar.google.com" out of "https://calendar.google.com/calendar/ical/...".
std::string_view hostOf(std::string_view url) {
    const size_t start = url.find("://");
    url.remove_prefix(start == std::string_view::npos ? 0 : start + 3);
    return url.substr(0, url.find('/'));
}

// Runs `jobs` at once, each in a task of its own: their network waits
// overlap, and the two cores share the TLS handshakes' math. Returns when
// all are done; a job that hangs is the run deadline's to cut (main.cpp).
// A job whose task can't be had (memory) runs here instead. With
// run_policy::fetchInParallel saying no, they all run here, in turn.
void runTogether(std::span<const std::function<void()>> jobs) {
    struct Job {
        const std::function<void()>* work;
        SemaphoreHandle_t done;
    };
    static const bool parallel =
        run_policy::fetchInParallel(gRun.soc256, run_policy::classifyReset(gRun.resetReason));
    if (!parallel) {
        for (const std::function<void()>& job : jobs) {
            job();
        }
        return;
    }
    SemaphoreHandle_t done = xSemaphoreCreateCounting(jobs.size(), 0);
    std::vector<Job> started(jobs.size());
    size_t running = 0;
    for (size_t i = 0; i < jobs.size(); i++) {
        started[i] = {&jobs[i], done};
        if (done != nullptr && i + 1 < jobs.size() &&
            xTaskCreate(
                [](void* arg) {
                    auto* job = static_cast<Job*>(arg);
                    (*job->work)();
                    xSemaphoreGive(job->done);
                    vTaskDelete(nullptr);
                },
                "fetch", kFetchTaskStackBytes, &started[i], kFetchTaskPriority, nullptr) == pdPASS) {
            running++;
        } else {
            jobs[i]();  // the last one, or no task to be had
        }
    }
    for (size_t i = 0; i < running; i++) {
        xSemaphoreTake(done, portMAX_DELAY);
    }
    if (done != nullptr) {
        vSemaphoreDelete(done);
    }
}

// Fetches every configured calendar into one EventCollector. nullopt if
// calendars are configured but none could be fetched -- an empty list would
// wrongly read as "nothing coming up". Logs the slot number, never the URL,
// since the URL is a secret. Keeps track of when each calendar started
// failing; `stale` says whether one has failed long enough to show
// (run_policy::calendarStale).
//
// Calendars on one host go back to back over one connection
// (calendar_fetch::Session); hosts are split between up to kFetchWorkers
// fetching at once, each into a collector of its own, absorbed into one at
// the end.
std::optional<std::vector<ics::Occurrence>> fetchUpcomingEvents(const Settings& settings, bool& stale) {
    const int64_t now = time(nullptr);
    settings::CalendarFailures failures = settings::loadCalendarFailures();
    const settings::CalendarFailures before = failures;
    const ics::CollectorOptions options{
        .now = now,
        .displayUtcOffset = time_sync::kUtcOffsetSeconds,
        .maxResults = kMaxEvents,
    };

    // Configured slots grouped by host, the groups dealt to the workers
    // biggest first, each to the one with the fewest calendars so far.
    std::vector<std::vector<size_t>> groups;
    for (size_t slot = 0; slot < settings.icsUrls.size(); slot++) {
        if (settings.icsUrls[slot].empty()) {
            failures[slot] = 0;
            continue;
        }
        auto group = std::ranges::find_if(groups, [&](const std::vector<size_t>& g) {
            return hostOf(settings.icsUrls[g.front()]) == hostOf(settings.icsUrls[slot]);
        });
        if (group == groups.end()) {
            groups.push_back({slot});
        } else {
            group->push_back(slot);
        }
    }
    std::ranges::stable_sort(groups, std::greater{}, &std::vector<size_t>::size);
    std::vector<std::vector<size_t>> workers(std::min(groups.size(), kFetchWorkers));
    for (const std::vector<size_t>& group : groups) {
        auto& worker = *std::ranges::min_element(workers, {}, &std::vector<size_t>::size);
        worker.insert(worker.end(), group.begin(), group.end());
    }

    size_t lowestBefore = heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT);
    std::vector<ics::EventCollector> collectors(workers.size(), ics::EventCollector(options));
    std::array<esp_err_t, Settings::kMaxCalendars> results;
    results.fill(ESP_OK);
    std::vector<std::function<void()>> jobs;
    for (size_t w = 0; w < workers.size(); w++) {
        jobs.emplace_back([&, w] {
            calendar_fetch::Session session;
            for (size_t slot : workers[w]) {
                results[slot] = session.fetchLines(settings.icsUrls[slot].c_str(),
                                                   [&](std::string_view line) { collectors[w].onLine(line); });
                ESP_LOGI(kTag, "calendar %zu: %s", slot + 1, esp_err_to_name(results[slot]));
            }
        });
    }
    runTogether(jobs);

    size_t configured = 0;
    size_t fetched = 0;
    for (const std::vector<size_t>& worker : workers) {
        for (size_t slot : worker) {
            configured++;
            fetched += results[slot] == ESP_OK;
            if (results[slot] == ESP_OK) {
                failures[slot] = 0;
            } else if (failures[slot] == 0) {
                failures[slot] = static_cast<uint32_t>(now);
            }
        }
    }
    if (failures != before) {
        settings::saveCalendarFailures(failures);
    }
    stale = std::ranges::any_of(failures, [&](uint32_t since) { return run_policy::calendarStale(since, now); });
    if (stale) {
        ESP_LOGW(kTag, "a calendar hasn't come through for two days");
    }
    ESP_LOGI(kTag, "heap lowest since boot: %zu before fetching, %zu after", lowestBefore,
             heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT));
    if (configured > 0 && fetched == 0) {
        return std::nullopt;
    }

    ics::EventCollector collector(options);
    for (ics::EventCollector& c : collectors) {
        collector.absorb(std::move(c));
    }
    auto events = collector.takeResults();
    ESP_LOGI(kTag, "next %zu events:", events.size());
    for (const auto& e : events) {
        time_t start = static_cast<time_t>(e.start);
        struct tm local;
        localtime_r(&start, &local);  // TZ set at boot (time_sync::useLocalTimezone)
        char when[24];
        strftime(when, sizeof(when), e.allDay ? "%m/%d (all day)" : "%m/%d %H:%M", &local);
        ESP_LOGI(kTag, "  %-16s %s", when, e.summary.empty() ? "(no title)" : e.summary.c_str());
    }
    return events;
}

// Notes how long it took and the signal for the wake log.
void noteConnected(int64_t startedUs) {
    gRun.wifiMs = static_cast<uint16_t>(std::min<int64_t>((esp_timer_get_time() - startedUs) / 1000, 0xFFFE));
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        gRun.rssi = ap.rssi;
    }
}

// Connects to the saved WiFi and remembers it as working. Right after setup
// saved a network that doesn't connect, falls back to the last one that did
// and makes that the saved one again (`settings` follows); the setup page
// tells the user next time.
esp_err_t joinWifi(WifiManager& wifi, Settings& settings) {
    int64_t started = esp_timer_get_time();
    esp_err_t err = wifi.connect(settings.wifiSsid, settings.wifiPassword, kWifiConnectTimeoutMs);
    if (err == ESP_OK) {
        noteConnected(started);
        settings::rememberWorkingWifi({settings.wifiSsid, settings.wifiPassword});
        return ESP_OK;
    }
    auto working = settings::loadWorkingWifi();
    if (!gBoot.justConfigured || !working ||
        (working->ssid == settings.wifiSsid && working->password == settings.wifiPassword)) {
        return err;
    }
    ESP_LOGW(kTag, "the new WiFi didn't connect, trying the last one that worked");
    if (wifi.connect(working->ssid, working->password, kWifiConnectTimeoutMs) != ESP_OK) {
        return err;
    }
    noteConnected(started);
    ESP_LOGW(kTag, "back on the WiFi that worked");
    settings::revertWifi(settings.wifiSsid, *working);
    settings.wifiSsid = working->ssid;
    settings.wifiPassword = working->password;
    return ESP_OK;
}

// NTP, noting how far it moved a clock that was already running (the RTC
// across deep sleep): the 32.768kHz crystal's drift, for the wake log.
esp_err_t syncClock() {
    bool hadClock = time_sync::clockIsPlausible();
    struct timeval before;
    gettimeofday(&before, nullptr);
    int64_t startedUs = esp_timer_get_time();
    esp_err_t err = time_sync::sync(kNtpSyncTimeoutMs);
    if (err == ESP_OK && hadClock) {
        struct timeval after;
        gettimeofday(&after, nullptr);
        int64_t movedUs = (after.tv_sec - before.tv_sec) * 1000000LL + (after.tv_usec - before.tv_usec) -
                          (esp_timer_get_time() - startedUs);
        gRun.clockDriftMs = static_cast<int32_t>(std::clamp<int64_t>(movedUs / 1000, INT32_MIN + 1, INT32_MAX));
        ESP_LOGI(kTag, "NTP moved the clock by %ld ms", static_cast<long>(gRun.clockDriftMs));
    }
    return err;
}

// The date, if the clock is real (a restart keeps it, power loss doesn't).
std::optional<int64_t> plausibleNow() {
    if (time_sync::clockIsPlausible()) {
        return time(nullptr);
    }
    return std::nullopt;
}

// The calendar's colors, from the settings.
calendar_view::Theme themeFor(const Settings& settings) {
    return settings.theme == Settings::Theme::light ? calendar_view::Theme::light : calendar_view::Theme::dark;
}

// Privacy mode's layout plus a status icon, for when there's no calendar to
// show: offline (no weather, crossed-out WiFi), or no calendar for two days
// (weather, calendar with a cross).
void showWithoutCalendar(const Settings& settings, const std::optional<weather::Forecast>& forecast,
                         calendar_view::Status status, const char* what) {
    const FrameSize screen = screenFor(settings);
    std::vector<uint8_t> framebuffer(screen.framebufferSize());
    Canvas canvas(framebuffer, screen);
    PrivacyPhoto photo = pickPhoto(settings);
    status.lowBattery = gLowBattery;
    calendar_view::renderPrivate(canvas, plausibleNow(), time_sync::kUtcOffsetSeconds, forecast, photo.gray, status);
    auto overlay = grayOverlayFor(photo, forecast, status, {});
    ESP_LOGI(kTag, "showing the %s screen", what);
    if (show(framebuffer, overlay ? &*overlay : nullptr, settings.portrait)) {
        gBoot.offlineShown = true;
    }
}

void showOffline(const Settings& settings) { showWithoutCalendar(settings, std::nullopt, {.offline = true}, "offline"); }

// The calendar couldn't get online: the offline screen if it's due,
// otherwise the last calendar stays up.
void reportOffline(const Settings& settings) {
    gBoot.wifiFailures++;
    bool due = run_policy::offlineScreenDue(gBoot.justConfigured, gBoot.pressed, gBoot.wifiFailures);
    if (due && !gBoot.offlineShown) {
        showOffline(settings);
    }
    gRun.result = gBoot.offlineShown ? wake_log::Result::offlineShown : wake_log::Result::offlineKept;
}

bool gUpdateChecked = false;

// Checks for an update, once a run, and installs it (restarting into it)
// unless the battery is low or automatic updates are off; the check alone
// ends a fresh update's probation (see ota_update). Normally the last thing
// a successful online refresh does: the screen is already up to date, so a
// download costs nothing visible.
void checkForUpdate(const Settings& settings) {
    if (std::exchange(gUpdateChecked, true)) {
        return;
    }
    const char* skip = gLowBattery ? "battery low" : !settings.autoUpdate ? "automatic updates off" : nullptr;
    ota_update::checkAndInstall(std::string(CONFIG_GLANCE_OTA_RELEASE_URL) + "/" + board::kOtaManifest, skip);
}

// ...but as soon as the run is online when something might stop it before
// the end: a fresh update on probation, or a last run that crashed or
// failed. A calendar or forecast that trips the parser would otherwise
// stop every run before its update check, and keep out the fix.
void checkForUpdateEarlyIfAtRisk(const Settings& settings) {
    const bool crashed = run_policy::classifyReset(gRun.resetReason) == run_policy::ResetKind::crash;
    if (ota_update::onProbation() || crashed || gBoot.failedRuns > 0) {
        ESP_LOGI(kTag, "checking for an update first (%s)",
                 ota_update::onProbation() ? "fresh update" : crashed ? "crashed last time" : "last run failed");
        checkForUpdate(settings);
    }
}

}  // namespace

bool refreshPrivate(Settings& settings) {
    std::optional<weather::Forecast> forecast;
    bool online = false;
    // A press only switches what's shown: draw it at once, without going
    // online, when the clock can give the date. The daily refresh still goes
    // online (scheduleNext doesn't let this run stand in for it).
    const bool offlineByChoice = gBoot.pressed && time_sync::clockIsPlausible();
    if (offlineByChoice) {
        forecast = cachedForecast();
        ESP_LOGI(kTag, "privacy mode on a press: not going online (%s)",
                 forecast ? "this morning's weather" : "no weather from today");
    } else {
        WifiManager wifi;
        esp_err_t err = joinWifi(wifi, settings);
        if (err == ESP_OK) {
            err = syncClock();
            online = err == ESP_OK;
        }
        gBoot.wifiFailures = online ? 0 : gBoot.wifiFailures + 1;
        if (online) {
            checkForUpdateEarlyIfAtRisk(settings);
            forecast = fetchForecast(settings);
        } else {
            ESP_LOGE(kTag, "offline (%s), drawing privacy mode without weather", esp_err_to_name(err));
        }
    }

    const FrameSize screen = screenFor(settings);
    std::vector<uint8_t> framebuffer(screen.framebufferSize());
    Canvas canvas(framebuffer, screen);
    PrivacyPhoto photo = pickPhoto(settings);
    const calendar_view::Status status{.offline = !online && !offlineByChoice,
                                       .lowBattery = gLowBattery,
                                       .weatherError = online && weatherFailed(settings, forecast)};
    const std::string cornerQr = setup_page::cornerQrPayload(settings);
    calendar_view::renderPrivate(canvas, plausibleNow(), time_sync::kUtcOffsetSeconds, forecast, photo.gray, status,
                                 cornerQr);
    auto overlay = grayOverlayFor(photo, forecast, status, cornerQr);
    ESP_LOGI(kTag, "showing privacy mode%s", overlay ? " (4-gray)" : "");
    if (!show(framebuffer, overlay ? &*overlay : nullptr, settings.portrait)) {
        ESP_LOGE(kTag, "panel did not respond");
        gRun.result = wake_log::Result::panelFailed;
        return false;
    }
    gBoot.offlineShown = !online && !offlineByChoice;
    gRun.result = online            ? wake_log::Result::privacy
                  : offlineByChoice ? wake_log::Result::privacyCached
                                    : wake_log::Result::offlineShown;
    if (online) {
        checkForUpdate(settings);
    }
    return online || offlineByChoice;
}

bool refresh(Settings& settings) {
    WifiManager wifi;
    esp_err_t err = joinWifi(wifi, settings);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "WiFi failed (%s)", esp_err_to_name(err));
        reportOffline(settings);
        return false;
    }
    // TLS certificate checks and "today" both need a real clock. Without it
    // there's no internet to speak of: that's offline too.
    err = syncClock();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "NTP sync failed (%s)", esp_err_to_name(err));
        reportOffline(settings);
        return false;
    }
    gBoot.wifiFailures = 0;
    checkForUpdateEarlyIfAtRisk(settings);
    // The weather alongside the calendars: always another host.
    bool calendarStale = false;
    std::optional<std::vector<ics::Occurrence>> events;
    std::optional<weather::Forecast> forecast;
    const int64_t fetchStartUs = esp_timer_get_time();
    const std::function<void()> fetches[] = {
        [&] { forecast = fetchForecast(settings); },
        [&] { events = fetchUpcomingEvents(settings, calendarStale); },
    };
    runTogether(fetches);
    ESP_LOGI(kTag, "calendars and weather fetched in %lld ms", (esp_timer_get_time() - fetchStartUs) / 1000);
    if (!events && !calendarStale) {
        ESP_LOGE(kTag, "no calendar could be fetched, leaving the screen as is");
        gRun.result = wake_log::Result::fetchFailed;
        return false;
    }
    if (!events) {
        // Nothing to draw a calendar with, for two days now: say so rather
        // than leave an ever older calendar up.
        showWithoutCalendar(settings, forecast,
                            {.calendarError = true, .weatherError = weatherFailed(settings, forecast)}, "no-calendar");
        gRun.result = wake_log::Result::calendarError;
        return false;
    }

    const FrameSize screen = screenFor(settings);
    std::vector<uint8_t> framebuffer(screen.framebufferSize());
    Canvas canvas(framebuffer, screen);
    const calendar_view::Status status{.lowBattery = gLowBattery,
                                       .calendarError = calendarStale,
                                       .weatherError = weatherFailed(settings, forecast)};
    (settings.portrait ? calendar_view::renderPortrait : calendar_view::render)(
        canvas, time(nullptr), time_sync::kUtcOffsetSeconds, *events, forecast, status, themeFor(settings),
        settings.eventTimes);
    ESP_LOGI(kTag, "showing calendar%s", settings.portrait ? " (portrait)" : "");
    if (!show(framebuffer, nullptr, settings.portrait)) {
        ESP_LOGE(kTag, "panel did not respond, calendar not shown");
        gRun.result = wake_log::Result::panelFailed;
        return false;
    }
    ESP_LOGI(kTag, "calendar shown");
    gBoot.offlineShown = false;
    gRun.result = wake_log::Result::calendar;
    checkForUpdate(settings);
    return true;
}

}  // namespace glance
