// Everything Game draws on top of the 3D world, and what its buttons do.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "game/game.h"
#include "game/shine.h"
#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr const char* kTips[] = {
    "Look for weapons inside houses. Tap an item in the list to pick it up.",
    "Reload before you push.",
    "Hits on the head do more than double damage.",
    "Crouch or lie down for steadier shots.",
    "Hold the grenade button to see where it will land.",
    "Better backpacks carry more. Level 3 is the best.",
    "Tap the weapon in your hands for a quick reload.",
    "Lean left or right to look around a corner.",
    "Crouch while you sprint to slide.",
    "The green radar line finds enemies who shoot or run.",
    "Turtles are white marks on the map. They can swim too.",
    "A scope on the rifle helps from far away.",
    "The falling star brings weapons that lie nowhere else.",
    "Orange marks below the compass: steps. Red marks: shots.",
    "Hold the fire button to pull a bow, then let go.",
    "Khmer Phum has loot upstairs in the wooden houses.",
    "The white circle on the map is the next safe zone.",
    "You can move every button: Settings, Edit controls.",
    "Push the stick far forward to sprint.",
    "Tap the small map to see the whole island.",
};

std::string format(const char* pattern, int a, int b = 0) {
    char text[96];
    std::snprintf(text, sizeof(text), pattern, a, b);
    return text;
}

std::string megabytes(double bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MB", bytes / 1e6);
    return text;
}

}  // namespace

void Game::drawLogo(Ui& ui, float x, float y, float size, bool subtitle) {
    UiRenderer& draw = ui.draw();
    const float w = font_.measure(Face::kTitle, size, "ToToYo");
    const auto at = [&](float px, float py) { return Point2{x + px * w, y + py * size}; };
    // A torn red brush stroke with flames that trail to the right.
    const Color red = colors::kRed;
    const Color deep = rgb(0x8E0F2A);
    draw.polygon({at(-0.66f, 0.58f), at(0.02f, -0.66f), at(0.78f, -0.50f), at(0.52f, 0.62f)}, deep);
    draw.polygon({at(-0.60f, 0.46f), at(-0.34f, -0.40f), at(0.66f, -0.58f), at(0.54f, 0.46f)}, red);
    draw.polygon({at(0.40f, -0.56f), at(0.86f, -0.74f), at(0.60f, -0.30f)}, red);
    draw.polygon({at(0.50f, -0.24f), at(0.94f, -0.30f), at(0.56f, 0.08f)}, red);
    draw.polygon({at(0.46f, 0.12f), at(0.82f, 0.16f), at(0.44f, 0.50f)}, deep);
    draw.polygon({at(-0.46f, 0.10f), at(-0.74f, 0.20f), at(-0.50f, 0.42f)}, red);
    draw.polygon({at(-0.36f, -0.36f), at(-0.62f, -0.22f), at(-0.42f, 0.00f)}, deep);
    draw.polygon({at(0.50f, -0.50f), at(0.76f, -0.62f), at(0.58f, -0.36f)}, colors::kGold);

    TextStyle style;
    style.face = Face::kTitle;
    style.size = size;
    style.align = Align::kCenter;
    style.outline = colors::kInk;
    style.outlineWidth = size * 0.11f;
    style.color = colors::kInk;
    draw.text("ToToYo", x + size * 0.035f, y + size * 0.045f, style);
    style.color = colors::kWhite;
    draw.text("ToToYo", x, y, style);
    if (subtitle) {
        ui.title("BATTLE ROYALE", x + w * 0.05f, y + size * 0.66f, size * 0.36f, colors::kGoldLight);
    }
}

void Game::drawPetals(Ui& ui) {
    for (int i = 0; i < 20; ++i) {
        const float speed = 0.035f + 0.035f * props::chance(i * 3);
        const float path = std::fmod(seconds_ * speed + props::chance(i * 5), 1.0f);
        const float sway = std::sin(seconds_ * (0.8f + props::chance(i * 7)) + static_cast<float>(i));
        const float x = (props::chance(i * 11) * 1.2f - 0.1f + path * 0.25f) * ui.width() + sway * 26.0f;
        const float y = (path * 1.12f - 0.06f) * ui.height();
        const float turn = seconds_ * (0.7f + props::chance(i * 13)) + static_cast<float>(i);
        const float size = 9.0f + 13.0f * props::chance(i * 17);
        const float thin = 0.30f + 0.25f * std::fabs(std::sin(turn * 1.3f));
        const float c = std::cos(turn);
        const float s = std::sin(turn);
        const auto at = [&](float px, float py) {
            return Point2{x + (px * c - py * thin * s) * size, y + (px * s + py * thin * c) * size};
        };
        ui.draw().polygon({at(-1.0f, 0.0f), at(-0.3f, -0.9f), at(0.6f, -0.7f), at(1.0f, 0.0f),
                           at(0.6f, 0.7f), at(-0.3f, 0.9f)},
                          mix(rgb(0xFF9CC8), rgb(0xFFD6E8), props::chance(i * 19)).withAlpha(0.85f));
    }
}

void Game::drawLoading(Ui& ui, std::string_view caption, float amount) {
    if (screen_ == Screen::kLoading && ownLogo_) {
        drawLogo(ui, ui.width() * 0.60f, 215.0f, 190.0f, true);
    }
    const float barWidth = std::min(ui.width() * 0.62f, 1150.0f);
    const Rect bar{(ui.width() - barWidth) * 0.5f, 786.0f, barWidth, 34.0f};
    ui.title(caption, ui.width() * 0.5f, 742.0f, 42.0f, colors::kWhite);
    ui.progressBar(bar, amount);
    ui.title(format("%d%%", static_cast<int>(amount * 100.0f)), bar.right() + 26.0f, bar.centerY(),
             40.0f, colors::kWhite, Align::kLeft);
    const auto tip = static_cast<std::size_t>(seconds_ / 3.0f) % std::size(kTips);
    ui.title(std::string("Tip: ") + kTips[tip], ui.width() * 0.5f, 858.0f, 27.0f, colors::kWhite);
}

