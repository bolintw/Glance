#include <algorithm>
// Host-side tests for the setup page: form round trips, secrets, validation.
// Build and run: `make -C firmware/test/host`.

#include <cstdio>
#include <string>
#include <vector>

#include "setup_page.hpp"

namespace {

int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                \
        }                                                              \
    } while (0)

bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

bool hasError(const setup_page::FormResult& r, const std::string& part) {
    for (const std::string& e : r.errors) {
        if (contains(e, part)) {
            return true;
        }
    }
    return false;
}

Settings configured() {
    Settings s;
    s.wifiSsid = "Home \"5G\" <net>";
    s.wifiPassword = "secret-wifi-pass";
    s.icsUrls[0] = "https://calendar.google.com/calendar/ical/private-SECRET1/basic.ics";
    s.icsUrls[2] = "https://example.com/SECRET3.ics";
    s.cwaApiKey = "CWA-SECRET-KEY";
    s.weatherLocation = "新竹縣";
    return s;
}

void testUrlDecode() {
    CHECK(setup_page::urlDecode("a+b%20c") == "a b c");
    CHECK(setup_page::urlDecode("%E6%96%B0%e7%ab%b9") == "新竹");
    CHECK(setup_page::urlDecode("100%") == "100%");
    CHECK(setup_page::urlDecode("%4") == "%4");
    CHECK(setup_page::urlDecode("%zz") == "%zz");
    CHECK(setup_page::urlDecode("%2B%26%3D") == "+&=");
}

void testHtmlEscape() { CHECK(setup_page::htmlEscape("<a href=\"x\">&'") == "&lt;a href=&quot;x&quot;&gt;&amp;&#39;"); }

void testFormsNeverLeakSecrets() {
    std::vector<setup_page::Network> nearby = {{"Neighbor<1>", -60, false}};
    std::string wifi = setup_page::renderWifiForm(configured(), nearby, {});
    CHECK(!contains(wifi, "secret-wifi-pass"));
    CHECK(contains(wifi, "value=\"Home &quot;5G&quot; &lt;net&gt;\""));  // SSID is shown, escaped
    CHECK(contains(wifi, "data-ssid=\"Neighbor&lt;1&gt;\""));
    CHECK(contains(wifi, "已設定"));
    CHECK(!contains(wifi, "ics1"));  // the WiFi step is only WiFi

    std::string html = setup_page::renderForm(configured(), nearby, {});
    CHECK(!contains(html, "SECRET1"));
    CHECK(!contains(html, "SECRET3"));
    CHECK(!contains(html, "CWA-SECRET-KEY"));
    CHECK(!contains(html, "secret-wifi-pass"));
    CHECK(contains(html, "value=\"Home &quot;5G&quot; &lt;net&gt;\""));  // WiFi can change here too
    CHECK(contains(html, "data-ssid=\"Neighbor&lt;1&gt;\""));
    CHECK(contains(html, ">calendar.google.com<"));  // which calendar it is, without its secret path
    CHECK(contains(html, ">example.com<"));
    CHECK(contains(html, "<option selected>新竹縣</option>"));
    CHECK(contains(html, "name=\"ics1_remove\""));   // set slots can be removed
    CHECK(!contains(html, "name=\"ics2_remove\""));  // empty ones can't
    CHECK(contains(html, "name=\"cwa_key_remove\""));
    CHECK(contains(html, "已設定"));

    std::vector<std::string> errors = {"bad <thing>"};
    CHECK(contains(setup_page::renderForm(Settings{}, {}, errors), "bad &lt;thing&gt;"));
    CHECK(contains(setup_page::renderWifiForm(Settings{}, {}, errors), "bad &lt;thing&gt;"));
}

void testBlankSecretsAreKept() {
    auto w = setup_page::applyWifiForm(configured(), "ssid=Home+%225G%22+%3Cnet%3E&wifi_pass=");
    CHECK(w.errors.empty());
    CHECK(w.settings.wifiPassword == "secret-wifi-pass");
    auto r = setup_page::applyForm(configured(), "ics1=&ics2=&ics3=&ics4=&ics5=&location=%E6%96%B0%E7%AB%B9%E7%B8%A3&cwa_key=");
    CHECK(r.errors.empty());
    CHECK(r.settings.icsUrls[0] == configured().icsUrls[0]);
    CHECK(r.settings.icsUrls[2] == configured().icsUrls[2]);
    CHECK(r.settings.cwaApiKey == "CWA-SECRET-KEY");
    CHECK(r.settings.weatherLocation == "新竹縣");
}

void testWifiStepKeepsToWifi() {
    // Even if a request carries the home-network form's fields, they're ignored.
    auto w = setup_page::applyWifiForm(configured(), "ssid=Office&ics1=https%3A%2F%2Fevil.example%2F&cwa_key=X");
    CHECK(w.settings.icsUrls[0] == configured().icsUrls[0]);
    CHECK(w.settings.cwaApiKey == "CWA-SECRET-KEY");
}

