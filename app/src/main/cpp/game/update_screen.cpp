// A new version of the app itself: when it is offered, and the screen that shows how far it is.
// Kotlin does the work, see AppUpdater.kt.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.h"
#include "game/shine.h"

namespace totoyo {
namespace {

using State = AppUpdate::State;
using shine::kTau;

// 1 MB, 12.4 MB, 100 MB
std::string size(double bytes) {
    char text[32];
    const double mb = bytes / 1e6;
    std::snprintf(text, sizeof(text), mb >= 99.95 || std::abs(mb - std::round(mb)) < 0.05 ? "%.0f MB" : "%.1f MB", mb);
    return text;
}

std::string untilDone(float seconds) {
    char text[48];
    const int s = std::max(1, static_cast<int>(std::ceil(seconds)));
    if (s >= 3600) {
        return "more than 1 hour left";
    }
    std::snprintf(text, sizeof(text), s >= 60 ? "%d min left" : "%d s left", s >= 60 ? (s + 30) / 60 : s);
    return text;
}

// A part of a ring that runs from one color to another. from and to: 0 to 1, clockwise from the top.
void arc(UiRenderer& draw, float x, float y, float inner, float outer, float from, float to, Color first, Color last) {
    const int steps = std::max(1, static_cast<int>(std::ceil((to - from) * 72.0f)));
    const auto at = [&](float part, float r) {
        const float a = part * kTau;
        return Point2{x + std::sin(a) * r, y - std::cos(a) * r};
    };
    for (int i = 0; i < steps; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(steps);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(steps);
        const float a = from + (to - from) * t0;
        const float b = from + (to - from) * t1;
        draw.quad({at(a, inner), at(a, outer), at(b, outer), at(b, inner)}, {mix(first, last, t0), mix(first, last, t0), mix(first, last, t1), mix(first, last, t1)});
    }
}

const char* wordsFor(const std::string& problem) {
    return problem == "space"     ? "There is not enough free space on this phone."
           : problem == "damaged" ? "The file was damaged on its way. Please try again."
           : problem == "key"     ? "This file has another key. Get the app from the place where you got it first."
           : problem == "refused" ? "The phone did not install it. Please try again."
                                  : "The connection stopped. It goes on from the same place.";
}

}  // namespace

// The button "Update": the app comes first, then its data.
void Game::openUpdate() {
    openPopup(app_.state != State::kNone ? Popup::kAppUpdate : Popup::kGameData);
}

void Game::stepAppUpdate(float stepSeconds) {
    app_ = host_.appUpdate();
    if (app_.state != lastApp_) {
        appSpeed_ = 0.0f;
        appSpeedTime_ = 0.0f;
        appSpeedBytes_ = app_.done;
        appStateTime_ = 0.0f;
        if (app_.state == State::kReady && lastApp_ == State::kChecking) {
            mixer_.play(Sound::kMatchFound);
        }
        lastApp_ = app_.state;
    }
    appStateTime_ += stepSeconds;
    appSpeedTime_ += stepSeconds;
    if (app_.state == State::kRunning && appSpeedTime_ >= 0.5f) {
        const float now = static_cast<float>(app_.done - appSpeedBytes_) / appSpeedTime_;
        appSpeed_ = appSpeed_ > 0.0f ? appSpeed_ * 0.6f + now * 0.4f : std::max(0.0f, now);
        appSpeedTime_ = 0.0f;
        appSpeedBytes_ = app_.done;
    }
    const bool full = app_.state == State::kChecking || app_.state == State::kReady || app_.state == State::kAllow || app_.state == State::kInstalling;
    const float part = full ? 1.0f : app_.total > 0 ? static_cast<float>(static_cast<double>(app_.done) / static_cast<double>(app_.total)) : 0.0f;
    // The bar glides to the next number.
    appShown_ += (std::clamp(part, 0.0f, 1.0f) - appShown_) * std::min(1.0f, stepSeconds * 7.0f);
    if (std::abs(part - appShown_) < 0.001f) {
        appShown_ = part;
    }

    // The match gets the whole connection. The download goes on after it.
    if (screen_ == Screen::kMatch || screen_ == Screen::kMatchLoading) {
        if (app_.state == State::kRunning && !appRests_) {
            appRests_ = true;
            host_.pauseApp();
        }
        return;
    }
    const bool home = (screen_ == Screen::kTitle || screen_ == Screen::kLobby || (screen_ == Screen::kLoading && dataMissing_ && appMust())) && nextScreen_ == screen_ && !searching() && fade_ <= 0.0f;
    if (!home) {
        return;
    }
    if (appRests_ && app_.state != State::kRunning) {
        appRests_ = false;
        if (app_.state == State::kPaused) {
            host_.startApp();
        }
    }
    if (popup_ == Popup::kAppUpdate && app_.state == State::kNone) {
        popup_ = Popup::kNone;
    } else if (popup_ == Popup::kNone && app_.state != State::kNone) {
        // Offered once after each start, and once more when it is ready.
        const bool offer = !appOffered_ || (app_.state == State::kReady && !appReadyShown_);
        if (offer || appMust()) {
            appOffered_ = true;
            openPopup(Popup::kAppUpdate);
        }
    }
    if (popup_ == Popup::kAppUpdate && app_.state == State::kReady) {
        appReadyShown_ = true;
    }
}

void Game::drawAppUpdate(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float middle = ui.width() * 0.5f;
    const float t = seconds_;
    const bool must = appMust();
    const bool costs = host_.connectionCostsMoney();
    const bool busy = app_.state == State::kRunning || app_.state == State::kChecking || app_.state == State::kInstalling;
    const bool ready = app_.state == State::kReady || app_.state == State::kAllow || app_.state == State::kInstalling;
    const bool failed = app_.state == State::kFailed;
    const Color light = failed ? rgb(0xFF7A66) : ready ? rgb(0x7CFFB0) : rgb(0x5CC8FF);
    const Color gold = colors::kGoldLight;

    // Night sky with light from the ring.
    const float w = ui.width() + 8.0f;
    const float h = ui.height() + 8.0f;
    draw.quad({{-4.0f, -4.0f}, {w, -4.0f}, {w, h}, {-4.0f, h}}, {rgb(0x0A1238), rgb(0x120E3A), rgb(0x05081C), rgb(0x040A1E)});
    const float ringX = middle - 350.0f;
    const float ringY = 378.0f;
    constexpr float kRing = 176.0f;
    shine::rays(draw, ringX, ringY, kRing * 0.6f, 620.0f, 14, t * 0.06f, light.withAlpha(0.20f));
    draw.glow({ringX - 60.0f, ringY - 60.0f, 120.0f, 120.0f}, light.withAlpha(0.30f), 190.0f, 60.0f);

    // Sparks: they are pulled into the ring while it downloads, and rise when it is done.
    draw.setLight(true);
    for (int i = 0; i < 42; ++i) {
        const float seed = static_cast<float>(i) * 0.618034f;
        const float own = seed - std::floor(seed);
        const float way = t * (busy ? 0.42f : 0.16f) * (0.6f + own * 0.8f) + own * 7.0f;
        const float life = way - std::floor(way);
        const float fade = std::sin(life * kTau * 0.5f);
        const float angle = static_cast<float>(i) * 2.39996f + life * (busy ? 1.6f : 0.4f);
        const float r = busy ? kRing + 14.0f + (1.0f - life) * (170.0f + 150.0f * own) : kRing + 20.0f + life * (120.0f + 200.0f * own);
        const float x = ringX + std::cos(angle) * r;
        const float y = ringY + std::sin(angle) * r - (busy ? 0.0f : life * 60.0f);
        shine::sparkle(draw, x, y, 4.0f + 9.0f * own, (i % 3 == 0 ? gold : light).withAlpha(fade * 0.8f));
    }
    draw.setLight(false);

    // The ring.
    shine::seal(draw, ringX, ringY, kRing + 26.0f, t * (busy ? 0.5f : 0.15f), light.withAlpha(0.22f));
    draw.panel({ringX - kRing, ringY - kRing, kRing * 2.0f, kRing * 2.0f}, {Color{14, 24, 66, 245}, Color{6, 10, 34, 245}, light.withAlpha(0.35f), 2.0f, kRing, 0.0f});
    arc(draw, ringX, ringY, kRing - 34.0f, kRing - 12.0f, 0.0f, 1.0f, Color{40, 58, 120, 255}, Color{40, 58, 120, 255});
    const float part = appShown_;
    if (part > 0.002f) {
        const Color last = failed ? rgb(0xFF7A66) : ready ? rgb(0x7CFFB0) : rgb(0x86F6FF);
        arc(draw, ringX, ringY, kRing - 34.0f, kRing - 12.0f, 0.0f, part, failed || ready ? light : rgb(0x2E8CFF), last);
        const float a = part * kTau;
        const float hx = ringX + std::sin(a) * (kRing - 23.0f);
        const float hy = ringY - std::cos(a) * (kRing - 23.0f);
        if (part < 0.999f) {
            draw.glow({hx - 9.0f, hy - 9.0f, 18.0f, 18.0f}, last.withAlpha(0.9f), 26.0f, 9.0f);
            draw.setLight(true);
            shine::sparkle(draw, hx, hy, 24.0f + 7.0f * std::sin(t * 9.0f), colors::kWhite.withAlpha(0.9f));
            draw.setLight(false);
        }
    }
    if (busy) {
        // A light that runs around, so that everybody sees that it works.
        const float at = t * 0.55f - std::floor(t * 0.55f);
        draw.setLight(true);
        arc(draw, ringX, ringY, kRing - 8.0f, kRing - 3.0f, at, at + 0.22f, light.withAlpha(0.0f), colors::kWhite.withAlpha(0.8f));
        draw.setLight(false);
    }
    if (ready && appStateTime_ < 1.0f && app_.state == State::kReady) {
        // Rings of light when the last byte is there.
        for (int i = 0; i < 3; ++i) {
            const float grow = appStateTime_ - static_cast<float>(i) * 0.13f;
            if (grow > 0.0f) {
                shine::ring(draw, ringX, ringY, kRing + shine::smooth(grow) * 260.0f, 7.0f * (1.0f - grow), light.withAlpha(std::clamp(1.0f - grow * 1.1f, 0.0f, 1.0f)));
            }
        }
    }
    if (ready) {
        const float pop = 1.0f + 0.35f * std::max(0.0f, 1.0f - appStateTime_ * 3.0f) + 0.02f * std::sin(t * 3.0f);
        draw.icon(Icon::kCheck, ringX, ringY - 14.0f, 128.0f * pop, light);
        ui.label("100%", ringX, ringY + 86.0f, 34.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    } else if (app_.state == State::kAvailable) {
        draw.icon(Icon::kDownload, ringX, ringY - 16.0f + 8.0f * std::sin(t * 3.0f), 118.0f, colors::kWhite);
        ui.label(app_.total > 0 ? size(static_cast<double>(app_.total)) : "NEW", ringX, ringY + 86.0f, 34.0f, gold, Align::kCenter, Face::kTitle);
    } else {
        char percent[8];
        std::snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(part * 100.0f + 0.001f));
        ui.title(app_.total > 0 ? percent : "...", ringX, ringY - 6.0f, 92.0f, failed ? light : colors::kWhite);
        ui.label(failed ? "STOPPED" : app_.state == State::kPaused ? "PAUSED" : app_.state == State::kChecking ? "CHECKING" : app_.total > 0 ? "LOADING" : "GOOGLE PLAY", ringX, ringY + 64.0f, 25.0f, light, Align::kCenter, Face::kTitle);
    }

    // What it is.
    const float x = middle - 76.0f;
    const float right = middle + 560.0f;
    ui.title(must ? "UPDATE NEEDED" : "NEW VERSION", x, 176.0f, 70.0f, gold, Align::kLeft);
    const Rect from{x, 226.0f, 168.0f, 50.0f};
    ui.glass(from, 0.0f, colors::kSoft.withAlpha(0.5f));
    ui.label(TOTOYO_VERSION, from.centerX(), from.centerY(), 28.0f, colors::kSoft, Align::kCenter, Face::kTitle);
    for (int i = 0; i < 3; ++i) {
        const float wave = 0.35f + 0.65f * std::max(0.0f, std::sin(t * 4.0f - static_cast<float>(i) * 0.9f));
        const float ax = from.right() + 24.0f + static_cast<float>(i) * 22.0f;
        draw.polygon({{ax, 238.0f}, {ax + 15.0f, 251.0f}, {ax, 264.0f}, {ax + 5.0f, 251.0f}}, light.withAlpha(wave));
    }
    const std::string name = app_.version.empty() ? "NEWEST" : app_.version;
    const Rect to{from.right() + 100.0f, 222.0f, std::max(188.0f, font_.measure(Face::kTitle, 34.0f, name) + 48.0f), 58.0f};
    draw.glow(to, light.withAlpha(0.35f + 0.2f * std::sin(t * 3.0f)), 24.0f, 8.0f);
    draw.panel(to, {mix(light, rgb(0x0A1238), 0.45f), mix(light, rgb(0x0A1238), 0.75f), light, 2.5f, 8.0f, 0.0f});
    ui.label(name, to.centerX(), to.centerY(), 34.0f, colors::kWhite, Align::kCenter, Face::kTitle);

    const Rect news{x, 304.0f, right - x, 236.0f};
    ui.glass(news, 0.0f, colors::kSoft.withAlpha(0.3f));
    ui.label("WHAT IS NEW", news.x + 26.0f, news.y + 34.0f, 25.0f, light, Align::kLeft, Face::kTitle);
    std::vector<std::string> lines = app_.news;
    if (lines.empty()) {
        lines = {"New things and a better game", app_.store ? "From Google Play" : "Your account and your items stay"};
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(lines.size(), 4); ++i) {
        const float y = news.y + 78.0f + 40.0f * static_cast<float>(i);
        shine::sparkle(draw, news.x + 36.0f, y, 11.0f + 2.0f * std::sin(t * 4.0f + static_cast<float>(i)), gold);
        // Long lines get smaller letters.
        const float room = news.w - 90.0f;
        const float wide = font_.measure(Face::kBody, 27.0f, lines[i]);
        ui.label(lines[i], news.x + 62.0f, y, wide > room ? 27.0f * room / wide : 27.0f, colors::kWhite);
    }

    // The bar.
    const Rect bar{middle - 526.0f, 628.0f, right - middle + 526.0f, 40.0f};
    const std::string amount = app_.total <= 0 ? std::string() : size(static_cast<double>(ready ? app_.total : app_.done)) + " / " + size(static_cast<double>(app_.total));
    ui.label(amount, bar.x, bar.y - 30.0f, 34.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    if (app_.state == State::kRunning && appSpeed_ > 1000.0f) {
        ui.label(size(appSpeed_) + " per second,  " + untilDone(static_cast<float>(app_.total - app_.done) / appSpeed_), bar.right(), bar.y - 28.0f, 26.0f, colors::kSoft, Align::kRight);
    }
    shine::energyBar(draw, bar, part, t, busy, failed ? rgb(0xE0503C) : ready ? rgb(0x2EC97A) : rgb(0x2E8CFF), failed || ready ? light : rgb(0x86F6FF));

    std::string note;
    Color color = colors::kSoft;
    std::string action;
    Icon icon = Icon::kDownload;
    switch (app_.state) {
        case State::kNone: break;
        case State::kAvailable:
            note = costs ? "You are on mobile data. Wi-Fi is recommended." : must ? "This version is too old. Please update to play." : "You can look around in the game while it downloads.";
            color = costs ? gold : colors::kSoft;
            action = "UPDATE NOW";
            break;
        case State::kRunning:
            note = app_.done <= 0 && !app_.store ? "Connecting..." : must ? "You can play again right after it." : "You can close this window. The download goes on.";
            action = app_.store ? "" : "PAUSE";
            icon = Icon::kPause;
            break;
        case State::kPaused:
            note = "Paused. It goes on from the same place.";
            action = "GO ON";
            icon = Icon::kPlay;
            break;
        case State::kChecking: note = "Checking the file, so that nothing wrong is installed..."; break;
        case State::kReady:
            note = app_.store ? "Everything is here. The game starts again with the new version." : "Everything is here. Tap INSTALL and say yes to the question of your phone.";
            color = light;
            action = "INSTALL";
            icon = Icon::kCheck;
            break;
        case State::kAllow:
            note = "Your phone asks one time: turn on \"Allow from this source\" for ToToYo, then come back.";
            color = gold;
            action = "OPEN SETTINGS";
            icon = Icon::kGear;
            break;
        case State::kInstalling: note = app_.store ? "Installing..." : "Installing... The game closes. Open it again after that."; break;
        case State::kFailed:
            note = wordsFor(app_.problem);
            color = rgb(0xFF9A8A);
            action = "TRY AGAIN";
            break;
    }
    ui.label(note, middle, 712.0f, 27.0f, color, Align::kCenter);

    const bool canClose = app_.state != State::kInstalling || appStateTime_ > 12.0f;
    const Rect main{action.empty() || !canClose ? middle - 230.0f : middle + 16.0f, 760.0f, 460.0f, 98.0f};
    const Rect side{action.empty() ? middle - 170.0f : middle - 376.0f, 768.0f, 340.0f, 82.0f};
    if (canClose && ui.button("app close", must ? "LEAVE THE GAME" : busy ? "CLOSE WINDOW" : "LATER", side, colors::kLine.withAlpha(1.0f), 30.0f)) {
        popup_ = must ? Popup::kQuit : Popup::kNone;
        return;
    }
    if (!action.empty() && ui.goldButton("app action", action, main, icon, 46.0f)) {
        if (app_.state == State::kRunning) {
            host_.pauseApp();
        } else if (app_.state == State::kReady || app_.state == State::kAllow) {
            store();
            host_.installApp();
        } else {
            host_.startApp();
        }
    }
}

}  // namespace totoyo