void Game::drawTitle(Ui& ui) {
    const float middle = ui.width() * 0.5f;
    if (ownLogo_) {
        drawLogo(ui, ui.width() * 0.56f, 190.0f, 170.0f, true);
    }

    const Rect info{middle - 250.0f, 520.0f, 500.0f, 66.0f};
    ui.glass(info);
    ui.draw().icon(Icon::kTeam, info.x + 52.0f, info.centerY(), 40.0f, colors::kWhite);
    ui.label(online_.serverFull() && !account() ? "SERVER FULL" : online_.exists() ? "BATTLE ROYALE" : "OFFLINE MATCH", info.x + 92.0f, info.centerY(), 28.0f);
    drawCrowd(ui, info.right() - 30.0f, info.centerY(), 27.0f);
    if (online_.exists()) {
        const Rect who{ui.right() - 420.0f, 640.0f, 420.0f, 56.0f};
        if (account()) {
            ui.glass(who, 0.0f, colors::kGreen.withAlpha(0.7f));
            ui.label(online_.name() + "   ID " + std::to_string(online_.id()), who.centerX(), who.centerY(), 25.0f, colors::kWhite, Align::kCenter);
            if (ui.touch("title account", who).clicked) {
                openAccount();
            }
        } else if (ui.button("title login", online_.waiting() ? "ONE MOMENT..." : "LOG IN / CREATE ACCOUNT", who, colors::kGold, 25.0f) && !online_.waiting()) {
            openAccount();
        }
    }

    if (ui.goldButton("play", "PLAY", {middle - 300.0f, 622.0f, 600.0f, 142.0f}, Icon::kPlay,
                      104.0f)) {
        // The first time the game asks who plays.
        if (online_.exists() && !account()) {
            if (online_.knowsMe() && online_.waiting()) {
                toast("One moment, you are being logged in");
            } else {
                openAccount();
            }
        } else {
            go(Screen::kLobby);
        }
    }
    if (ui.roundButton("title credits", "Credits", Icon::kInfo, ui.left() + 90.0f, 780.0f, 72.0f)) {
        openPopup(Popup::kCredits);
    }
    if (ui.roundButton("title settings", "Settings", Icon::kGear, ui.right() - 90.0f, 780.0f,
                       72.0f)) {
        openPopup(Popup::kSettings);
    }
    if (ui.roundButton("title data", "Update", Icon::kDownload, ui.right() - 262.0f, 780.0f,
                       72.0f)) {
        openUpdate();
    }
    if (app_.state != AppUpdate::State::kNone) {
        redDot(ui.draw(), ui.right() - 262.0f + 26.0f, 754.0f, seconds_);
    }
    ui.label("Version " TOTOYO_VERSION, middle, 850.0f, 20.0f, colors::kWhite.withAlpha(0.75f),
             Align::kCenter);
}

void Game::drawMapPicture(Ui& ui, const MapPlan& map, Rect picture) {
    Backdrop& card = gpu_->mapCards[map.id];
    if (!card.ready()) {
        // Looks only once for the file.
        card.show({"maps/" + map.id + ".png", "pictures/loading.png"}, [this](const std::string& name) { return asset(name); });
    }
    if (card.ready()) {
        card.drawIn(ui.draw(), picture);
        return;
    }
    // A small island made of simple shapes.
    UiRenderer& draw = ui.draw();
    draw.panel(picture, {rgb(0x2F86EE), rgb(0xA9DCFF), {}, 0.0f, 4.0f, 0.0f});
    const auto at = [&](float px, float py) {
        return Point2{picture.x + px * picture.w, picture.y + py * picture.h};
    };
    draw.panel({picture.x, picture.y + 82.0f, picture.w, 36.0f}, {rgb(0x2C8AE0), rgb(0x1A62B8)});
    draw.polygon({at(0.30f, 0.80f), at(0.42f, 0.70f), at(0.90f, 0.70f), at(0.98f, 0.80f),
                  at(0.80f, 0.90f), at(0.44f, 0.90f)}, rgb(0xF1DDA6));
    draw.polygon({at(0.36f, 0.77f), at(0.50f, 0.52f), at(0.62f, 0.58f), at(0.76f, 0.40f),
                  at(0.93f, 0.77f)}, rgb(0x5DBB4B));
    draw.polygon({at(0.735f, 0.42f), at(0.748f, 0.14f), at(0.772f, 0.14f), at(0.785f, 0.42f)},
                 colors::kWhite);
    draw.polygon({at(0.740f, 0.34f), at(0.744f, 0.24f), at(0.776f, 0.24f), at(0.780f, 0.34f)},
                 colors::kRed);
    draw.polygon({at(0.738f, 0.14f), at(0.760f, 0.04f), at(0.782f, 0.14f)}, colors::kRed);
}