void testHomeFormChangesWifi() {
    auto r = setup_page::applyForm(configured(), "ssid=Office&wifi_pass=officepass&ics1=");
    CHECK(r.errors.empty());
    CHECK(r.settings.wifiSsid == "Office");
    CHECK(r.settings.wifiPassword == "officepass");
    CHECK(r.settings.icsUrls[0] == configured().icsUrls[0]);
    auto untouched = setup_page::applyForm(configured(), "ics1=");  // no WiFi fields at all
    CHECK(untouched.settings.wifiSsid == configured().wifiSsid);
    CHECK(untouched.settings.wifiPassword == "secret-wifi-pass");
    CHECK(hasError(setup_page::applyForm(configured(), "ssid=&ics1="), "網路名稱"));
}

void testNewNetworkDropsOldPassword() {
    for (auto apply : {setup_page::applyWifiForm, setup_page::applyForm}) {
        auto open = apply(configured(), "ssid=Cafe&wifi_pass=");
        CHECK(open.errors.empty());
        CHECK(open.settings.wifiPassword.empty());  // blank on a new network: open network
        auto same = apply(configured(), "ssid=Home+%225G%22+%3Cnet%3E&wifi_pass=");
        CHECK(same.settings.wifiPassword == "secret-wifi-pass");  // same network: kept
    }
}

void testReplaceAndRemove() {
    auto w = setup_page::applyWifiForm(configured(), "ssid=+Office+&wifi_pass=new+pass+");
    CHECK(w.errors.empty());
    CHECK(w.settings.wifiSsid == "Office");         // trimmed
    CHECK(w.settings.wifiPassword == "new pass ");  // passwords kept as typed

    auto r = setup_page::applyForm(configured(),
                                   "ics1=+webcal%3A%2F%2Fexample.com%2Fa.ics+"
                                   "&ics2=https%3A%2F%2Fexample.com%2Fb.ics&ics3=&ics3_remove=on"
                                   "&location=&cwa_key=&cwa_key_remove=on");
    CHECK(r.errors.empty());
    CHECK(r.settings.icsUrls[0] == "https://example.com/a.ics");  // webcal -> https, trimmed
    CHECK(r.settings.icsUrls[1] == "https://example.com/b.ics");
    CHECK(r.settings.icsUrls[2].empty());               // removed
    CHECK(r.settings.cwaApiKey.empty());
    CHECK(r.settings.weatherLocation.empty());          // weather off

    // A new value wins over a ticked remove box.
    auto both = setup_page::applyForm(configured(), "ics1=https%3A%2F%2Fnew.example%2F&ics1_remove=on");
    CHECK(both.settings.icsUrls[0] == "https://new.example/");
}

void testValidation() {
    Settings empty;
    auto w = setup_page::applyWifiForm(empty, "ssid=&wifi_pass=short");
    CHECK(hasError(w, "網路名稱"));
    CHECK(hasError(w, "8 到 63"));
    auto open = setup_page::applyWifiForm(empty, "ssid=Home&wifi_pass=");
    CHECK(open.errors.empty());  // open network: no password is fine, and no calendar needed yet
    std::string longSsid(33, 'a');
    CHECK(hasError(setup_page::applyWifiForm(configured(), "ssid=" + longSsid), "太長"));

    auto r = setup_page::applyForm(empty, "ics1=ftp%3A%2F%2Fx&location=Tokyo");
    CHECK(hasError(r, "行事曆 1 不是網址"));
    CHECK(hasError(r, "縣市"));
    CHECK(setup_page::applyForm(empty, "ics1=").errors.empty());  // no calendars: a photo frame
    auto none = setup_page::applyForm(configured(), "ics1_remove=on&ics3_remove=on");
    CHECK(none.errors.empty());
    CHECK(none.settings.icsUrls[0].empty() && none.settings.icsUrls[2].empty());
}

