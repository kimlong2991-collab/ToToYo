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
    "Cars and motorcycles are white marks on the map.",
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

std::string withCommas(int number) {
    std::string text = std::to_string(number);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) {
        text.insert(static_cast<std::size_t>(i), ",");
    }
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
    ui.label("OFFLINE MATCH", info.x + 92.0f, info.centerY(), 28.0f);
    ui.label("31 bots", info.right() - 34.0f, info.centerY(), 28.0f, colors::kGoldLight,
             Align::kRight);

    if (ui.goldButton("play", "PLAY", {middle - 300.0f, 622.0f, 600.0f, 142.0f}, Icon::kPlay,
                      104.0f)) {
        go(Screen::kLobby);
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
        openPopup(Popup::kGameData);
    }
    ui.label("Version " TOTOYO_VERSION, middle, 868.0f, 20.0f, colors::kWhite.withAlpha(0.75f),
             Align::kCenter);
}

void Game::drawTopBar(Ui& ui) {
    // Player card with the colors of the outfit.
    const Rect card{ui.left(), 18.0f, 330.0f, 92.0f};
    ui.glass(card, 14.0f);
    const Item& outfit = kOutfits[save_.wornOn(Shelf::kOutfit)];
    const Rect face{card.x + 18.0f, card.y + 12.0f, 68.0f, 68.0f};
    ui.draw().panel(face, {outfit.accent, mix(outfit.accent, colors::kInk, 0.55f), colors::kWhite,
                           2.5f, 8.0f, 0.0f});
    const Rect portrait{face.x + 3.0f, face.y + 3.0f, 62.0f, 62.0f};
    gpu_->match.pictures.drawItem(ui.draw(), portrait, SkinKind::kOutfit, save_.wornOn(Shelf::kOutfit));
    ui.label(format("Player %d", save_.playerNumber), card.x + 104.0f, card.y + 32.0f, 30.0f,
             colors::kWhite, Align::kLeft, Face::kTitle);
    ui.label(outfit.name, card.x + 104.0f, card.y + 66.0f, 23.0f, colors::kSoft);

    const Rect money{card.right() + 30.0f, 28.0f, 220.0f, 60.0f};
    ui.glass(money, 10.0f, colors::kGold.withAlpha(0.7f));
    ui.draw().icon(Icon::kCoin, money.x + 38.0f, money.centerY(), 42.0f, colors::kGold);
    ui.label(withCommas(save_.coins), money.right() - 26.0f, money.centerY(), 32.0f, colors::kWhite,
             Align::kRight, Face::kTitle);

    // A touch on the diamonds opens the shop.
    const Rect gems{money.right() + 14.0f, 28.0f, 214.0f, 60.0f};
    ui.glass(gems, 10.0f, rgb(0x58BCFF).withAlpha(0.8f));
    shine::gem(ui.draw(), gems.x + 36.0f, gems.centerY(), 38.0f);
    ui.label(withCommas(save_.diamonds), gems.right() - 58.0f, gems.centerY(), 32.0f, colors::kWhite, Align::kRight, Face::kTitle);
    const Rect plus{gems.right() - 46.0f, gems.y + 14.0f, 32.0f, 32.0f};
    ui.draw().panel(plus, {rgb(0x6AD0FF), rgb(0x1E78E0), {}, 0.0f, 6.0f, 0.0f});
    ui.label("+", plus.centerX(), plus.centerY(), 30.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    if (ui.touch("top diamonds", gems).clicked) {
        openPopup(Popup::kShop);
    }

    float x = gems.right() + 18.0f;
    const auto small = [&](std::string_view name, Icon icon, bool dot) {
        const Rect rect{x, 28.0f, 64.0f, 60.0f};
        x += 78.0f;
        return ui.iconButton(name, icon, rect, dot);
    };
    if (small("lobby settings", Icon::kGear, false)) {
        openPopup(Popup::kSettings);
    }
    if (small("lobby data", Icon::kDownload, host_.downloadStatus().state == DownloadStatus::State::kIdle && host_.downloadStatus().total > 0)) {
        openPopup(Popup::kGameData);
    }
    if (small("lobby credits", Icon::kInfo, false)) {
        openPopup(Popup::kCredits);
    }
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

void Game::drawModeCard(Ui& ui) {
    const Rect card{ui.right() - 400.0f, 410.0f, 392.0f, 238.0f};
    ui.glass(card, 0.0f, colors::kLine);
    // The island of the next match. A touch goes on to the next one.
    const Rect picture{card.x + 14.0f, card.y + 14.0f, card.w - 28.0f, 118.0f};
    const std::vector<MapPlan>& maps = content_.maps();
    const MapPlan& map = chosenMap();
    drawMapPicture(ui, map, picture);
    ui.draw().panel({picture.x, picture.y, picture.w, picture.h}, {Color{4, 10, 34, 150}, Color{4, 10, 34, 0}, colors::kWhite.withAlpha(0.25f), 1.5f, 4.0f, 0.0f});
    ui.title("BATTLE ROYALE", picture.x + 18.0f, picture.y + 30.0f, 27.0f, colors::kWhite, Align::kLeft);
    ui.title(map.name, picture.x + 18.0f, picture.y + 64.0f, 23.0f, colors::kGoldLight, Align::kLeft);
    if (maps.size() > 1) {
        const auto at = static_cast<std::size_t>(&map - maps.data());
        for (std::size_t i = 0; i < maps.size(); ++i) {
            const Color dot = i == at ? colors::kGold : colors::kWhite.withAlpha(0.45f);
            ui.draw().panel({picture.x + 20.0f + 22.0f * static_cast<float>(i), picture.bottom() - 20.0f, i == at ? 16.0f : 9.0f, 8.0f}, {dot, dot, {}, 0.0f, 4.0f, 0.0f});
        }
        const Rect next{picture.right() - 150.0f, picture.bottom() - 40.0f, 142.0f, 32.0f};
        ui.draw().panel(next, {colors::kGold, mix(colors::kGold, rgb(0xB05A00), 0.35f), {}, 0.0f, 6.0f, 0.0f});
        ui.label("CHANGE MAP", next.centerX(), next.centerY(), 19.0f, colors::kInk, Align::kCenter, Face::kTitle);
        if (ui.touch("change map", picture).clicked) {
            save_.map = maps[(at + 1) % maps.size()].id;
            store();
            mixer_.play(Sound::kClick);
        }
    }

    constexpr int kSizes[] = {1, 2, 4};
    int chosen = save_.teamSize == 4 ? 2 : save_.teamSize - 1;
    const int next = ui.choices("team size", {"Solo", "Duo", "Squad"}, chosen,
                                {card.x + 14.0f, card.y + 150.0f, card.w - 28.0f, 70.0f});
    if (next != chosen) {
        save_.teamSize = kSizes[next];
        store();
    }
}

void Game::drawSearch(Ui& ui) {
    const Rect box{ui.right() - 400.0f, 410.0f, 392.0f, 238.0f};
    ui.draw().glow(box, colors::kLine.withAlpha(0.5f), 24.0f, 8.0f);
    ui.glass(box, 0.0f, colors::kLine.withAlpha(1.0f));
    ui.label("FINDING PLAYERS", box.centerX(), box.y + 42.0f, 34.0f, colors::kWhite, Align::kCenter,
             Face::kTitle);
    const int waited = matchmaking_.waitedSeconds();
    ui.label("Wait time " + format("%02d:%02d", waited / 60, waited % 60), box.centerX(),
             box.y + 90.0f, 26.0f, colors::kSoft, Align::kCenter);
    // One mark per player.
    for (int i = 0; i < Matchmaking::kPlayers; ++i) {
        const float x = box.x + 34.0f + static_cast<float>(i % 16) * 20.6f;
        const float y = box.y + 122.0f + static_cast<float>(i / 16) * 24.0f;
        const Color color = i < matchmaking_.found() ? colors::kGold : colors::kSoft.withAlpha(0.22f);
        ui.draw().panel({x, y, 14.0f, 18.0f}, {color, color, {}, 0.0f, 3.0f, 4.0f});
    }
    ui.label(format("%d / %d players", matchmaking_.found(), Matchmaking::kPlayers), box.centerX(),
             box.y + 200.0f, 30.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
}

void Game::drawLobby(Ui& ui) {
    drawTopBar(ui);

    if (wardrobe_ != Wardrobe::kClosed) {
        drawSkins(ui);
        return;
    }
    drawRankPlate(ui);
    const bool searching = matchmaking_.searching() || nextScreen_ == Screen::kMatchLoading;
    const int64_t today = host_.today();
    Rect row{ui.left(), 224.0f, 258.0f, 62.0f};
    const auto side = [&](std::string_view text, Icon icon, bool selected, bool dot) {
        const bool clicked = ui.menuButton(text, text, icon, row, selected, dot);
        row.y += 70.0f;
        return clicked;
    };
    if (side("DIAMOND SHOP", Icon::kGift, false, false)) {
        openPopup(Popup::kShop);
    }
    if (side("SKINS", Icon::kShirt, wardrobe_ == Wardrobe::kOutfits, false)) {
        openWardrobe(wardrobe_ == Wardrobe::kOutfits ? Wardrobe::kClosed : Wardrobe::kOutfits);
    }
    if (side("ARMORY", Icon::kRifle, false, false)) {
        openPopup(Popup::kArmory);
    }
    if (side("DAILY GIFT", Icon::kGift, false, save_.giftReady(today))) {
        openPopup(Popup::kGift);
    }
    if (side("LUCKY DRAW", Icon::kStar, false, today > save_.lastFreeDraw)) {
        gemDraw_ = false;
        openPopup(Popup::kLucky);
    }
    if (side("LOBBY SKY", Icon::kSky, wardrobe_ == Wardrobe::kSkies, false)) {
        openWardrobe(wardrobe_ == Wardrobe::kSkies ? Wardrobe::kClosed : Wardrobe::kSkies);
    }
    if (side("DROP STYLE", Icon::kParachute, wardrobe_ == Wardrobe::kDrops, false)) {
        openWardrobe(wardrobe_ == Wardrobe::kDrops ? Wardrobe::kClosed : Wardrobe::kDrops);
    }
    if (side("TITLE", Icon::kBack, false, false)) {
        matchmaking_.cancel();
        openWardrobe(Wardrobe::kClosed);
        go(Screen::kTitle);
    }

    // Four buttons next to START, narrower on short screens.
    Rect tab{ui.left(), 800.0f, std::min(270.0f, (ui.right() - 440.0f - ui.left()) * 0.25f - 18.0f), 74.0f};
    const auto bottom = [&](std::string_view text, Icon icon, Wardrobe wardrobe) {
        if (ui.menuButton(text, text, icon, tab, wardrobe_ == wardrobe)) {
            openWardrobe(wardrobe_ == wardrobe ? Wardrobe::kClosed : wardrobe);
        }
        tab.x += tab.w + 18.0f;
    };
    bottom("CHARACTER", Icon::kPerson, Wardrobe::kOutfits);
    bottom("WEAPON", Icon::kRifle, Wardrobe::kGuns);
    bottom("PET", Icon::kPaw, Wardrobe::kPets);
    bottom("BACKPACK", Icon::kBag, Wardrobe::kPacks);

    drawLogo(ui, ui.right() - 150.0f, 56.0f, 66.0f, false);
    drawSlides(ui);
    if (searching) {
        drawSearch(ui);
        if (ui.button("cancel search", "CANCEL", {ui.right() - 400.0f, 720.0f, 384.0f, 112.0f},
                      colors::kRed, 54.0f)) {
            matchmaking_.cancel();
            go(Screen::kLobby);
        }
    } else {
        drawModeCard(ui);
        if (ui.goldButton("start", "START", {ui.right() - 420.0f, 706.0f, 400.0f, 138.0f},
                          Icon::kPlay, 84.0f)) {
            mixer_.play(Sound::kConfirm);
            matchmaking_.start(host_.randomSeed());
        }
    }
}

void Game::drawPopup(Ui& ui) {
    if (popup_ == Popup::kMap) {
        // The whole screen closes the map, which is quicker than finding a button.
        const float side = ui.height() - 60.0f;
        const Rect rect{(ui.width() - side) * 0.5f, 30.0f, side, side};
        match_.drawMap(ui, rect, gpu_->match);
        ui.label("Tap to close", rect.right() + 24.0f, rect.bottom() - 20.0f, 26.0f, colors::kSoft);
        if (ui.touch("map", {0.0f, 0.0f, ui.width(), ui.height()}).clicked) {
            popup_ = Popup::kNone;
        }
        return;
    }
    if (popup_ == Popup::kBag) {
        drawBackpack(ui);
        return;
    }
    if (popup_ == Popup::kLucky) {
        drawLucky(ui);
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
    const Point2 size = popup_ == Popup::kSettings ? Point2{960.0f, 844.0f}
                        : large                    ? Point2{860.0f, 670.0f}
                        : popup_ == Popup::kOut                            ? Point2{860.0f, 740.0f}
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
        case Popup::kOut: heading = match_.won() ? "WINNER!" : "ELIMINATED"; break;
        case Popup::kLucky:
        case Popup::kArmory:
        case Popup::kRank:
        case Popup::kRankUp:
        case Popup::kShop:
        case Popup::kControls: heading = ""; break;
        case Popup::kSeasonEnd: title = "SEASON " + std::to_string(seasonEnd_.number) + " IS OVER"; heading = title.c_str(); break;
        case Popup::kQuit: heading = "LEAVE THE GAME?"; break;
    }
    const bool winner = popup_ == Popup::kOut && match_.won();
    ui.title(heading, box.centerX(), box.y + 54.0f, winner ? 66.0f : 48.0f, winner ? colors::kGoldLight : colors::kWhite);

    const Rect single{box.centerX() - 150.0f, box.bottom() - 104.0f, 300.0f, 76.0f};
    const Rect first{box.centerX() - 316.0f, box.bottom() - 104.0f, 296.0f, 76.0f};
    const Rect second{box.centerX() + 20.0f, box.bottom() - 104.0f, 296.0f, 76.0f};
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
            const int64_t today = host_.today();
            const bool ready = save_.giftReady(today);
            ui.draw().icon(Icon::kCoin, box.centerX() - 230.0f, box.y + 158.0f, 84.0f, colors::kGold);
            ui.title(format("+%d", kDailyGift), box.centerX() - 172.0f, box.y + 158.0f, 66.0f,
                     colors::kGoldLight, Align::kLeft);
            shine::gem(ui.draw(), box.centerX() + 86.0f, box.y + 158.0f, 78.0f);
            ui.title(format("+%d", kDailyDiamonds), box.centerX() + 142.0f, box.y + 158.0f, 66.0f, rgb(0xA8ECFF), Align::kLeft);
            ui.label(ready ? "Your gift for today is ready." : "Taken today. Come back tomorrow!",
                     box.centerX(), box.y + 246.0f, 28.0f, colors::kSoft, Align::kCenter);
            if (ready ? ui.button("take gift", "TAKE IT", single, colors::kGold)
                      : ui.button("gift done", "CLOSE", single, blue)) {
                if (ready) {
                    save_.takeGift(today);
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
                    toast("Rank points: " + std::string(change >= 0 ? "+" : "") + std::to_string(change));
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
        case Popup::kControls: break;
        case Popup::kSeasonEnd: drawSeasonEnd(ui, box); break;
        case Popup::kOut:
            drawResult(ui, box);
            if (ui.button("out lobby", "LOBBY", first, blue)) {
                leaveResult(Screen::kLobby);
            }
            if (ui.button("out again", "PLAY AGAIN", second, colors::kGold)) {
                leaveResult(Screen::kMatchLoading);
            }
            break;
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
        ui.label(name, box.x + 48.0f, y + 26.0f, 27.0f);
        const int next = ui.choices(name, texts, chosen, {box.x + 340.0f, y, box.w - 388.0f, 52.0f});
        y += 58.0f;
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
    save_.bots = row("Bot players", {"Easy", "Normal", "Hard"}, save_.bots);
    save_.lookSpeed = row("Look speed", {"Slow", "Normal", "Fast"}, save_.lookSpeed);
    save_.reloadStyle = row("Reload style", {kReloadNames[0], kReloadNames[1], kReloadNames[2]}, save_.reloadStyle);
    save_.effects = row("Falling petals", {"Off", "On"}, save_.effects ? 1 : 0) == 1;
    save_.showFps = row("Show FPS", {"Off", "On"}, save_.showFps ? 1 : 0) == 1;
    ui.label("Controls", box.x + 48.0f, y + 26.0f, 27.0f);
    if (ui.button("edit controls", "EDIT PLACE, SIZE, OPACITY", {box.x + 340.0f, y, box.w - 388.0f, 52.0f}, colors::kGold, 27.0f)) {
        openPopup(Popup::kControls);
    }
}

void Game::drawResult(Ui& ui, Rect box) {
    const float middle = box.centerX();
    std::string line;
    if (match_.won()) {
        line = save_.teamSize == 1 ? "You are the last one on the island." : "Your team is the last one on the island.";
    } else if (match_.endedBy().empty()) {
        line = "That was too much damage.";
    } else {
        line = "Knocked out by " + match_.endedBy();
    }
    ui.label(line, middle, box.y + 112.0f, 28.0f, colors::kSoft, Align::kCenter);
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
    const bool gems = rankResult_.diamonds > 0;
    const float x0 = gems ? middle - 210.0f : middle - 70.0f;
    ui.draw().icon(Icon::kCoin, x0, box.y + 574.0f, 48.0f, colors::kGold);
    ui.title(format("+%d", std::max(0, reward_) + rankResult_.coins), x0 + 36.0f, box.y + 574.0f, 46.0f, colors::kGoldLight, Align::kLeft);
    if (gems) {
        shine::gem(ui.draw(), middle + 70.0f, box.y + 574.0f, 46.0f);
        ui.title(format("+%d", rankResult_.diamonds), middle + 104.0f, box.y + 574.0f, 46.0f, rgb(0xA8ECFF), Align::kLeft);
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
    ui.progressBar({box.x + 60.0f, box.y + 250.0f, box.w - 120.0f, 38.0f}, part);
    if (!nothing) {
        ui.label(megabytes(static_cast<double>(status.state == State::kReady ? status.total
                                                                              : status.done)) +
                     " of " + megabytes(static_cast<double>(status.total)),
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