void Game::drawSearch(Ui& ui) {
    const Rect box{ui.right() - 400.0f, 410.0f, 392.0f, 238.0f};
    ui.draw().glow(box, colors::kLine.withAlpha(0.5f), 24.0f, 8.0f);
    ui.glass(box, 0.0f, colors::kLine.withAlpha(1.0f));
    ui.label("FINDING PLAYERS", box.centerX(), box.y + 42.0f, 34.0f, colors::kWhite, Align::kCenter,
             Face::kTitle);
    const int waited = finding_ ? static_cast<int>(searchTime_) : matchmaking_.waitedSeconds();
    const int found = net_.on() ? net_.humans() : matchmaking_.found();
    ui.label("Wait time " + format("%02d:%02d", waited / 60, waited % 60), box.centerX(),
             box.y + 90.0f, 26.0f, colors::kSoft, Align::kCenter);
    // One mark per player.
    for (int i = 0; i < Matchmaking::kPlayers; ++i) {
        const float x = box.x + 34.0f + static_cast<float>(i % 16) * 20.6f;
        const float y = box.y + 122.0f + static_cast<float>(i / 16) * 24.0f;
        const Color color = i < found ? colors::kGold : colors::kSoft.withAlpha(0.22f);
        ui.draw().panel({x, y, 14.0f, 18.0f}, {color, color, {}, 0.0f, 3.0f, 4.0f});
    }
    ui.label(net_.on() || finding_ ? std::string(finding_ ? "Asking the server..." : found == 1 ? "1 real player" : std::to_string(found) + " real players") : format("%d / %d players", found, Matchmaking::kPlayers), box.centerX(),
             box.y + 200.0f, 30.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
}

void Game::drawPopup(Ui& ui) {
    if (popup_ == Popup::kMap) {
        const float side = ui.height() - 60.0f;
        const Rect rect{(ui.width() - side) * 0.5f, 30.0f, side, side};
        match_.drawMap(ui, rect, gpu_->match);
        if (match_.useMap(ui, rect)) {
            popup_ = Popup::kNone;
        }
        return;
    }
    if (popup_ == Popup::kBag) {
        drawBackpack(ui);
        return;
    }
    if (popup_ == Popup::kAppUpdate) {
        drawAppUpdate(ui);
        return;
    }
    if (popup_ == Popup::kLucky) {
        drawLucky(ui);
        return;
    }
    if (popup_ == Popup::kAd) {
        drawAd(ui);
        return;
    }
    if (popup_ == Popup::kHold) {
        drawHold(ui);
        return;
    }
    if (popup_ == Popup::kArmory) {
        drawArmory(ui);
        return;
    }
    if (popup_ == Popup::kRank) {
        drawRank(ui);
        return;
    }
    if (popup_ == Popup::kRankUp) {
        drawRankUp(ui);
        return;
    }
    if (popup_ == Popup::kAccount) {
        drawAccount(ui);
        return;
    }
    if (popup_ == Popup::kFriends) {
        drawFriends(ui);
        return;
    }
    if (popup_ == Popup::kSense) {
        drawSense(ui);
        return;
    }
    if (popup_ == Popup::kChat) {
        drawChat(ui);
        return;
    }
    if (popup_ == Popup::kEvents) {
        drawEvents(ui);
        return;
    }
    if (popup_ == Popup::kShop) {
        drawShop(ui);
        return;
    }
    if (popup_ == Popup::kControls) {
        drawControlEditor(ui);
        return;
    }
    const bool large = popup_ == Popup::kSettings || popup_ == Popup::kGameData ||
                       popup_ == Popup::kCredits || popup_ == Popup::kSeasonEnd;
    const Point2 size = popup_ == Popup::kSettings ? Point2{960.0f, 794.0f}
                        : large                    ? Point2{860.0f, 670.0f}
                        : popup_ == Popup::kOut                            ? Point2{match_.teamSize() > 1 ? 1360.0f : 860.0f, match_.ender().fighter > 0 ? 820.0f : 740.0f}
                        : popup_ == Popup::kPause                          ? Point2{720.0f, 500.0f}
                                                                          : Point2{720.0f, 400.0f};
    const Rect box{(ui.width() - size.x) * 0.5f, (ui.height() - size.y) * 0.5f, size.x, size.y};
    ui.draw().glow(box, Color{0, 4, 20, 160}, 60.0f, 12.0f);
    PanelStyle style{Color{28, 42, 92, 250}, Color{11, 18, 48, 250}, colors::kLine, 3.0f, 12.0f, 0.0f};
    ui.draw().panel(box, style);

    std::string title;
    const char* heading = "";
    switch (popup_) {
        case Popup::kNone: return;
        case Popup::kSettings: heading = "SETTINGS"; break;
        case Popup::kCredits: heading = "CREDITS"; break;
        case Popup::kGameData: heading = "UPDATE"; break;
        case Popup::kGift: heading = "DAILY GIFT"; break;
        case Popup::kPause: heading = "PAUSED"; break;
        case Popup::kMap: heading = ""; break;
        case Popup::kBag: heading = ""; break;
        case Popup::kOut: heading = match_.won() ? "WINNER!" : match_.settled() ? "ELIMINATED" : "YOUR TEAM STILL FIGHTS"; break;
        case Popup::kLucky:
        case Popup::kArmory:
        case Popup::kRank:
        case Popup::kRankUp:
        case Popup::kShop:
        case Popup::kAccount:
        case Popup::kFriends:
        case Popup::kEvents:
        case Popup::kChat:
        case Popup::kSense:
        case Popup::kHold:
        case Popup::kAd:
        case Popup::kAppUpdate:
        case Popup::kControls: heading = ""; break;
        case Popup::kNotice: heading = "MESSAGE"; break;
        case Popup::kSeasonEnd: title = "SEASON " + std::to_string(seasonEnd_.number) + " IS OVER"; heading = title.c_str(); break;
        case Popup::kQuit: heading = "LEAVE THE GAME?"; break;
    }
    const bool winner = popup_ == Popup::kOut && match_.won();
    ui.title(heading, box.centerX(), box.y + 54.0f, winner ? 66.0f : 48.0f, winner ? colors::kGoldLight : colors::kWhite);

    const Rect single{box.centerX() - 150.0f, box.bottom() - 104.0f, 300.0f, 76.0f};
    Rect first{box.centerX() - 316.0f, box.bottom() - 104.0f, 296.0f, 76.0f};
    Rect second{box.centerX() + 20.0f, box.bottom() - 104.0f, 296.0f, 76.0f};
    const Color blue = colors::kLine.withAlpha(1.0f);
    switch (popup_) {
        case Popup::kNone: break;
        case Popup::kSettings:
            drawSettings(ui, box);
            if (ui.button("settings done", "DONE", single, blue)) {
                popup_ = settingsBack_;
                store();
            }
            break;
        case Popup::kCredits:
            drawMessage(ui, box,
                        {"Game, world, guns, skies, icons and sounds", "Original work, made for ToToYo", "Snow Angel, Fire Mage, Angkor Sun Warrior: own figures",
                         "Font: Aileron by Sora Sagano (CC0)", "Android libraries: AndroidX (Apache 2.0)",
                         "", "Full list: CREDITS.md in the project"});
            if (ui.button("credits done", "CLOSE", single, blue)) {
                popup_ = Popup::kNone;
            }
            break;
        case Popup::kGameData: drawGameData(ui, box); break;
        case Popup::kGift: {
            const int64_t day = today();
            const bool ready = save_.giftReady(day);
            const int coins = account() ? online_.cfg()["giftCoins"].number() : kDailyGift;
            const int gems = account() ? online_.cfg()["giftDiamonds"].number() : kDailyDiamonds;
            shine::coin(ui.draw(), box.centerX() - 230.0f, box.y + 158.0f, 84.0f);
            ui.title(format("+%d", coins), box.centerX() - 172.0f, box.y + 158.0f, 66.0f,
                     colors::kGoldLight, Align::kLeft);
            shine::gem(ui.draw(), box.centerX() + 86.0f, box.y + 158.0f, 78.0f);
            ui.title(format("+%d", gems), box.centerX() + 142.0f, box.y + 158.0f, 66.0f, rgb(0xA8ECFF), Align::kLeft);
            ui.label(ready ? "Your gift for today is ready." : "Taken today. Come back tomorrow!",
                     box.centerX(), box.y + 246.0f, 28.0f, colors::kSoft, Align::kCenter);
            if (ready ? ui.button("take gift", "TAKE IT", single, colors::kGold)
                      : ui.button("gift done", "CLOSE", single, blue)) {
                if (ready && account()) {
                    if (canAsk()) {
                        online_.ask("gift");
                    }
                } else if (ready) {
                    save_.takeGift(day);
                    store();
                    mixer_.play(Sound::kCoin);
                    toast(format("You got %d coins and %d diamonds", kDailyGift, kDailyDiamonds));
                }
                popup_ = Popup::kNone;
            }
            break;
        }
        case Popup::kMap: break;
        case Popup::kPause: {
            Rect row{box.centerX() - 210.0f, box.y + 116.0f, 420.0f, 92.0f};
            if (ui.button("pause resume", "RESUME", row, colors::kGold, 40.0f)) {
                popup_ = Popup::kNone;
            }
            row.y += 118.0f;
            if (ui.button("pause settings", "SETTINGS", row, blue, 40.0f)) {
                openPopup(Popup::kSettings);
            }
            row.y += 118.0f;
            if (ui.button("pause leave", "LEAVE MATCH", row, colors::kRed, 40.0f)) {
                if (match_.phase() == Match::Phase::kPlaying && reward_ < 0) {
                    // Counts as a loss on the place of now.
                    reward();
                    const int change = rankResult_.pointsAfter - rankResult_.pointsBefore;
                    if (!account()) {
                        toast("Rank points: " + std::string(change >= 0 ? "+" : "") + std::to_string(change));
                    }
                    leaveResult(Screen::kLobby);
                } else {
                    popup_ = Popup::kNone;
                    go(Screen::kLobby);
                }
            }
            break;
        }
        case Popup::kBag:
        case Popup::kLucky:
        case Popup::kArmory:
        case Popup::kRank:
        case Popup::kRankUp:
        case Popup::kShop:
        case Popup::kAccount:
        case Popup::kFriends:
        case Popup::kEvents:
        case Popup::kChat:
        case Popup::kSense:
        case Popup::kHold:
        case Popup::kAd:
        case Popup::kAppUpdate:
        case Popup::kControls: break;
        case Popup::kNotice:
            paragraph(ui, notice_, box.centerX(), box.y + 142.0f, box.w - 90.0f, 28.0f, colors::kSoft, Align::kCenter);
            if (ui.button("notice done", "OK", single, blue)) {
                popup_ = Popup::kNone;
            }
            break;
        case Popup::kSeasonEnd: drawSeasonEnd(ui, box); break;
        case Popup::kOut: {
            drawResult(ui, box);
            const bool watch = match_.canWatch();
            if (watch) {
                // Three buttons in a row.
                const float w = (box.w - 80.0f - 28.0f) / 3.0f;
                first = {box.x + 40.0f, box.bottom() - 104.0f, w, 76.0f};
                second = {box.right() - 40.0f - w, box.bottom() - 104.0f, w, 76.0f};
                if (ui.button("out watch", "WATCH", {first.right() + 14.0f, first.y, w, 76.0f}, rgb(0x2E9E6B))) {
                    match_.watch();
                    popup_ = Popup::kNone;
                    break;
                }
            }
            const bool lobby = ui.button("out lobby", "LOBBY", first, blue);
            const bool again = ui.button("out again", "PLAY AGAIN", second, colors::kGold);
            if ((lobby || again) && !match_.settled()) {
                if (match_.online()) {
                    toast("You get the points when your team is done");
                } else {
                    reward();  // the match ends here, with the place of now
                }
            }
            if (lobby) {
                leaveResult(Screen::kLobby);
            }
            if (again) {
                if (match_.online()) {
                    // Back over the home screen, where the next search begins by itself.
                    searchAgain_ = true;
                    leaveResult(Screen::kLobby);
                } else {
                    leaveResult(Screen::kMatchLoading);
                }
            }
            break;
        }
        case Popup::kQuit:
            drawMessage(ui, box, {"Your progress is saved."});
            if (ui.button("quit yes", "LEAVE", first, colors::kRed)) {
                popup_ = Popup::kNone;
                store();
                host_.quit();
            }
            if (ui.button("quit no", "STAY", second, blue)) {
                popup_ = Popup::kNone;
            }
            break;
    }
}

void Game::drawMessage(Ui& ui, Rect box, const std::vector<std::string>& lines) {
    const float lineHeight = 44.0f;
    const float space = box.h - 100.0f - 120.0f;
    float y = box.y + 100.0f + (space - lineHeight * static_cast<float>(lines.size() - 1)) * 0.5f;
    for (const std::string& line : lines) {
        ui.label(line, box.centerX(), y, 29.0f, colors::kSoft, Align::kCenter);
        y += lineHeight;
    }
}

void Game::drawSettings(Ui& ui, Rect box) {
    float y = box.y + 92.0f;
    const auto row = [&](std::string_view name, const std::vector<std::string_view>& texts,
                         int chosen) {
        ui.label(name, box.x + 48.0f, y + 22.5f, 26.0f);
        const int next = ui.choices(name, texts, chosen, {box.x + 340.0f, y, box.w - 388.0f, 45.0f});
        y += 50.0f;
        return next;
    };
    save_.quality = (row("Graphics", {"Auto", "Low", "Medium", "High"}, (save_.quality + 1) % 4) + 3) % 4;
    // Only what this screen can show. The last choice is always the screen's own maximum.
    const int fastest = std::max(30, host_.fastestScreen());
    std::vector<int> rates;
    std::vector<std::string> names;
    for (const int rate : {30, 60, 90, 120}) {
        if (rate < fastest) {
            rates.push_back(rate);
            names.push_back(std::to_string(rate));
        }
    }
    rates.push_back(0);
    names.push_back("Max " + std::to_string(fastest));
    int chosen = static_cast<int>(rates.size()) - 1;
    for (std::size_t i = 0; i < rates.size(); ++i) {
        if (rates[i] == save_.fps) {
            chosen = static_cast<int>(i);
        }
    }
    const int next = row("Frames per second", {names.begin(), names.end()}, chosen);
    if (next != chosen) {
        save_.fps = rates[static_cast<std::size_t>(next)];
    }
    save_.sound = row("Sound", {"Off", "Quiet", "Normal"}, save_.sound);
    save_.music = row("Home music", {"Off", "On"}, save_.music ? 1 : 0) == 1;
    ui.label("Camera", box.x + 48.0f, y + 22.5f, 26.0f);
    if (ui.button("open sense", "SENSITIVITY AND ZOOM", {box.x + 340.0f, y, box.w - 388.0f, 45.0f}, colors::kLine.withAlpha(1.0f), 25.0f)) {
        openPopup(Popup::kSense);
    }
    y += 50.0f;
    save_.aimHelp = row("Aim", {"Normal", "Help 10%", "Help 20%"}, save_.aimHelp);
    save_.smartPick = row("Smart auto pick", {"Off", "On"}, save_.smartPick ? 1 : 0) == 1;
    save_.reloadStyle = row("Reload style", {kReloadNames[0], kReloadNames[1], kReloadNames[2]}, save_.reloadStyle);
    save_.effects = row("Falling petals", {"Off", "On"}, save_.effects ? 1 : 0) == 1;
    save_.showFps = row("Ping and FPS", {"Off", "On"}, save_.showFps ? 1 : 0) == 1;
    ui.label("Controls", box.x + 48.0f, y + 22.5f, 26.0f);
    if (ui.button("edit controls", "EDIT PLACE, SIZE, OPACITY", {box.x + 340.0f, y, box.w - 388.0f, 45.0f}, colors::kGold, 25.0f)) {
        openPopup(Popup::kControls);
    }
}

// The one who knocked the player out: name, weapon, distance and what was left of the health.
void Game::drawEnder(Ui& ui, Rect card, const Match::Ender& ender) {
    UiRenderer& draw = ui.draw();
    draw.panel(card, {Color{96, 22, 34, 235}, Color{44, 12, 30, 235}, rgb(0xFF7A66).withAlpha(0.8f), 2.0f, 9.0f, 0.0f});
    draw.art(ender.head ? Art::kHeadshot : Art::kKnockout, card.x + 54.0f, card.centerY(), 78.0f);
    ui.label("KNOCKED OUT BY", card.x + 106.0f, card.y + 22.0f, 17.0f, rgb(0xFFB4A4));
    ui.label(ender.name, card.x + 106.0f, card.y + 51.0f, 33.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    const float part = std::clamp(ender.health / Inventory::kFullHealth, 0.0f, 1.0f);
    const Rect bar{card.x + 106.0f, card.y + 76.0f, 270.0f, 14.0f};
    draw.panel(bar.grown(2.0f), {Color{0, 0, 0, 150}, Color{0, 0, 0, 150}, colors::kWhite.withAlpha(0.4f), 1.5f, 4.0f, 0.0f});
    if (part > 0.01f) {
        draw.panel({bar.x, bar.y, bar.w * part, bar.h}, {rgb(0xF4FFF6), rgb(0x7FE6A2), {}, 0.0f, 3.0f, 0.0f});
    }
    ui.label(format("%d HP left", static_cast<int>(std::ceil(ender.health))), bar.right() + 14.0f, bar.centerY(), 18.0f, colors::kSoft);
    const float x = card.right() - 128.0f;
    if (ender.vehicle) {
        draw.icon(Icon::kTurtle, x, card.y + 40.0f, 74.0f, colors::kWhite);
    } else if (ender.grenade) {
        draw.icon(Icon::kGrenade, x, card.y + 40.0f, 74.0f, colors::kWhite);
    } else {
        draw.glow({x - 46.0f, card.y + 24.0f, 92.0f, 28.0f}, rgb(0xFFC0A8).withAlpha(0.35f), 24.0f, 12.0f);
        gpu_->match.pictures.drawGun(draw, {x - 60.0f, card.y - 22.0f, 120.0f, 120.0f}, ender.gun);
    }
    const std::string weapon = ender.vehicle ? "Vehicle" : ender.grenade ? "Grenade" : gunOf(ender.gun).name;
    ui.label(weapon + format("  %d m", static_cast<int>(ender.far + 0.5f)), x, card.y + 86.0f, 19.0f, colors::kSoft, Align::kCenter);
}

// Everybody of the team with knockouts and points. Players who are no friends yet can be asked here.
void Game::drawTeamResult(Ui& ui, Rect box) {
    UiRenderer& draw = ui.draw();
    ui.label("YOUR TEAM", box.x + 4.0f, box.y + 14.0f, 25.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    ui.label("Kills", box.right() - 158.0f, box.y + 14.0f, 20.0f, colors::kSoft, Align::kCenter);
    ui.label("Points", box.right() - 52.0f, box.y + 14.0f, 20.0f, colors::kSoft, Align::kCenter);
    float y = box.y + 36.0f;
    const auto isIn = [](const std::vector<Online::Person>& list, int id) { return std::any_of(list.begin(), list.end(), [id](const Online::Person& p) { return p.id == id; }); };
    for (const Match::Mate& mate : match_.team()) {
        const TeamPoints* row = nullptr;
        for (const TeamPoints& t : teamPoints_) {
            row = t.slot == mate.slot ? &t : row;
        }
        const bool me = mate.fighter == 0;
        const Rect r{box.x, y, box.w, 104.0f};
        const Color edge = me ? colors::kGold.withAlpha(0.8f) : mate.alive ? colors::kGreen.withAlpha(0.6f) : colors::kSoft.withAlpha(0.35f);
        draw.panel(r, {Color{34, 50, 104, 225}, Color{16, 26, 64, 225}, edge, 2.0f, 9.0f, 0.0f});
        const bool counted = row != nullptr && row->after >= 0;
        const int before = me && !counted ? rankResult_.pointsBefore : counted ? row->before : 0;
        const int after = me && !counted ? rankResult_.pointsAfter : counted ? row->after : 0;
        const bool known = match_.settled() && (counted || (me && !resultWaits_ && reward_ >= 0));
        const int id = row != nullptr ? row->id : mate.human && !me && match_.online() ? net_.seats()[static_cast<std::size_t>(mate.slot)].id : 0;
        if (known) {
            drawBadgePicture(ui, rankOf(levelFor(after)), r.x + 48.0f, r.centerY(), 76.0f, 76.0f, 1.0f);
        } else {
            draw.icon(Icon::kPerson, r.x + 48.0f, r.centerY(), 52.0f, colors::kSoft);
        }
        const std::string name = me && account() ? online_.name() : mate.name;
        const float room = box.w - 300.0f;
        ui.label(name, r.x + 94.0f, r.y + 30.0f, 28.0f * std::min(1.0f, room / std::max(1.0f, font_.measure(Face::kTitle, 28.0f, name))), me ? colors::kGoldLight : colors::kWhite, Align::kLeft, Face::kTitle);
        const bool fights = mate.alive && !match_.settled();
        const std::string state = fights ? "Still in the match" : known ? rankName(levelFor(after)) : mate.human ? "Out" : "Bot";
        ui.label(me && !mate.alive && !known ? "Out" : state, r.x + 94.0f, r.y + 62.0f, 20.0f, fights ? colors::kGreen : colors::kSoft);
        const int kills = row != nullptr ? row->kills : mate.kills;
        ui.label(std::to_string(kills), r.right() - 158.0f, r.y + 40.0f, 38.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        if (known) {
            const int change = after - before;
            ui.title((change >= 0 ? "+" : "") + std::to_string(change), r.right() - 52.0f, r.y + 34.0f, 36.0f, change >= 0 ? colors::kGreen : rgb(0xFF8A7A));
            ui.label(std::to_string(after), r.right() - 52.0f, r.y + 68.0f, 20.0f, colors::kSoft, Align::kCenter);
        } else {
            ui.label(mate.human ? "..." : "-", r.right() - 52.0f, r.y + 40.0f, 32.0f, colors::kSoft, Align::kCenter);
        }
        if (id > 0 && !me && account()) {
            const bool friends = isIn(online_.friends(), id);
            if (friends || isIn(online_.asked(), id)) {
                ui.label(friends ? "Your friend" : "Asked", r.x + 94.0f, r.y + 86.0f, 18.0f, friends ? colors::kGreen : colors::kSoft);
            } else if (ui.button("mate " + std::to_string(id), "ADD", {r.right() - 206.0f, r.y + 66.0f, 96.0f, 34.0f}, colors::kGold, 19.0f) && canAsk()) {
                online_.ask("add", "who", std::to_string(id));
            }
        }
        y += 112.0f;
    }
}

void Game::drawResult(Ui& ui, Rect box) {
    if (match_.teamSize() > 1) {
        drawTeamResult(ui, {box.x + 852.0f, box.y + 92.0f, 468.0f, 500.0f});
        box.w = 860.0f;
    }
    const float middle = box.centerX();
    std::string line;
    if (match_.won()) {
        line = save_.teamSize == 1 ? "You are the last one on the island." : "Your team is the last one on the island.";
    } else if (!match_.settled()) {
        line = "You can watch your friends. If they win, you win too.";
    } else if (match_.endedBy().empty()) {
        line = "That was too much damage.";
    } else {
        line = "Knocked out by " + match_.endedBy();
    }
    if (const Match::Ender& ender = match_.ender(); !match_.won() && ender.fighter > 0) {
        drawEnder(ui, {box.x + 40.0f, box.y + 92.0f, box.w - 80.0f, 104.0f}, ender);
        box.y += 80.0f;
    } else {
        ui.label(line, middle, box.y + 112.0f, 28.0f, colors::kSoft, Align::kCenter);
    }
    ui.title(format("#%d", match_.rank()), middle - 40.0f, box.y + 196.0f, 104.0f,
             match_.won() ? colors::kGold : colors::kWhite);
    ui.label(format("/ %d", match_.teamsAtStart()), middle + 62.0f, box.y + 216.0f, 40.0f, colors::kSoft, Align::kLeft, Face::kTitle);
    const int seconds = static_cast<int>(match_.secondsPlayed());
    const std::pair<const char*, std::string> facts[] = {
        {"Knockouts", std::to_string(match_.kills())},
        {"Damage", std::to_string(static_cast<int>(match_.battle().damageDone()))},
        {"On the head", std::to_string(match_.battle().headshots())},
        {"Time", format("%d:%02d", seconds / 60, seconds % 60)}};
    float x = box.x + 40.0f;
    const float width = (box.w - 80.0f - 3.0f * 14.0f) / 4.0f;
    for (const auto& [name, value] : facts) {
        const Rect tile{x, box.y + 278.0f, width, 104.0f};
        ui.glass(tile, 0.0f, colors::kSoft.withAlpha(0.35f));
        ui.label(value, tile.centerX(), tile.y + 42.0f, 42.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label(name, tile.centerX(), tile.y + 80.0f, 21.0f, colors::kSoft, Align::kCenter);
        x += width + 14.0f;
    }
    drawRankChange(ui, {box.x + 40.0f, box.y + 398.0f, box.w - 80.0f, 124.0f});
    if (!match_.settled()) {
        return;  // paid together with the team
    }
    const bool gems = rankResult_.diamonds > 0;
    const float x0 = gems ? middle - 210.0f : middle - 70.0f;
    shine::coin(ui.draw(), x0, box.y + 574.0f, 48.0f);
    ui.title(format("+%d", std::max(0, reward_) + rankResult_.coins), x0 + 36.0f, box.y + 574.0f, 46.0f, colors::kGoldLight, Align::kLeft);
    if (gems) {
        shine::gem(ui.draw(), middle + 70.0f, box.y + 574.0f, 46.0f);
        ui.title(format("+%d", rankResult_.diamonds), middle + 104.0f, box.y + 574.0f, 46.0f, rgb(0xA8ECFF), Align::kLeft);
    }
}

// Like the loading screen, with what the download is doing.
void Game::drawFirstDownload(Ui& ui) {
    using State = DownloadStatus::State;
    const DownloadStatus status = host_.downloadStatus();
    const bool known = status.total > 0;
    const bool costs = host_.connectionCostsMoney() && !dataAllowed_;
    const float middle = ui.width() * 0.5f;
    const float part = status.state == State::kChecking ? 1.0f : known ? static_cast<float>(static_cast<double>(status.done) / static_cast<double>(status.total)) : 0.0f;
    std::string title = "Connecting to the game server...";
    std::string note = "The first start gets the game data: maps, characters, pictures and sounds.";
    std::string action;
    Color color = colors::kWhite;
    const std::string amount = known ? megabytes(static_cast<double>(status.done)) + " / " + megabytes(static_cast<double>(status.total)) : std::string();
    switch (status.state) {
        case State::kRunning:
            title = "Downloading game data  " + amount;
            note = bytesPerSecond_ > 0.0f ? megabytes(bytesPerSecond_) + " per second. You can play right after it." : "Connecting...";
            break;
        case State::kChecking: title = "Checking the files..."; break;
        case State::kIdle:
        case State::kPaused:
            if (known) {
                title = "Game data: " + megabytes(static_cast<double>(status.total - status.done)) + " to download";
                note = costs ? "You are on mobile data. Wi-Fi is recommended." : "It starts in a moment.";
                color = costs ? colors::kGoldLight : colors::kWhite;
                action = "DOWNLOAD";
            } else if (dataWaited_ > 9.0f) {
                title = "No connection to the game server";
                note = "Turn on Wi-Fi or mobile data. Only the first start needs it.";
                color = colors::kGoldLight;
                action = "TRY AGAIN";
            }
            break;
        case State::kFailed:
            title = "The download stopped  " + amount;
            note = "Check your internet and the free space of your phone. It goes on from the same place.";
            color = rgb(0xFF9A8A);
            action = "TRY AGAIN";
            break;
        case State::kReady:
            title = "The game server has no data for this version yet";
            note = "Please try again a little later.";
            color = colors::kGoldLight;
            action = "TRY AGAIN";
            break;
    }
    const float barWidth = std::min(ui.width() * 0.62f, 1150.0f);
    const Rect bar{middle - barWidth * 0.5f, 786.0f, barWidth, 34.0f};
    ui.title(title, middle, 742.0f, 40.0f, color);
    shine::energyBar(ui.draw(), bar, part, seconds_, status.state == State::kRunning || status.state == State::kChecking, rgb(0x2E8CFF), rgb(0x86F6FF));
    ui.title(format("%d%%", static_cast<int>(part * 100.0f)), bar.right() + 26.0f, bar.centerY(), 40.0f, colors::kWhite, Align::kLeft);
    ui.title(note, middle, 858.0f, 27.0f, colors::kWhite);
    if (!action.empty() && ui.goldButton("first download", action, {middle - 240.0f, 596.0f, 480.0f, 100.0f}, Icon::kDownload, 46.0f)) {
        dataAllowed_ = true;
        dataTime_ = 0.0f;
        dataWaited_ = 0.0f;
        if (known) {
            host_.startDownload();
        } else {
            host_.lookForUpdate();
        }
    }
}

void Game::drawGameData(Ui& ui, Rect box) {
    using State = DownloadStatus::State;
    const DownloadStatus status = host_.downloadStatus();
    const float middle = box.centerX();
    // What the newest download brings. Without a connection: what is there.
    Content::List list = content_.list();
    if (status.state != State::kReady && status.total > 0) {
        std::ifstream file(host_.contentFolder() + "/available.txt", std::ios::binary);
        Content::readList({std::istreambuf_iterator<char>(file), {}}, &list);
    }
    const bool nothing = status.total <= 0 && status.state != State::kReady;
    if (list.title.empty()) {
        ui.label("New skins, maps and events come here,", middle, box.y + 116.0f, 28.0f, colors::kWhite, Align::kCenter);
        ui.label("without a new version of the app.", middle, box.y + 152.0f, 28.0f, colors::kSoft, Align::kCenter);
    } else {
        ui.title(list.title, middle, box.y + 112.0f, 36.0f, colors::kGoldLight);
        for (std::size_t i = 0; i < std::min<std::size_t>(list.news.size(), 3); ++i) {
            ui.label(list.news[i], middle, box.y + 150.0f + 30.0f * static_cast<float>(i), 24.0f, colors::kSoft, Align::kCenter);
        }
    }

    const double total = static_cast<double>(std::max<int64_t>(status.total, 1));
    const float part =
        status.state == State::kReady ? 1.0f
                                      : static_cast<float>(static_cast<double>(status.done) / total);
    shine::energyBar(ui.draw(), {box.x + 60.0f, box.y + 250.0f, box.w - 120.0f, 38.0f}, part, seconds_, status.state == State::kRunning, status.state == State::kReady ? rgb(0x2EC97A) : rgb(0x2E8CFF), status.state == State::kReady ? rgb(0x7CFFB0) : rgb(0x86F6FF));
    if (!nothing) {
        ui.label(megabytes(static_cast<double>(status.state == State::kReady ? status.total
                                                                              : status.done)) +
                     " / " + megabytes(static_cast<double>(status.total)),
                 box.x + 60.0f, box.y + 316.0f, 26.0f, colors::kSoft);
    }
    ui.label(format("%d%%", static_cast<int>(part * 100.0f)), box.right() - 60.0f, box.y + 316.0f,
             30.0f, colors::kGoldLight, Align::kRight, Face::kTitle);

    std::string note;
    Color noteColor = colors::kSoft;
    std::string action;
    switch (status.state) {
        case State::kIdle:
            note = nothing                        ? "No connection to the update server right now."
                   : host_.connectionCostsMoney() ? "You are on mobile data. Wi-Fi is recommended."
                                                  : "You can play without it and download it later.";
            noteColor = host_.connectionCostsMoney() ? colors::kGoldLight : colors::kSoft;
            action = nothing ? "LOOK AGAIN" : "DOWNLOAD";
            break;
        case State::kRunning:
            note = bytesPerSecond_ > 0.0f ? megabytes(bytesPerSecond_) + " per second"
                                          : "Connecting...";
            action = "PAUSE";
            break;
        case State::kPaused:
            note = "Paused. It continues from the same place.";
            action = "RESUME";
            break;
        case State::kChecking:
            note = "Checking the files...";
            break;
        case State::kReady:
            note = format("Everything is up to date. Update %d", status.revision);
            noteColor = colors::kGreen;
            break;
        case State::kFailed:
            note = "Download failed. Check your internet and try again.";
            noteColor = rgb(0xFF8A80);
            action = "TRY AGAIN";
            break;
    }
    ui.label(note, middle, box.y + 388.0f, 27.0f, noteColor, Align::kCenter);

    const Rect first{middle - 350.0f, box.bottom() - 112.0f, 330.0f, 82.0f};
    const Rect second{middle + 20.0f, box.bottom() - 112.0f, 330.0f, 82.0f};
    const Rect single{middle - 165.0f, box.bottom() - 112.0f, 330.0f, 82.0f};
    const char* close = status.state == State::kRunning ? "HIDE"
                        : status.state == State::kReady || status.state == State::kChecking
                            ? "CLOSE"
                            : "LATER";
    if (ui.button("data close", close, action.empty() ? single : first,
                  colors::kLine.withAlpha(1.0f), 32.0f)) {
        popup_ = Popup::kNone;
    }
    if (!action.empty() && ui.button("data action", action, second, colors::kGold, 32.0f)) {
        if (status.state == State::kRunning) {
            host_.pauseDownload();
        } else {
            host_.startDownload();
        }
    }
}

void Game::drawToast(Ui& ui) {
    if (toastLeft_ <= 0.0f) {
        return;
    }
    const float alpha = std::min(1.0f, toastLeft_ * 3.0f);
    const float width = font_.measure(Face::kBody, 30.0f, toast_) + 90.0f;
    const Rect box{(ui.width() - width) * 0.5f, 132.0f, width, 62.0f};
    ui.draw().panel(box, {Color{20, 34, 82, 255}.withAlpha(alpha * 0.95f),
                          Color{10, 18, 48, 255}.withAlpha(alpha * 0.95f),
                          colors::kGold.withAlpha(alpha), 2.5f, 10.0f, 14.0f});
    ui.label(toast_, box.centerX(), box.centerY(), 30.0f, colors::kWhite.withAlpha(alpha),
             Align::kCenter);
}

}  // namespace totoyo