// Things pasted into the wrong field get told apart, in words a person can act on.
void testFriendlyHints() {
    const std::string loc = "&location=%E6%96%B0%E7%AB%B9%E7%B8%A3";
    // A calendar URL in the CWA key field (what happened on board B).
    auto url = setup_page::applyForm(configured(), "cwa_key=webcal%3A%2F%2Fp145-caldav.icloud.com%2Fpublished%2F2%2Fx" + loc);
    CHECK(hasError(url, "授權碼欄位填的是網址"));
    CHECK(hasError(setup_page::applyForm(configured(), "cwa_key=12345" + loc), "授權碼格式不對"));
    CHECK(hasError(setup_page::applyForm(configured(), "cwa_key=CWA-12+34" + loc), "授權碼格式不對"));
    auto good = setup_page::applyForm(configured(), "cwa_key=+CWA-1A2B3C4D-5E6F-7A8B-9C0D-1E2F3A4B5C6D+" + loc);
    CHECK(good.errors.empty());
    CHECK(good.settings.cwaApiKey == "CWA-1A2B3C4D-5E6F-7A8B-9C0D-1E2F3A4B5C6D");
    // Keys from before the 2023 rename start CWB- and still work.
    CHECK(setup_page::applyForm(configured(), "cwa_key=CWB-1A2B3C4D-5E6F-7A8B-9C0D-1E2F3A4B5C6D" + loc).errors.empty());
    // A key with no county: no weather would show.
    CHECK(hasError(setup_page::applyForm(configured(), "location="), "請選擇縣市"));

    // The CWA key in a calendar field.
    CHECK(hasError(setup_page::applyForm(configured(), "ics2=CWA-1A2B3C4D-5E6F"), "行事曆 2 填的是氣象署授權碼"));
    // Calendars' web pages instead of their iCal addresses.
    CHECK(hasError(setup_page::applyForm(configured(),
                                         "ics2=https%3A%2F%2Fcalendar.google.com%2Fcalendar%2Fu%2F0%3Fcid%3Dabc"),
                   "iCal 格式的私人網址"));
    CHECK(hasError(setup_page::applyForm(configured(), "ics2=https%3A%2F%2Fwww.icloud.com%2Fcalendar%2Fshare%2Fx"),
                   "公開行事曆"));
    // The real thing passes: Google's iCal address, iCloud's webcal://.
    CHECK(setup_page::applyForm(configured(), "ics2=webcal%3A%2F%2Fp145-caldav.icloud.com%2Fpublished%2F2%2Fx")
              .errors.empty());
    CHECK(setup_page::applyForm(configured(), "").errors.empty());  // configured() holds Google's iCal address
}

void testRevertNoticeAndReset() {
    std::string home = setup_page::renderForm(configured(), {}, {}, "Cafe <5G>");
    CHECK(contains(home, "上次改的「Cafe &lt;5G&gt;」連不上，已改回「Home &quot;5G&quot; &lt;net&gt;」"));
    CHECK(contains(setup_page::renderWifiForm(configured(), {}, {}, "Cafe"), "上次改的「Cafe」"));
    CHECK(!contains(setup_page::renderForm(configured(), {}, {}), "上次改的"));
    for (const std::string& page : {home, setup_page::renderWifiForm(configured(), {}, {})}) {
        CHECK(contains(page, "href=\"/reset\""));  // only to the confirmation page
        CHECK(!contains(page, "name=\"confirm\""));
    }
    std::string confirmPage = setup_page::renderResetConfirm();
    CHECK(contains(confirmPage, "method=\"post\" action=\"/reset\""));
    CHECK(contains(confirmPage, "name=\"confirm\" value=\"yes\""));
    CHECK(contains(confirmPage, "href=\"/\""));
    CHECK(setup_page::confirmsReset("confirm=yes"));
    CHECK(!setup_page::confirmsReset(""));
    CHECK(!setup_page::confirmsReset("confirm=no"));
}

void testDeviceStatus() {
    setup_page::DeviceStatus status;
    status.utcOffset = 8 * 3600;
    std::string none = setup_page::renderForm(configured(), {}, {}, {}, &status);
    CHECK(contains(none, "class=\"tiles\""));
    CHECK(contains(none, "還沒有紀錄"));
    CHECK(contains(none, "沒有讀到"));
    CHECK(contains(none, "最近 7 天沒有異常"));
    CHECK(!contains(none, "韌體版本"));  // no version given, no line
    CHECK(!contains(none, "data-photos=\"total\""));  // photo counts unknown
    CHECK(!contains(setup_page::renderForm(configured(), {}, {}), "class=\"tiles\""));  // no status, no tiles

    wake_log::Entry battery;
    battery.millivolts = 3987;
    battery.soc256 = 82 * 256 + 100;
    status.health.lastGoodRefresh = 1791414000;  // 2026-10-07 23:00 UTC = 10/08 07:00 in Taiwan
    status.health.latestBattery = battery;
    status.health.crashes = 2;
    status.health.failedRuns = 5;
    status.health.highVoltage = 3;
    status.health.highestMillivolts = 4490;
    status.calendarFailingSince[2] = 1791039600;  // 10/03 15:00 UTC = 10/03 23:00
    status.calendarFailingSince[1] = 1791039600;  // an empty slot: nothing to say
    status.firmwareVersion = "v0.2.4";
    status.landscapePhotos = 3;
    status.portraitPhotos = 1;
    std::string html = setup_page::renderForm(configured(), {}, {}, {}, &status);
    CHECK(contains(html, "韌體版本：v0.2.4"));
    CHECK(contains(html, "v0.2.4 · 10/08 07:00 更新過"));
    CHECK(contains(html, "82<span>%</span>") && contains(html, "3.99V"));
    CHECK(contains(html, "行事曆 3：從 10/03 起抓不到"));
    CHECK(!contains(html, "行事曆 2：從"));
    CHECK(contains(html, "10/03 起抓不到</span>"));  // on the calendar itself too
    CHECK(!contains(html, "行事曆 1：從"));
    CHECK(contains(html, "電池電壓偏高：最高 4.49V（3 次）"));
    CHECK(contains(html, "最近 7 天：當機重開 2 次、更新失敗 5 次（含重試）"));
    CHECK(contains(html, "class=\"dot w\""));
    CHECK(contains(html, "data-photos=\"total\">4<"));
    CHECK(contains(html, "開發版"));  // not a release: no update check
    CHECK(!contains(html, "data-a=\"check\""));
    status.releaseBuild = true;
    CHECK(contains(setup_page::renderForm(configured(), {}, {}, {}, &status), "data-a=\"check\""));
}

