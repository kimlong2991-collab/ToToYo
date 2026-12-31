// The home screen of the game.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>

#include "core/number_text.h"
#include "game/game.h"
#include "scenes/dances.h"
#include "game/rank.h"
#include "game/shine.h"

namespace totoyo {
namespace {

using namespace shine;

// Thin dark glass that takes a breath of color from below, with a bright upper edge.
void glass(UiRenderer& draw, Rect r, Color light, float radius, bool held = false) {
    draw.glow(r, Color{2, 6, 24, 90}, 16.0f, radius);
    draw.panel(r, {rgb(0x0C1538).withAlpha(held ? 0.80f : 0.58f), mix(rgb(0x0B1434), light, held ? 0.55f : 0.30f).withAlpha(0.78f), light.withAlpha(held ? 1.0f : 0.62f), 2.0f, radius, 0.0f});
    draw.setLight(true);
    draw.panel({r.x + radius, r.y + 1.0f, r.w - radius * 2.0f, 2.0f}, {colors::kWhite.withAlpha(0.45f), colors::kWhite.withAlpha(0.45f)});
    draw.panel({r.x + 3.0f, r.y + 3.0f, r.w - 6.0f, r.h * 0.40f}, {colors::kWhite.withAlpha(0.11f), colors::kWhite.withAlpha(0.0f), {}, 0.0f, std::max(0.0f, radius - 2.0f), 0.0f});
    draw.setLight(false);
}

// A stripe of light that runs over a button now and then.
void sweep(UiRenderer& draw, Rect r, float seconds, float every, float strength) {
    const float k = std::fmod(seconds, every) / 0.9f;
    if (k >= 1.0f) {
        return;
    }
    const float x = r.x - 60.0f + (r.w + 60.0f) * k;
    const float a = std::clamp(x, r.x + 4.0f, r.right() - 4.0f);
    const float b = std::clamp(x + 30.0f, r.x + 4.0f, r.right() - 4.0f);
    const float c = std::clamp(x + 60.0f, r.x + 4.0f, r.right() - 4.0f);
    const Color none = colors::kWhite.withAlpha(0.0f);
    const Color full = colors::kWhite.withAlpha(strength);
    draw.setLight(true);
    draw.quad({{a, r.y + 3.0f}, {b, r.y + 3.0f}, {b, r.bottom() - 3.0f}, {a, r.bottom() - 3.0f}}, {none, full, full, none});
    draw.quad({{b, r.y + 3.0f}, {c, r.y + 3.0f}, {c, r.bottom() - 3.0f}, {b, r.bottom() - 3.0f}}, {full, none, none, full});
    draw.setLight(false);
}

}  // namespace

void Game::redDot(UiRenderer& draw, float x, float y, float seconds) {
    const float beat = 0.5f + 0.5f * std::sin(seconds * 5.0f);
    draw.glow({x - 8.0f, y - 8.0f, 16.0f, 16.0f}, colors::kRed.withAlpha(0.3f + 0.4f * beat), 10.0f, 8.0f);
    draw.panel({x - 10.0f, y - 10.0f, 20.0f, 20.0f}, {rgb(0xFF5A5A), rgb(0xD0142A), colors::kWhite, 2.5f, 10.0f, 0.0f});
}

float Game::arrival(int order) const {
    const float t = std::clamp((homeTime_ - 0.05f * static_cast<float>(order)) / 0.50f, 0.0f, 1.0f) - 1.0f;
    return 1.0f + 2.2f * t * t * t + 1.2f * t * t;
}

// A painted sign that swims over a piece of glass.
bool Game::homeTile(Ui& ui, std::string_view text, Art art, Rect rect, Color light, bool dot, int order) {
    UiRenderer& draw = ui.draw();
    const Ui::Touch t = ui.touch(text, rect);
    Rect r = t.held ? rect.grown(-5.0f) : rect;
    r.x -= (1.0f - arrival(order)) * 420.0f;
    glass(draw, r, light, 26.0f, t.held);
    const float phase = props::chance(static_cast<int>(text.size() * 7 + static_cast<unsigned char>(text[0]))) * 5.0f;
    const float x = r.centerX();
    const float y = r.y + 47.0f + 3.0f * std::sin(seconds_ * 1.7f + phase);
    draw.clip(r);
    if (art == Art::kLucky || dot) {
        rays(draw, x, y, 18.0f, 100.0f, 14, seconds_ * 0.35f, light.withAlpha(0.40f));
    }
    draw.setLight(true);
    draw.glow({x - 16.0f, y - 12.0f, 32.0f, 24.0f}, light.withAlpha(0.50f), 40.0f, 14.0f);
    // Little lights rise from the bottom.
    for (int i = 0; i < 4; ++i) {
        const float k = std::fmod(seconds_ * 0.32f + props::chance(i * 7 + static_cast<int>(text.size())) + static_cast<float>(i) * 0.25f, 1.0f);
        sparkle(draw, r.x + 14.0f + (r.w - 28.0f) * props::chance(i * 13 + static_cast<int>(text[1])), r.bottom() - 20.0f - 84.0f * k, 7.0f * std::sin(k * 3.14159f), mix(light, colors::kWhite, 0.5f).withAlpha(0.8f * std::sin(k * 3.14159f)));
    }
    draw.setLight(false);
    draw.unclip();
    draw.glow({x - 24.0f, r.y + 84.0f, 48.0f, 4.0f}, Color{2, 4, 20, 110}, 14.0f, 2.0f);
    draw.art(art, x, y, t.held ? 112.0f : 100.0f + 2.0f * std::sin(seconds_ * 1.7f + phase));
    const float size = 21.0f * std::min(1.0f, (r.w - 14.0f) / font_.measure(Face::kTitle, 21.0f, text));
    ui.title(text, x, r.bottom() - 18.0f, size, colors::kWhite);
    sweep(draw, r, seconds_ + phase, 6.5f, 0.16f);
    if (dot) {
        redDot(draw, r.right() - 8.0f, r.y + 8.0f, seconds_);
    }
    return t.clicked;
}

// Who plays, and the rank with its light.
void Game::drawProfile(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Rect card{ui.left(), 18.0f - (1.0f - arrival(0)) * 180.0f, 440.0f, 112.0f};
    const int level = levelFor(save_.points);
    const int rank = rankOf(level);
    const Color light = kRankLooks[static_cast<std::size_t>(rank)].light;
    const Item& outfit = kOutfits[save_.wornOn(Shelf::kOutfit)];
    const Rect face{card.x + 12.0f, card.y + 12.0f, 88.0f, 88.0f};
    const Ui::Touch t = ui.touch("profile", {card.x, card.y, 306.0f, card.h});
    const Ui::Touch badge = ui.touch("rank plate", {card.x + 306.0f, card.y, card.w - 306.0f, card.h});
    glass(draw, card, light, 18.0f, t.held || badge.held);
    draw.panel(face, {mix(outfit.accent, colors::kWhite, 0.15f), mix(outfit.accent, colors::kInk, 0.6f), mix(light, colors::kWhite, 0.4f), 3.0f, 14.0f, 0.0f});
    gpu_->match.pictures.drawItem(draw, {face.x + 3.0f, face.y + 3.0f, 82.0f, 82.0f}, SkinKind::kOutfit, save_.wornOn(Shelf::kOutfit));
    const std::string name = account() ? online_.name() : "Guest " + std::to_string(save_.playerNumber);
    ui.label(name, card.x + 114.0f, card.y + 28.0f, 29.0f * std::min(1.0f, 190.0f / font_.measure(Face::kTitle, 29.0f, name)), colors::kWhite, Align::kLeft, Face::kTitle);
    ui.label(account() ? "ID " + std::to_string(online_.id()) : online_.exists() ? "Tap to log in" : outfit.name, card.x + 114.0f, card.y + 56.0f, 20.0f, account() || !online_.exists() ? colors::kSoft : colors::kGoldLight);
    // How far it is to the next step.
    const int from = pointsFor(level);
    const float part = level + 1 < kLevels ? static_cast<float>(save_.points - from) / static_cast<float>(pointsFor(level + 1) - from) : 1.0f;
    const Rect bar{card.x + 114.0f, card.y + 88.0f, 186.0f, 10.0f};
    draw.panel(bar, {rgb(0x070C24), rgb(0x070C24), {}, 0.0f, 5.0f, 0.0f});
    draw.panel({bar.x, bar.y, std::max(10.0f, bar.w * part), bar.h}, {mix(light, colors::kWhite, 0.4f), light, {}, 0.0f, 5.0f, 0.0f});
    ui.label(rankName(level), bar.x, bar.y - 9.0f, 17.0f, mix(light, colors::kWhite, 0.5f), Align::kLeft, Face::kTitle);
    ui.label(std::to_string(save_.points), bar.right(), bar.y - 9.0f, 17.0f, colors::kSoft, Align::kRight);
    drawBadge(ui, rank, card.right() - 68.0f, card.centerY(), 118.0f);
    if (badge.clicked) {
        rankShown_ = rank;
        openPopup(Popup::kRank);
    } else if (t.clicked && online_.exists()) {
        openAccount();
    }
}

void Game::drawCrowd(Ui& ui, float x, float y, float size) {
    if (!online_.exists()) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const bool good = online_.connected();
    const std::string text = good ? crowdText(online_.people()) + " online" : "connecting";
    size = good ? size : size * 0.8f;
    const Color color = good ? rgb(0x6CF08E) : rgb(0xFFB45A);
    ui.label(text, x, y, size, good ? colors::kWhite : color, Align::kRight, Face::kTitle);
    // A dot that sends out rings.
    const float at = x - font_.measure(Face::kTitle, size, text) - size * 0.72f;
    const float k = std::fmod(seconds_ * 0.8f, 1.0f);
    ring(draw, at, y, size * (0.25f + 0.40f * k), 2.0f, color.withAlpha(1.0f - k));
    draw.panel({at - size * 0.24f, y - size * 0.24f, size * 0.48f, size * 0.48f}, {color, color, {}, 0.0f, size * 0.24f, 0.0f});
}

// Below everything else: ping with bars and how many pictures there are in a second. Left in a match, else in the middle.
void Game::drawNetLine(Ui& ui) {
    if (screen_ != Screen::kLobby && screen_ != Screen::kMatch && screen_ != Screen::kTitle) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const bool match = screen_ == Screen::kMatch;
    const float y = ui.height() - 13.0f;
    float x = match ? ui.left() + 26.0f : ui.width() * 0.5f - (online_.exists() ? 98.0f : 36.0f);
    const auto text = [&](const std::string& words, Color color) {
        TextStyle style{Face::kBody, 22.0f, color, Align::kLeft, Color{4, 8, 24, 190}, 2.0f};
        draw.text(words, x, y, style);
        x += font_.measure(Face::kBody, 22.0f, words);
    };
    if (online_.exists()) {
        const bool good = online_.connected();
        const int ping = online_.ping();
        const Color light = !good ? rgb(0xFF6A5A) : ping <= 80 ? rgb(0x6CF08E) : ping <= 180 ? rgb(0xFFDC5A) : rgb(0xFF9A50);
        const int bars = !good ? 0 : ping <= 60 ? 4 : ping <= 120 ? 3 : ping <= 220 ? 2 : 1;
        for (int i = 0; i < 4; ++i) {
            const float h = 5.0f + 3.5f * static_cast<float>(i);
            const Color c = i < bars ? light : colors::kWhite.withAlpha(0.35f);
            draw.panel({x - 1.0f, y + 6.5f - h, 6.5f, h + 2.0f}, {Color{4, 8, 24, 150}, Color{4, 8, 24, 150}, {}, 0.0f, 1.5f, 0.0f});
            draw.panel({x, y + 7.5f - h, 4.5f, h}, {c, c, {}, 0.0f, 1.0f, 0.0f});
            x += 6.5f;
        }
        x += 8.0f;
        text(!good ? "- ms" : std::to_string(std::max(1, ping)) + " ms", light);
        x += 22.0f;
    }
    const Color color = fpsShown_ >= 50 ? rgb(0x6CF08E) : fpsShown_ >= 28 ? rgb(0xFFDC5A) : rgb(0xFF6A5A);
    text("FPS " + std::to_string(fpsShown_), color);
}

void Game::drawMoney(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float x = ui.left() + 460.0f;
    const float top = 18.0f - (1.0f - arrival(1)) * 140.0f;
    const Rect money{x, top, 206.0f, 54.0f};
    glass(draw, money, colors::kGold, 27.0f);
    shine::coin(draw, money.x + 32.0f, money.centerY(), 42.0f);
    ui.label(moneyText(save_.coins), money.right() - 22.0f, money.centerY(), 29.0f, colors::kWhite, Align::kRight, Face::kTitle);
    const Rect gems{money.right() + 12.0f, top, 226.0f, 54.0f};
    const Ui::Touch t = ui.touch("top diamonds", gems);
    glass(draw, gems, rgb(0x58BCFF), 27.0f, t.held);
    gem(draw, gems.x + 32.0f, gems.centerY(), 36.0f);
    ui.label(moneyText(save_.diamonds), gems.right() - 58.0f, gems.centerY(), 29.0f, colors::kWhite, Align::kRight, Face::kTitle);
    const Rect plus{gems.right() - 46.0f, gems.y + 9.0f, 36.0f, 36.0f};
    draw.panel(plus, {rgb(0x7ADAFF), rgb(0x1E78E0), colors::kWhite.withAlpha(0.6f), 1.5f, 18.0f, 0.0f});
    ui.label("+", plus.centerX(), plus.centerY(), 32.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    sweep(draw, gems, seconds_ + 2.0f, 5.0f, 0.22f);
    if (t.clicked) {
        // A touch on the diamonds shows how to get more.
        topUp_ = online_.exists();
        orderCode_.clear();
        shopScroll_ = 0.0f;
        openPopup(Popup::kShop);
    }
}

void Game::drawModeCard(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Rect card{ui.right() - 400.0f + (1.0f - arrival(4)) * 480.0f, 410.0f, 392.0f, 238.0f};
    glass(draw, card, colors::kLine, 18.0f);
    // The island of the next match. A touch goes on to the next one.
    const Rect picture{card.x + 12.0f, card.y + 12.0f, card.w - 24.0f, 124.0f};
    const std::vector<MapPlan>& maps = content_.maps();
    const bool any = maps.size() > 1 && save_.map == kAnyMap;
    if (!finding_ && !matchmaking_.searching()) {
        rollMap();
    }
    const MapPlan& map = any ? maps[static_cast<std::size_t>(seconds_ / 1.6f) % maps.size()] : chosenMap();
    drawMapPicture(ui, map, picture);
    draw.panel(picture, {Color{4, 10, 34, 165}, Color{4, 10, 34, 0}, colors::kWhite.withAlpha(0.35f), 2.0f, 4.0f, 0.0f});
    ui.title("BATTLE ROYALE", picture.x + 18.0f, picture.y + 30.0f, 27.0f, colors::kWhite, Align::kLeft);
    ui.title(any ? std::string("Random map") : map.name, picture.x + 18.0f, picture.y + 64.0f, 23.0f, colors::kGoldLight, Align::kLeft);
    drawCrowd(ui, picture.right() - 12.0f, picture.y + 62.0f, 20.0f);
    if (maps.size() > 1) {
        // After the last map comes: any of them.
        const std::size_t at = any ? maps.size() : static_cast<std::size_t>(&map - maps.data());
        for (std::size_t i = 0; i < std::min<std::size_t>(maps.size() + 1, 8); ++i) {
            const Color dot = i == at ? colors::kGold : colors::kWhite.withAlpha(0.45f);
            draw.panel({picture.x + 20.0f + 22.0f * static_cast<float>(i), picture.bottom() - 20.0f, i == at ? 16.0f : 9.0f, 8.0f}, {dot, dot, {}, 0.0f, 4.0f, 0.0f});
        }
        const Rect next{picture.right() - 150.0f, picture.bottom() - 42.0f, 142.0f, 34.0f};
        draw.panel(next, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 17.0f, 0.0f});
        ui.label("CHANGE MAP", next.centerX(), next.centerY(), 18.0f, colors::kInk, Align::kCenter, Face::kTitle);
        if (isNew("map/")) {
            redDot(draw, next.right() - 4.0f, next.y + 2.0f, seconds_);
        }
        if (ui.touch("change map", picture).clicked) {
            markSeen("map/");
            save_.map = at + 1 == maps.size() ? std::string(kAnyMap) : maps[any ? 0 : at + 1].id;
            store();
            mixer_.play(Sound::kClick);
        }
    }
    constexpr int kSizes[] = {1, 2, 4};
    const int chosen = save_.teamSize == 4 ? 2 : save_.teamSize - 1;
    const int next = ui.choices("team size", {"Solo", "Duo", "Squad"}, chosen, {card.x + 14.0f, card.y + 152.0f, card.w - 28.0f, 70.0f});
    if (next != chosen) {
        save_.teamSize = kSizes[next];
        store();
    }
}

std::vector<const Online::Person*> Game::partyFriends() const {
    std::vector<const Online::Person*> all;
    for (const Online::Person& p : online_.party()) {
        if (p.id != online_.id() && all.size() < 3) {
            all.push_back(&p);
        }
    }
    return all;
}

// Builds the heroes of the friends, one in a picture. Without them their memory is free again.
void Game::dressFriends(bool here) {
    const auto party = here ? partyFriends() : std::vector<const Online::Person*>{};
    bool gone = false;
    bool built = false;
    for (std::size_t i = 0; i < gpu_->friends.size(); ++i) {
        Gpu::Friend& place = gpu_->friends[i];
        std::string key;
        if (i < party.size()) {
            // An update can bring clothes that this phone did not know before.
            key = std::to_string(party[i]->id) + " " + std::to_string(content_.revision()) + "\n" + party[i]->look;
        }
        if (key == place.key || (built && !key.empty())) {
            continue;
        }
        gone = gone || !place.key.empty();
        place.key = key;
        if (key.empty()) {
            place.hero.destroy();
            continue;
        }
        // The server has looked already whether all this is really owned.
        std::string text = "warrior=1\nbody=0\n" + party[i]->look;
        std::istringstream lines(party[i]->look);
        for (std::string line; std::getline(lines, line);) {
            if (line.rfind("wear=", 0) == 0) {
                text += "\nown=" + line.substr(5);
            } else if (line.rfind("skin=", 0) == 0 && line.find(':') != std::string::npos) {
                text += "\nown=finish/" + line.substr(line.find(':') + 1);
            }
        }
        place.look = SaveData::fromText(text + "\n");
        const Item& clothes = kOutfits[place.look.wornOn(Shelf::kOutfit)];
        place.hero.build(clothes, kBlades[place.look.wornOn(Shelf::kBlade)], 1, &kHairs[place.look.wornOn(Shelf::kHair)]);
        place.hero.useModel(modelOf(clothes));
        built = true;
    }
    if (gone) {
        forgetModels();
    }
}

// The own name over the head of the hero, friends of the team beside him, and one button in front of him.
void Game::drawParty(Ui& ui) {
    const auto& party = online_.party();
    const bool together = party.size() >= 2;
    if (together && static_cast<int>(party.size()) > save_.teamSize) {
        save_.teamSize = party.size() > 2 ? 4 : 2;  // everybody has to fit in
        store();
    }
    UiRenderer& draw = ui.draw();
    const int places = save_.teamSize;
    const int here = together ? static_cast<int>(party.size()) : 1;
    const float middle = ui.width() * 0.5f;
    const auto stateOf = [&](const Online::Person& p) { return p.on == 2 ? "in a match" : p.id == online_.partyLeader() ? "leader" : "ready"; };
    {
        // Name and rank, just above the crown.
        const std::string name = account() ? online_.name() : "Guest " + std::to_string(save_.playerNumber);
        const float size = 30.0f * std::min(1.0f, 250.0f / std::max(1.0f, font_.measure(Face::kTitle, 30.0f, name)));
        const float wide = font_.measure(Face::kTitle, size, name) + 86.0f;
        // The camera goes back when friends are there.
        const float top = std::max(118.0f, LobbyScene::onScreen(view_, {0.0f, 1.93f, 0.0f}).y * ui.height() - 48.0f);
        const Rect tag{middle - wide * 0.5f, top, wide, 48.0f};
        draw.panel(tag, {Color{6, 12, 40, 165}, Color{6, 12, 40, 120}, colors::kGold.withAlpha(0.65f), 2.0f, 24.0f, 0.0f});
        draw.polygon({{middle - 9.0f, tag.bottom()}, {middle + 9.0f, tag.bottom()}, {middle, tag.bottom() + 10.0f}}, colors::kGold.withAlpha(0.65f));
        drawBadgePicture(ui, rankOf(levelFor(save_.points)), tag.x + 34.0f, tag.centerY(), 46.0f, 46.0f, 1.0f);
        ui.title(name, tag.x + 62.0f, tag.centerY(), size, colors::kWhite, Align::kLeft);
    }
    const auto friends = partyFriends();
    for (std::size_t i = 0; together && i < friends.size(); ++i) {
        const Online::Person& p = *friends[i];
        // Over the head, but never under the panels at the sides.
        const Point2 head = LobbyScene::onScreen(view_, LobbyScene::friendPlace(i) + Vec3{0.0f, 1.93f, 0.0f});
        const float w = 196.0f;
        const float x = std::clamp(middle + head.x * ui.height(), ui.left() + 336.0f + w * 0.5f, ui.right() - 408.0f - w * 0.5f);
        // The third one stands behind the first one, so his name is higher.
        const Rect r{x - w * 0.5f, head.y * ui.height() - (i == 2 ? 126.0f : 58.0f), w, 58.0f};
        const Color color = p.on == 2 ? colors::kGoldLight : colors::kGreen;
        glass(draw, r, color, 29.0f);
        drawBadgePicture(ui, rankOf(levelFor(p.points)), r.x + 32.0f, r.centerY(), 48.0f, 48.0f, 1.0f);
        ui.label(p.name, r.x + 60.0f, r.centerY() - 10.0f, 22.0f * std::min(1.0f, (w - 80.0f) / std::max(1.0f, font_.measure(Face::kTitle, 22.0f, p.name))), colors::kWhite, Align::kLeft, Face::kTitle);
        ui.label(stateOf(p), r.x + 60.0f, r.centerY() + 14.0f, 16.0f, color);
    }
    const bool full = here >= places && places > 1;
    const float y = 806.0f;
    const float wide = 268.0f;
    const float leave = together ? 130.0f : 0.0f;
    float x = middle - ((full ? 0.0f : wide) + leave) * 0.5f;
    if (!full) {
        const Rect r{x, y, wide - 8.0f, 60.0f};
        x += wide;
        const Ui::Touch t = ui.touch("party invite", r);
        const float beat = 0.60f + 0.25f * std::sin(seconds_ * 2.4f);
        glass(draw, t.held ? r.grown(-3.0f) : r, colors::kGoldLight.withAlpha(beat), 30.0f, t.held);
        draw.icon(Icon::kPlus, r.x + 34.0f, r.centerY(), 34.0f, colors::kGoldLight);
        ui.label("INVITE", r.x + 62.0f, r.centerY(), 27.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        if (places > 1) {
            ui.label(std::to_string(here) + "/" + std::to_string(places), r.right() - 24.0f, r.centerY(), 27.0f, colors::kGoldLight, Align::kRight, Face::kTitle);
        }
        if (t.clicked) {
            if (places < 2) {
                save_.teamSize = 2;  // a friend needs a place
                store();
            }
            if (account()) {
                suggestIn_ = 0.0f;
                openPopup(Popup::kFriends);
            } else if (online_.exists()) {
                openAccount();
            } else {
                toast("Friends come when the game server is online. Bots fill the team.");
            }
        }
    }
    if (together && ui.button("party leave", "LEAVE", {x, y + 2.0f, 122.0f, 56.0f}, colors::kRed, 21.0f) && canAsk()) {
        online_.ask("leave");
    }
}

void Game::drawLobby(Ui& ui) {
    UiRenderer& draw = ui.draw();
    // Soft shade behind the buttons, so that every sky gives good contrast.
    draw.quad({{-4.0f, -4.0f}, {ui.width() + 4.0f, -4.0f}, {ui.width() + 4.0f, 170.0f}, {-4.0f, 170.0f}}, {Color{4, 10, 36, 130}, Color{4, 10, 36, 130}, Color{4, 10, 36, 0}, Color{4, 10, 36, 0}});
    draw.quad({{-4.0f, 0.0f}, {ui.left() + 260.0f, 0.0f}, {ui.left() + 260.0f, 904.0f}, {-4.0f, 904.0f}}, {Color{4, 10, 36, 110}, Color{4, 10, 36, 0}, Color{4, 10, 36, 0}, Color{4, 10, 36, 110}});
    drawProfile(ui);
    drawMoney(ui);

    // Small round buttons at the right end.
    float x = ui.right() - 70.0f;
    const auto round = [&](std::string_view name, Icon icon, bool dot) {
        const Rect r{x, 18.0f - (1.0f - arrival(2)) * 140.0f, 62.0f, 62.0f};
        x -= 74.0f;
        const Ui::Touch t = ui.touch(name, r);
        glass(draw, r, colors::kLine, 31.0f, t.held);
        draw.icon(icon, r.centerX(), r.centerY(), 34.0f, colors::kWhite);
        if (dot) {
            redDot(draw, r.right() - 8.0f, r.y + 10.0f, seconds_);
        }
        return t.clicked;
    };
    if (round("lobby title", Icon::kExit, false)) {
        cancelSearch();
        openWardrobe(Wardrobe::kClosed);
        go(Screen::kTitle);
    }
    if (round("lobby settings", Icon::kGear, false)) {
        openPopup(Popup::kSettings);
    }
    if (round("lobby data", Icon::kDownload, app_.state != AppUpdate::State::kNone || (host_.downloadStatus().state == DownloadStatus::State::kIdle && host_.downloadStatus().total > 0))) {
        openUpdate();
    }
    if (round("lobby credits", Icon::kInfo, false)) {
        openPopup(Popup::kCredits);
    }

    if (wardrobe_ != Wardrobe::kClosed) {
        drawSkins(ui);
        return;
    }
    const bool busy = searching() || nextScreen_ == Screen::kMatchLoading;

    // Left: what to do beside playing.
    const std::vector<Json>& events = online_.cfg()["events"].list();
    const auto& claimed = online_.me()["claimed"].list();
    const bool present = account() && std::any_of(events.begin(), events.end(), [&](const Json& e) {
        return e["kind"].text() == "gift" && std::none_of(claimed.begin(), claimed.end(), [&](const Json& c) { return c.text() == e["id"].text(); });
    });
    struct Tile {
        const char* name;
        Art art;
        Color light;
        bool dot;
        Popup popup;
    };
    const Tile tiles[] = {{"SHOP", Art::kShop, rgb(0x58BCFF), isNew("shop/"), Popup::kShop}, {"LUCKY DRAW", Art::kLucky, colors::kGold, isNew("lucky/") || (today() > save_.lastFreeDraw && rules(false).on), Popup::kLucky},
                          {"EVENTS", Art::kEvents, rgb(0xFF7AB0), present || isNew("event/"), Popup::kEvents}, {"DAILY GIFT", Art::kGift, rgb(0xFF8A5A), save_.giftReady(today()), Popup::kGift},
                          {"ARMORY", Art::kArmory, rgb(0x9AE07A), false, Popup::kArmory}, {"FRIENDS", Art::kFriends, rgb(0xB48CFF), !online_.asks().empty(), Popup::kFriends}};
    for (std::size_t i = 0; i < std::size(tiles); ++i) {
        const Tile& tile = tiles[i];
        const Rect r{ui.left() + static_cast<float>(i % 2) * 140.0f, 156.0f + static_cast<float>(i / 2) * 134.0f, 130.0f, 124.0f};
        if (homeTile(ui, tile.name, tile.art, r, tile.light, tile.dot, static_cast<int>(i))) {
            if (tile.popup == Popup::kFriends && !account()) {
                if (online_.exists()) {
                    openAccount();
                } else {
                    toast("Friends come when the game server is online");
                }
                continue;
            }
            if (tile.popup == Popup::kShop) {
                markSeen("shop/");
            } else if (tile.popup == Popup::kLucky) {
                markSeen("lucky/");
            } else if (tile.popup == Popup::kEvents) {
                markSeen("event/");
            } else if (tile.popup == Popup::kFriends) {
                suggestIn_ = 0.0f;
            }
            gemDraw_ = false;
            topUp_ = false;
            shopScroll_ = 0.0f;
            openPopup(tile.popup);
        }
    }
    if (account()) {
        // How many friends are here right now.
        const Rect r{ui.left() - (1.0f - arrival(6)) * 420.0f, 566.0f, 270.0f, 46.0f};
        glass(draw, r, rgb(0xB48CFF), 23.0f);
        draw.panel({r.x + 18.0f, r.centerY() - 7.0f, 14.0f, 14.0f}, {colors::kGreen, colors::kGreen, {}, 0.0f, 7.0f, 0.0f});
        ui.label(std::to_string(online_.friendsOnline()) + (online_.friendsOnline() == 1 ? " friend online" : " friends online"), r.x + 44.0f, r.centerY(), 22.0f);
    }
    drawParty(ui);

    // Everything to wear and carry behind one button.
    const Rect all{ui.left(), 770.0f, 400.0f, 104.0f};
    const Ui::Touch t = ui.touch("WARDROBE", all);
    Rect r = t.held ? all.grown(-4.0f) : all;
    r.x -= (1.0f - arrival(7)) * 560.0f;
    const Color silk = rgb(0xC48CFF);
    glass(draw, r, silk, 30.0f, t.held);
    draw.setLight(true);
    draw.glow({r.x + 62.0f, r.centerY() - 16.0f, 32.0f, 32.0f}, silk.withAlpha(0.50f), 46.0f, 16.0f);
    draw.setLight(false);
    draw.art(Art::kWardrobe, r.x + 78.0f, r.centerY() - 12.0f + 3.0f * std::sin(seconds_ * 1.6f), t.held ? 148.0f : 136.0f);
    ui.title("WARDROBE", r.x + 152.0f, r.centerY() - 14.0f, 33.0f, colors::kWhite, Align::kLeft);
    ui.label("clothes, weapons, skins", r.x + 152.0f, r.centerY() + 22.0f, 18.0f, colors::kSoft);
    for (int i = 0; i < 2; ++i) {
        // Arrows that point the way.
        const float cx = r.right() - 40.0f + 13.0f * static_cast<float>(i), shine = 0.35f + 0.65f * std::max(0.0f, std::sin(seconds_ * 4.0f - static_cast<float>(i) * 0.9f));
        draw.polygon({{cx - 6.0f, r.centerY() - 14.0f}, {cx - 1.0f, r.centerY() - 14.0f}, {cx + 7.0f, r.centerY()}, {cx + 2.0f, r.centerY()}}, colors::kWhite.withAlpha(shine));
        draw.polygon({{cx + 2.0f, r.centerY()}, {cx + 7.0f, r.centerY()}, {cx - 1.0f, r.centerY() + 14.0f}, {cx - 6.0f, r.centerY() + 14.0f}}, colors::kWhite.withAlpha(shine));
    }
    sweep(draw, r, seconds_ + 1.0f, 5.5f, 0.18f);
    bool fresh = false;
    for (const char* key : {"outfit/", "hair/", "finish/", "charm/", "blade/", "pack/", "drop/", "sky/"}) {
        fresh = fresh || isNew(key);
    }
    if (fresh) {
        redDot(draw, r.right() - 10.0f, r.y + 10.0f, seconds_);
    }
    if (t.clicked) {
        openWardrobe(Wardrobe::kOutfits);
    }

    // What the hero has in the hands here.
    {
        const Rect d{ui.width() * 0.5f + 146.0f, 734.0f, 176.0f, 62.0f};
        const Ui::Touch t2 = ui.touch("lobby hold", d);
        glass(draw, d, rgb(0x62C8FF), 31.0f, t2.held);
        const char* name = save_.hold > 0 ? gunOf(save_.hold).name : "WEAPON";
        const Slot slot = gunOf(save_.hold).slot;
        draw.icon(save_.hold == 0 || slot == Slot::kMelee ? Icon::kSword : slot == Slot::kSide ? Icon::kPistol : Icon::kRifle, d.x + 34.0f, d.centerY(), 40.0f, save_.hold > 0 ? colors::kGoldLight : colors::kWhite);
        ui.label(name, d.x + 62.0f, d.centerY(), 24.0f * std::min(1.0f, 104.0f / font_.measure(Face::kTitle, 24.0f, name)), colors::kWhite, Align::kLeft, Face::kTitle);
        if (t2.clicked) {
            openPopup(Popup::kHold);
        }
    }

    // A little show before the match: every touch is the next dance.
    {
        const Rect d{ui.width() * 0.5f + 146.0f, 806.0f, 176.0f, 62.0f};
        const Ui::Touch t2 = ui.touch("lobby dance", d);
        const Color pink = homeDance_ >= 0 ? colors::kGold : rgb(0xFF7AB0);
        glass(draw, d, pink, 31.0f, t2.held);
        draw.icon(Icon::kDance, d.x + 34.0f, d.centerY(), 42.0f, homeDance_ >= 0 ? colors::kGoldLight : colors::kWhite);
        const char* name = homeDance_ >= 0 ? kDances[static_cast<std::size_t>(homeDance_)].name : "DANCE";
        ui.label(name, d.x + 62.0f, d.centerY(), 24.0f * std::min(1.0f, 104.0f / font_.measure(Face::kTitle, 24.0f, name)), colors::kWhite, Align::kLeft, Face::kTitle);
        if (t2.clicked) {
            homeDance_ = homeDance_ + 1 >= static_cast<int>(kDanceCount) ? -1 : homeDance_ + 1;
            homeDanceTime_ = 0.0f;
        }
    }

    drawSlides(ui);
    if (busy) {
        drawSearch(ui);
        if (ui.button("cancel search", "CANCEL", {ui.right() - 400.0f, 720.0f, 384.0f, 112.0f}, colors::kRed, 54.0f)) {
            cancelSearch();
            if (nextScreen_ == Screen::kMatchLoading) {
                net_.end();
                online_.ask("lobby");
            }
            go(Screen::kLobby);
        }
        return;
    }
    drawModeCard(ui);
    const Rect start{ui.right() - 420.0f + (1.0f - arrival(5)) * 520.0f, 706.0f, 400.0f, 138.0f};
    for (int i = 0; i < 2; ++i) {
        // Rings of light leave the button.
        const float k = std::fmod(seconds_ * 0.55f + 0.5f * static_cast<float>(i), 1.0f);
        const Color ringLight = colors::kGoldLight.withAlpha(0.55f * (1.0f - k) * (1.0f - k));
        draw.panel(start.grown(4.0f + 30.0f * k), {ringLight.withAlpha(0.0f), ringLight.withAlpha(0.0f), ringLight, 3.0f, 8.0f, start.h * 0.28f});
    }
    if (ui.goldButton("start", "START", start, Icon::kPlay, 84.0f)) {
        startSearch();
    }
    draw.art(Art::kShip, start.x + 16.0f + 4.0f * std::sin(seconds_ * 0.9f), start.y - 12.0f + 5.0f * std::sin(seconds_ * 1.8f), 104.0f);
    sweep(draw, {start.x + 24.0f, start.y, start.w - 48.0f, start.h}, seconds_, 3.2f, 0.45f);
}

}  // namespace totoyo