void testWifiQrPayload() {
    CHECK(setup_page::wifiQrPayload("Glance-AB12", "abcd2345") == "WIFI:T:WPA;S:Glance-AB12;P:abcd2345;;");
    // Every special character gets a backslash; the password here is p:q\"
    CHECK(setup_page::wifiQrPayload("a;b,c", R"(p:q\")") == R"(WIFI:T:WPA;S:a\;b\,c;P:p\:q\\\";;)");
    CHECK(setup_page::wifiQrPayload("Cafe", "") == "WIFI:T:nopass;S:Cafe;;");  // an open network
}

void testGuestWifiAndOrientation() {
    using CornerQr = Settings::CornerQr;
    std::string home = setup_page::renderForm(configured(), {}, {});
    CHECK(contains(home, "value=\"off\" checked"));
    CHECK(contains(home, "name=\"upside_down\">"));  // unchecked

    auto own = setup_page::applyForm(configured(), "display=1&guest_wifi=own&guest_ssid=&guest_pass=&upside_down=on");
    CHECK(own.errors.empty());
    CHECK(own.settings.cornerQr == CornerQr::own);
    CHECK(own.settings.panelFlipped);  // 上下顛倒
    CHECK(setup_page::cornerQrPayload(own.settings) == R"(WIFI:T:WPA;S:Home \"5G\" <net>;P:secret-wifi-pass;;)");
    std::string ownPage = setup_page::renderForm(own.settings, {}, {});
    CHECK(contains(ownPage, "value=\"own\" checked"));
    CHECK(contains(ownPage, "name=\"upside_down\" checked"));

    auto other = setup_page::applyForm(configured(), "display=1&guest_wifi=other&guest_ssid=+Guest+&guest_pass=welcome-2026");
    CHECK(other.errors.empty());
    CHECK(!other.settings.panelFlipped);  // no checkbox sent: unchecked, the default way up
    CHECK(setup_page::cornerQrPayload(other.settings) == "WIFI:T:WPA;S:Guest;P:welcome-2026;;");
    CHECK(!contains(setup_page::renderForm(other.settings, {}, {}), "welcome-2026"));  // a secret, never shown
    auto kept = setup_page::applyForm(other.settings, "display=1&guest_wifi=other&guest_ssid=Guest&guest_pass=");
    CHECK(kept.settings.guestPassword == "welcome-2026");
    auto renamed = setup_page::applyForm(other.settings, "display=1&guest_wifi=other&guest_ssid=Guest2&guest_pass=");
    CHECK(renamed.settings.guestPassword.empty());  // a new network: the old password is no use
    auto removed = setup_page::applyForm(other.settings, "display=1&guest_wifi=other&guest_ssid=Guest&guest_pass_remove=on");
    CHECK(setup_page::cornerQrPayload(removed.settings) == "WIFI:T:nopass;S:Guest;;");
    auto off = setup_page::applyForm(other.settings, "display=1&guest_wifi=off&guest_ssid=Guest");
    CHECK(setup_page::cornerQrPayload(off.settings).empty());
    CHECK(off.settings.guestPassword == "welcome-2026");  // kept for when it's switched back on

    CHECK(hasError(setup_page::applyForm(configured(), "display=1&guest_wifi=other&guest_ssid="), "訪客 WiFi"));
    CHECK(hasError(setup_page::applyForm(configured(), "display=1&guest_wifi=other&guest_ssid=G&guest_pass=short"),
                   "8 到 63"));
    auto untouched = setup_page::applyForm(own.settings, "ics1=");  // no display fields at all
    CHECK(untouched.settings.panelFlipped && untouched.settings.cornerQr == CornerQr::own);
}

void testCornerText() {
    using CornerQr = Settings::CornerQr;
    std::string home = setup_page::renderForm(configured(), {}, {});
    CHECK(contains(home, "value=\"text\">"));  // offered, not chosen
    CHECK(contains(home, "name=\"qr_text\""));

    auto rick = setup_page::applyForm(configured(), "display=1&guest_wifi=text&qr_text=+https%3A%2F%2Fyoutu.be%2FdQw4w9WgXcQ+");
    CHECK(rick.errors.empty());
    CHECK(rick.settings.cornerQr == CornerQr::text);
    CHECK(setup_page::cornerQrPayload(rick.settings) == "https://youtu.be/dQw4w9WgXcQ");  // trimmed
    std::string page = setup_page::renderForm(rick.settings, {}, {});
    CHECK(contains(page, "value=\"text\" checked") && contains(page, "value=\"https://youtu.be/dQw4w9WgXcQ\""));
    auto escaped = setup_page::applyForm(configured(), "display=1&guest_wifi=text&qr_text=%22%3E%3Cb%3E");
    CHECK(contains(setup_page::renderForm(escaped.settings, {}, {}), "value=\"&quot;&gt;&lt;b&gt;\""));

    // Switched to a WiFi, the text stays for next time but isn't shown.
    auto wifi = setup_page::applyForm(rick.settings, "display=1&guest_wifi=own&qr_text=https%3A%2F%2Fyoutu.be%2FdQw4w9WgXcQ");
    CHECK(wifi.settings.cornerText == "https://youtu.be/dQw4w9WgXcQ" && contains(setup_page::cornerQrPayload(wifi.settings), "WIFI:"));

    CHECK(hasError(setup_page::applyForm(configured(), "display=1&guest_wifi=text&qr_text="), "網址或文字"));
    std::string longText = "display=1&guest_wifi=text&qr_text=" + std::string(101, 'a');
    CHECK(hasError(setup_page::applyForm(configured(), longText), "太長"));
    CHECK(setup_page::applyForm(configured(), "display=1&guest_wifi=text&qr_text=" + std::string(100, 'a')).errors.empty());
}

void testThemeOrientationAndPhotos() {
    using Theme = Settings::Theme;
    std::string home = setup_page::renderForm(configured(), {}, {});
    CHECK(contains(home, "value=\"dark\" checked"));
    CHECK(contains(home, "value=\"landscape\" checked"));         // on its side by default
    CHECK(contains(home, "name=\"builtin_photos\"") &&
          !contains(home, "name=\"builtin_photos\" checked"));    // uploads only, by default
    auto changed =
        setup_page::applyForm(configured(), "display=1&theme=light&orientation=portrait&builtin_photos=on");
    CHECK(changed.errors.empty() && changed.settings.theme == Theme::light && changed.settings.portrait &&
          changed.settings.builtInPhotos);
    std::string page = setup_page::renderForm(changed.settings, {}, {});
    CHECK(contains(page, "value=\"light\" checked") && contains(page, "value=\"portrait\" checked") &&
          contains(page, "name=\"builtin_photos\" checked"));
    auto back = setup_page::applyForm(changed.settings, "display=1&theme=dark&orientation=landscape");
    CHECK(back.settings.theme == Theme::dark && !back.settings.portrait &&
          !back.settings.builtInPhotos);  // unchecked box: off
    auto untouched = setup_page::applyForm(changed.settings, "ics1=");  // no display fields at all
    CHECK(untouched.settings.theme == Theme::light && untouched.settings.portrait && untouched.settings.builtInPhotos);

    // Event times: off by default, a box in 畫面, kept when the form has no display fields.
    CHECK(contains(home, "name=\"event_times\"") && !contains(home, "name=\"event_times\" checked"));
    auto times = setup_page::applyForm(configured(), "display=1&event_times=on");
    CHECK(times.errors.empty() && times.settings.eventTimes);
    CHECK(contains(setup_page::renderForm(times.settings, {}, {}), "name=\"event_times\" checked"));
    CHECK(!setup_page::applyForm(times.settings, "display=1").settings.eventTimes);  // unchecked box: off
    CHECK(setup_page::applyForm(times.settings, "ics1=").settings.eventTimes);       // no display fields: kept
}

void testRefreshTimes() {
    std::string home = setup_page::renderForm(configured(), {}, {});
    CHECK(contains(home, "<option value=\"420\" selected>07:00</option>"));  // the default
    CHECK(contains(home, "<option value=\"none\" selected>不更新</option>"));
    CHECK(contains(home, "<option value=\"1410\">23:30</option>"));

    auto twice = setup_page::applyForm(configured(), "display=1&refresh_1=390&refresh_2=1170");
    CHECK(twice.errors.empty());
    CHECK(twice.settings.refreshMinutes == 390 && twice.settings.secondRefreshMinutes == 1170);
    CHECK(contains(setup_page::renderForm(twice.settings, {}, {}), "<option value=\"1170\" selected>19:30</option>"));
    auto once = setup_page::applyForm(twice.settings, "display=1&refresh_1=390&refresh_2=none");
    CHECK(once.errors.empty() && once.settings.secondRefreshMinutes == Settings::kNoRefresh);

    CHECK(hasError(setup_page::applyForm(configured(), "display=1&refresh_1=420&refresh_2=540"), "3 小時"));
    CHECK(setup_page::applyForm(configured(), "display=1&refresh_1=420&refresh_2=600").errors.empty());  // exactly 3 h
    // Round the clock: 23:00 and 01:00 are two hours apart.
    CHECK(hasError(setup_page::applyForm(configured(), "display=1&refresh_1=1380&refresh_2=60"), "3 小時"));
    for (const char* bad : {"refresh_1=none", "refresh_1=425", "refresh_1=1440", "refresh_1=-30", "refresh_1=7%3A00"}) {
        CHECK(hasError(setup_page::applyForm(configured(), std::string("display=1&") + bad), "更新時間"));
    }
}

void testAccessPointPassword() {
    uint32_t next = 0;
    std::string p = setup_page::makeAccessPointPassword([&] { return next++; });
    CHECK(p == "abcdefgh");
    std::string q = setup_page::makeAccessPointPassword([] { return 0xFFFFFFFFu; });
    CHECK(q.size() == 8);
    for (char c : q) {
        CHECK(c != '0' && c != 'o' && c != '1' && c != 'l' && c != 'i');
    }
}

}  // namespace

void testPhotosPage() {
    std::vector<setup_page::StoredPhoto> photos = {{0, 800, 480}, {3, 480, 800}};
    CHECK(setup_page::photosListJson(photos, 20, 800, 480, true, true, 0, 3) ==
          R"({"max":20,"width":800,"height":480,"builtIn":true,"sequential":true,"current":0,"next":3,"photos":[{"slot":0,"width":800,"height":480},)"
          R"({"slot":3,"width":480,"height":800}]})");
    CHECK(setup_page::photosListJson({}, 20, 480, 800, false) ==
          R"({"max":20,"width":480,"height":800,"builtIn":false,"sequential":false,"current":-1,"next":-1,"photos":[]})");

    // POST /photos/order parser
    auto both = setup_page::parsePhotoOrder("mode=sequential&order=3%2C0%2C5");
    CHECK(both && both->sequential && *both->sequential == true && both->order &&
          *both->order == (std::vector<int>{3, 0, 5}));
    auto shuffleOnly = setup_page::parsePhotoOrder("mode=shuffle");
    CHECK(shuffleOnly && shuffleOnly->sequential && *shuffleOnly->sequential == false && !shuffleOnly->order);
    auto orderOnly = setup_page::parsePhotoOrder("order=2,1");
    CHECK(orderOnly && !orderOnly->sequential && orderOnly->order && *orderOnly->order == (std::vector<int>{2, 1}));
    auto clearOrder = setup_page::parsePhotoOrder("order=");
    CHECK(clearOrder && clearOrder->order && clearOrder->order->empty());
    CHECK(!setup_page::parsePhotoOrder(""));
    CHECK(!setup_page::parsePhotoOrder("mode=invalid"));
    CHECK(!setup_page::parsePhotoOrder("order=1,abc"));
    CHECK(!setup_page::parsePhotoOrder("order=-1"));

    // POST /photos/<slot>/<action> URI parser
    auto del = setup_page::parsePhotoActionUri("/photos/4/delete");
    CHECK(del.slot == 4 && del.action == setup_page::PhotoAction::del);
    auto next = setup_page::parsePhotoActionUri("/photos/12/next?t=abc");
    CHECK(next.slot == 12 && next.action == setup_page::PhotoAction::setNext);
    CHECK(setup_page::parsePhotoActionUri("/photos/4/unknown").action == setup_page::PhotoAction::none);
    CHECK(setup_page::parsePhotoActionUri("/photos/abc/delete").action == setup_page::PhotoAction::none);
    CHECK(setup_page::parsePhotoActionUri("/photos/4").action == setup_page::PhotoAction::none);

    std::string script(setup_page::photosScript());
    CHECK(contains(script, "fetch('/photos/list')"));
    CHECK(contains(script, "fetch('/photos/add'"));
    CHECK(contains(script, "fetch('/photos/order'"));
    CHECK(contains(script, "/next"));
    CHECK(contains(script, "// --- dither begin ---") && contains(script, "// --- dither end ---"));
    std::string form = setup_page::renderForm(Settings{}, {}, {});
    CHECK(contains(form, "href=\"#photos\"") && contains(form, "id=\"v-photos\""));
    CHECK(contains(form, "id=\"mode-shuffle\"") && contains(form, "id=\"mode-seq\"") && contains(form, "id=\"nowplaying\""));
    CHECK(contains(form, "id=\"file\"") && contains(form, "id=\"upload\""));  // what photosScript drives
    CHECK(contains(form, "'/photos.js'"));
    CHECK(contains(form, "href=\"/log.csv\""));
}

void testAutoUpdate() {
    std::string home = setup_page::renderForm(configured(), {}, {});
    CHECK(contains(home, "name=\"auto_update\" checked"));  // on by default
    auto off = setup_page::applyForm(configured(), "display=1");
    CHECK(off.errors.empty() && !off.settings.autoUpdate);  // unchecked box: off
    CHECK(contains(setup_page::renderForm(off.settings, {}, {}), "name=\"auto_update\">"));
    CHECK(contains(setup_page::renderForm(off.settings, {}, {}), "手動更新"));
    auto on = setup_page::applyForm(off.settings, "display=1&auto_update=on");
    CHECK(on.settings.autoUpdate);
    CHECK(!setup_page::applyForm(off.settings, "ics1=").settings.autoUpdate);  // no display fields: kept

    // 離開設定: the save button's other face (the page script switches it),
    // and the page after it.
    CHECK(contains(home, "id=\"save\"") && contains(home, "/exit"));
    const std::string left = setup_page::renderLeft();
    CHECK(contains(left, "已離開設定") && contains(left, "這頁可以關了"));
    CHECK(contains(left, "按住約 5 秒再放開") && contains(left, "按住約 20 秒再放開"));  // the button, as after saving

    // The button, told where a new owner will see it: after saving, and in 進階.
    const std::string saved = setup_page::renderSaved(false, "Home");
    CHECK(contains(saved, "按住約 5 秒再放開") && contains(saved, "按住約 20 秒再放開") && contains(saved, "這頁可以關了"));
    CHECK(!contains(setup_page::renderSaved(true, "Home"), "按住約 5 秒"));  // the WiFi step: rejoin first
    CHECK(contains(home, "按住約 5 秒再放開"));

    CHECK(setup_page::updateJson("v0.6.0", "v0.6.1", true) ==
          R"({"current":"v0.6.0","latest":"v0.6.1","installable":true})");
    CHECK(setup_page::errorJson("連不上 \"GitHub\"") == R"({"error":"連不上 \"GitHub\""})");
}

void testWifiStepPage() {
    std::vector<setup_page::Network> nearby = {{"Home", -50, false}, {"Cafe", -80, true}};
    std::string first = setup_page::renderWifiForm(Settings{}, nearby, {});
    CHECK(contains(first, "第一次設定") && contains(first, "class=\"steps\""));
    CHECK(contains(first, "data-ssid=\"Home\">"));                       // needs a password
    CHECK(contains(first, "data-ssid=\"Cafe\" data-open=\"1\">"));     // doesn't
    CHECK(contains(first, "<i class=\"on\"></i><i class=\"on\"></i><i class=\"on\"></i><i class=\"on\"></i>"));
    CHECK(contains(first, "name=\"ssid\"") && contains(first, "name=\"wifi_pass\""));
    CHECK(!contains(first, "placeholder=\"已設定"));
    CHECK(!contains(setup_page::renderWifiForm(configured(), nearby, {}), "class=\"steps\""));  // not the first time
    CHECK(contains(setup_page::renderWifiForm(Settings{}, {}, {}), "附近沒有找到"));

    std::string saved = setup_page::renderSaved(true, "Home <5G>");
    CHECK(contains(saved, "正在連上「Home &lt;5G&gt;」") && contains(saved, "QR code"));
    CHECK(contains(setup_page::renderSaved(false, ""), "已儲存"));
    CHECK(contains(setup_page::renderDenied(), "QR code"));
}

// The access point's 其他設定: the screen settings, the wake log and
// erasing, for a device away from its network.
void testAccessPointScreenSettings() {
    std::vector<setup_page::Network> nearby = {{"Home", -50, false}};
    const std::string link = std::string("href=\"") + setup_page::kScreenSettingsPath + "\"";
    CHECK(contains(setup_page::renderWifiForm(configured(), nearby, {}), link));
    CHECK(!contains(setup_page::renderWifiForm(Settings{}, nearby, {}), link));  // a first setup: WiFi first

    std::string page = setup_page::renderScreenForm(configured(), {});
    CHECK(contains(page, "name=\"screen\"") && contains(page, "name=\"upside_down\"") &&
          contains(page, "name=\"orientation\"") && contains(page, "name=\"theme\"") &&
          contains(page, "name=\"event_times\"") && contains(page, "name=\"refresh_1\"") &&
          contains(page, "name=\"refresh_2\""));
    CHECK(contains(page, "/log.csv") && contains(page, "清除所有資料"));
    // Nothing that needs the internet, nor the photos.
    CHECK(!contains(page, "name=\"ics1\"") && !contains(page, "cwa_key") && !contains(page, "photos.js") &&
          !contains(page, "name=\"auto_update\""));
    CHECK(!contains(page, "secret-wifi-pass") && !contains(page, "CWA-SECRET-KEY"));

    // Saving it changes those alone: switches it doesn't show stay as they are.
    Settings before = configured();
    before.autoUpdate = true;
    before.builtInPhotos = true;
    bool screen = false;
    auto saved = setup_page::applyAccessPointForm(
        before, "screen=1&orientation=portrait&upside_down=on&theme=light&refresh_1=480&refresh_2=1260&ics1=", &screen);
    CHECK(screen && saved.errors.empty());
    CHECK(saved.settings.portrait && saved.settings.panelFlipped && saved.settings.theme == Settings::Theme::light);
    CHECK(saved.settings.refreshMinutes == 480 && saved.settings.secondRefreshMinutes == 1260);
    CHECK(!saved.settings.eventTimes);  // shown, unchecked: off
    CHECK(saved.settings.autoUpdate && saved.settings.builtInPhotos);
    CHECK(saved.settings.icsUrls == before.icsUrls && saved.settings.wifiSsid == before.wifiSsid);
    CHECK(hasError(setup_page::applyScreenForm(before, "screen=1&refresh_1=480&refresh_2=540"), "3 小時"));
    CHECK(contains(setup_page::renderScreenForm(before, std::vector<std::string>{"壞掉"}), "壞掉"));

    // The WiFi form is still the WiFi form.
    auto wifiOnly = setup_page::applyAccessPointForm(configured(), "ssid=Office&ics1=https%3A%2F%2Fevil.example%2F", &screen);
    CHECK(!screen && wifiOnly.settings.wifiSsid == "Office");
    CHECK(wifiOnly.settings.icsUrls[0] == configured().icsUrls[0]);
}

// Once the page has loaded, the iPhone's own probe is told it's online;
// the page's window, loading the same address, still gets the form.
void testProbeAnswers() {
    const char* system = "CaptiveNetworkSupport-481.120.2 wispr";
    const char* browser = "Mozilla/5.0 (iPhone; CPU iPhone OS 18_7 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Mobile/15E148";
    CHECK(setup_page::isApplesProbe("/hotspot-detect.html", system));
    CHECK(setup_page::isApplesProbe("/library/test/success.html?x", system));
    CHECK(!setup_page::isApplesProbe("/hotspot-detect.html", browser));
    CHECK(!setup_page::isApplesProbe("/hotspot-detect.html", ""));
    CHECK(!setup_page::isApplesProbe("/", system));
    CHECK(!setup_page::isApplesProbe("/generate_204", system));  // Android's: left alone
    CHECK(setup_page::kSuccessPage.find("<TITLE>Success</TITLE>") != std::string_view::npos);
}

// Streamed pages (what the device sends, a few KB at a time) are the same
// as whole ones, and no piece but the long constant ones is big.
void testStreamedPages() {
    Settings s;
    s.wifiSsid = "Home";
    s.icsUrls[0] = "https://example.com/a.ics";
    const setup_page::Network nearby[] = {{"Home", -50, false}, {"Cafe", -70, true}};
    const setup_page::DeviceStatus status;
    std::string streamed;
    size_t pieces = 0, largest = 0;
    setup_page::Html html([&](std::string_view part) {
        streamed += part;
        pieces++;
        largest = std::max(largest, part.size());
    });
    setup_page::renderForm(html, s, nearby, {}, {}, &status);
    html.flush();
    CHECK(streamed == setup_page::renderForm(s, nearby, {}, {}, &status));
    CHECK(pieces > 10);
    CHECK(largest < 16 * 1024);  // the style sheet, the biggest constant part

    std::string wifi;
    setup_page::Html wifiHtml([&](std::string_view part) { wifi += part; });
    setup_page::renderWifiForm(wifiHtml, Settings{}, nearby, {});
    wifiHtml.flush();
    CHECK(wifi == setup_page::renderWifiForm(Settings{}, nearby, {}));
}

int main() {
    testUrlDecode();
    testHtmlEscape();
    testFormsNeverLeakSecrets();
    testBlankSecretsAreKept();
    testRevertNoticeAndReset();
    testDeviceStatus();
    testWifiStepKeepsToWifi();
    testHomeFormChangesWifi();
    testNewNetworkDropsOldPassword();
    testReplaceAndRemove();
    testValidation();
    testFriendlyHints();
    testWifiQrPayload();
    testGuestWifiAndOrientation();
    testRefreshTimes();
    testThemeOrientationAndPhotos();
    testCornerText();
    testAccessPointPassword();
    testPhotosPage();
    testAutoUpdate();
    testWifiStepPage();
    testAccessPointScreenSettings();
    testProbeAnswers();
    testStreamedPages();
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("all setup_page tests passed\n");
    return 0;
}
