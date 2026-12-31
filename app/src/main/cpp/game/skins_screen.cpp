// The skins of the player: things on the right, their finishes beside them, and the hero wears it all.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.h"
#include "game/shine.h"

namespace totoyo {
namespace {

struct Page {
    const char* name;
    Icon icon;
};
constexpr Page kPages[] = {{"", Icon::kClose}, {"CLOTHES", Icon::kShirt}, {"HAIR", Icon::kPerson}, {"WEAPON", Icon::kPistol}, {"BLADE", Icon::kSword},
                           {"RIDE", Icon::kTurtle}, {"BACKPACK", Icon::kBag}, {"DROP", Icon::kStar}, {"SKY", Icon::kSky}};
constexpr const char* kRides[] = {"Turtle"};
constexpr const char* kFilters[] = {"All qualities", "Rare", "Epic", "Legendary", "Mythic"};
constexpr float kFinger = 16.0f;  // a finger that moved more than this scrolls and does not tap

std::string number(int value) {
    std::string text = std::to_string(value);
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) {
        text.insert(static_cast<std::size_t>(i), ",");
    }
    return text;
}

}  // namespace

bool Game::pageKind(SkinKind* kind) const {
    switch (wardrobe_) {
        case Wardrobe::kOutfits: *kind = SkinKind::kOutfit; return true;
        case Wardrobe::kGuns: *kind = SkinKind::kGun; return true;
        case Wardrobe::kBlades: *kind = SkinKind::kBlade; return true;
        case Wardrobe::kRides: *kind = SkinKind::kRide; return true;
        case Wardrobe::kPacks: *kind = SkinKind::kPack; return true;
        default: return false;
    }
}

bool Game::pageShelf(Shelf* shelf) const {
    switch (wardrobe_) {
        case Wardrobe::kOutfits: *shelf = Shelf::kOutfit; return true;
        case Wardrobe::kHair: *shelf = Shelf::kHair; return true;
        case Wardrobe::kBlades: *shelf = Shelf::kBlade; return true;
        case Wardrobe::kPacks: *shelf = Shelf::kPack; return true;
        case Wardrobe::kDrops: *shelf = Shelf::kDrop; return true;
        case Wardrobe::kSkies: *shelf = Shelf::kSky; return true;
        default: return false;
    }
}

SaveData Game::trying() const {
    SaveData look = save_;
    SkinKind kind{};
    Shelf shelf{};
    if (pageShelf(&shelf)) {
        look.wear(shelf, item_);
    }
    if (pageKind(&kind)) {
        look.setFinish(kind, item_, finish_);
    }
    if (wardrobe_ == Wardrobe::kGuns) {
        look.charm = charm_;
    }
    return look;
}

void Game::openWardrobe(Wardrobe wardrobe) {
    cancelSearch();
    // Who leaves a page has seen what is on it.
    if (wardrobe_ != Wardrobe::kClosed && wardrobe != wardrobe_) {
        markSeen(pageKeyOf(wardrobe_));
        if (wardrobe_ == Wardrobe::kGuns) {
            markSeen("charm/");
        }
    }
    wardrobe_ = wardrobe;
    heroTurn_ = 0.0f;
    ornaments_ = false;
    sections_ = false;
    listScroll_ = cardScroll_ = 0.0f;
    charm_ = save_.charm;
    Shelf shelf{};
    item_ = pageShelf(&shelf) ? save_.wornOn(shelf) : wardrobe == Wardrobe::kGuns ? static_cast<std::size_t>(kDragonId) : 0;
    gunSection_ = 0;
    chooseItem(item_);
}

void Game::chooseItem(std::size_t item) {
    item_ = item;
    SkinKind kind{};
    finish_ = pageKind(&kind) ? save_.finishOn(kind, item) : 0;
    cardScroll_ = 0.0f;
    newCards_ = true;
    applyLook();
    applySky();
}

float Game::scroll(Ui& ui, Rect area, float value, float content) {
    if (ui.pressed() && area.contains(ui.finger())) {
        value -= ui.fingerMove().y;
    }
    return std::clamp(value, 0.0f, std::max(0.0f, content - area.h));
}

void Game::refreshPictures() {
    if (gpu_) {
        gpu_->match.pictures.dressUp(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles, save_);
    }
}

void Game::drawSkins(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    const float slide = (1.0f - panelOpen_) * 900.0f;
    const bool tapped = ui.fingerWay() < kFinger;
    SkinKind kind{};
    Shelf shelf{};
    const bool hasFinishes = pageKind(&kind);
    const bool onShelf = pageShelf(&shelf);
    // Clothes with an own body have their own hair too.
    const bool ownHair = (kOutfits[save_.wornOn(Shelf::kOutfit)].model != nullptr) && wardrobe_ == Wardrobe::kHair;

    // Pages on the right edge.
    const Rect rail{ui.right() - 118.0f + slide, 118.0f, 118.0f, 758.0f};
    ui.touch("skins rail", {rail.x, rail.y, 0.0f, 0.0f});
    draw.panel(rail, {Color{16, 26, 62, 225}, Color{8, 14, 38, 225}, colors::kLine.withAlpha(0.35f), 2.0f, 8.0f, 0.0f});
    constexpr int kCount = 8;
    const float step = rail.h / kCount;
    for (int i = 1; i <= kCount; ++i) {
        const Rect r{rail.x + 4.0f, rail.y + step * static_cast<float>(i - 1) + 2.0f, rail.w - 8.0f, step - 4.0f};
        const auto page = static_cast<Wardrobe>(i);
        const bool on = page == wardrobe_;
        if (on) {
            draw.panel(r, {rgb(0x2FA7A0), rgb(0x1B5C74), {}, 0.0f, 6.0f, 0.0f});
            draw.panel({r.x - 4.0f, r.y, 6.0f, r.h}, {colors::kGold, colors::kGold});
        }
        draw.icon(kPages[i].icon, r.centerX(), r.centerY() - 11.0f, 44.0f, on ? colors::kGoldLight : colors::kSoft);
        ui.label(kPages[i].name, r.centerX(), r.bottom() - 13.0f, 17.0f, on ? colors::kWhite : colors::kSoft, Align::kCenter, Face::kTitle);
        if (!on && isNew(pageKeyOf(page).empty() ? "-" : pageKeyOf(page))) {
            redDot(draw, r.right() - 14.0f, r.y + 14.0f, seconds_);
        }
        if (ui.touch(std::string("page ") + kPages[i].name, r).clicked && !on) {
            openWardrobe(page);
            return;
        }
    }

    // The things of this page.
    const Rect list{rail.x - 214.0f, rail.y, 206.0f, rail.h};
    const Rect panel{(hasFinishes ? list.x : rail.x) - 478.0f, rail.y, 470.0f, rail.h};
    if (hasFinishes) {
        std::vector<std::size_t> items;
        if (kind == SkinKind::kGun) {
            for (std::size_t i = 1; i < kGunCount; ++i) {
                if (static_cast<std::size_t>(kGuns[i].section) == gunSection_) {
                    items.push_back(i);
                }
            }
        } else {
            for (std::size_t i = 0; i < SaveData::itemsOf(kind); ++i) {
                if (onShelf && itemsOn(shelf).items[i].closed && !save_.owns(shelf, i) && i != item_) {
                    continue;
                }
                if (kind != SkinKind::kOutfit || kOutfits[i].woman == save_.woman) {
                    items.push_back(i);
                }
            }
            if (kind == SkinKind::kOutfit) {
                // Those with an own body come first, the newest at the top.
                std::stable_sort(items.begin(), items.end(), [](std::size_t a, std::size_t b) {
                    const bool one = kOutfits[a].model != nullptr;
                    const bool two = kOutfits[b].model != nullptr;
                    return one != two ? one : a >= kFirstOutfits.size() && b < kFirstOutfits.size();
                });
            }
        }
        draw.panel(list, {Color{20, 32, 74, 215}, Color{10, 17, 46, 215}, colors::kLine.withAlpha(0.35f), 2.0f, 8.0f, 0.0f});
        const Rect head{list.x + 6.0f, list.y + 6.0f, list.w - 12.0f, 56.0f};
        const bool guns = kind == SkinKind::kGun;
        draw.panel(head, {rgb(0x24407E), rgb(0x16285A), colors::kWhite.withAlpha(0.6f), 2.0f, 5.0f, 0.0f});
        ui.label(guns ? kSectionNames[gunSection_] : kPages[static_cast<int>(wardrobe_)].name, head.x + 16.0f, head.centerY(), 25.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        if (guns) {
            const float x = head.right() - 26.0f;
            const float y = head.centerY();
            draw.polygon({{x - 12.0f, y - 6.0f}, {x + 12.0f, y - 6.0f}, {x, y + 8.0f}}, colors::kWhite);
            if (ui.touch("sections", head).clicked) {
                sections_ = !sections_;
            }
        }
        const Rect area{list.x + 4.0f, list.y + 68.0f, list.w - 8.0f, list.h - 74.0f};
        if (sections_) {
            const float high = area.h / static_cast<float>(kSectionCount);
            for (std::size_t i = 0; i < kSectionCount; ++i) {
                const Rect r{area.x + 4.0f, area.y + high * static_cast<float>(i) + 3.0f, area.w - 8.0f, high - 6.0f};
                const bool on = i == gunSection_;
                draw.panel(r, {on ? colors::kGoldLight : rgb(0x24407E), on ? rgb(0xFFAE00) : rgb(0x16285A), {}, 0.0f, 6.0f, 0.0f});
                ui.label(kSectionNames[i], r.centerX(), r.centerY(), 27.0f, on ? colors::kInk : colors::kWhite, Align::kCenter, Face::kTitle);
                if (ui.touch(std::string("section ") + kSectionNames[i], r).clicked) {
                    sections_ = false;
                    gunSection_ = i;
                    listScroll_ = 0.0f;
                    for (std::size_t g = kGunCount; g-- > 1;) {
                        if (static_cast<std::size_t>(kGuns[g].section) == i) {
                            item_ = g;
                        }
                    }
                    chooseItem(item_);
                    return;
                }
            }
        } else {
            constexpr float kHigh = 134.0f;
            listScroll_ = scroll(ui, area, listScroll_, kHigh * static_cast<float>(items.size()));
            const auto place = [&](std::size_t i) { return Rect{area.x + 2.0f, area.y + kHigh * static_cast<float>(i) - listScroll_ + 2.0f, area.w - 4.0f, kHigh - 4.0f}; };
            const auto seen = [&](const Rect& r) { return r.bottom() > area.y && r.y < area.bottom(); };
            std::size_t clicked = kGunCount + 99;
            draw.clip(area);
            for (std::size_t i = 0; i < items.size(); ++i) {
                const Rect r = place(i);
                if (!seen(r)) {
                    continue;
                }
                const bool on = items[i] == item_;
                draw.panel(r, {on ? Color{52, 160, 170, 210} : Color{30, 46, 96, 150}, on ? Color{24, 80, 110, 210} : Color{14, 24, 60, 150}, on ? colors::kGold : colors::kWhite.withAlpha(0.12f), on ? 3.0f : 1.5f, 5.0f, 0.0f});
            }
            for (std::size_t i = 0; i < items.size(); ++i) {
                const Rect r = place(i);
                if (seen(r)) {
                    pictures.drawItem(draw, {r.centerX() - 60.0f, r.y - 4.0f, 120.0f, 120.0f}, kind, items[i]);
                }
            }
            for (std::size_t i = 0; i < items.size(); ++i) {
                const Rect r = place(i);
                if (!seen(r)) {
                    continue;
                }
                const std::string_view name = kind == SkinKind::kGun ? gunOf(static_cast<int>(items[i])).name : kind == SkinKind::kRide ? kRides[items[i]] : itemsOn(shelf).items[items[i]].name;
                draw.panel({r.x + 2.0f, r.bottom() - 40.0f, r.w - 4.0f, 38.0f}, {rgb(0x0A1230).withAlpha(0.0f), rgb(0x0A1230).withAlpha(0.9f)});
                const float size = 20.0f * std::min(1.0f, (r.w - 16.0f) / font_.measure(Face::kTitle, 20.0f, name));
                ui.label(name, r.x + 8.0f, r.bottom() - 17.0f, size, colors::kWhite, Align::kLeft, Face::kTitle);
                if (onShelf && !save_.owns(shelf, items[i])) {
                    draw.icon(Icon::kLock, r.right() - 24.0f, r.y + 24.0f, 30.0f, colors::kGoldLight);
                } else if (onShelf && save_.wornOn(shelf) == items[i]) {
                    draw.polygon({{r.x, r.y}, {r.x + 44.0f, r.y}, {r.x, r.y + 44.0f}}, colors::kGold);
                    draw.icon(Icon::kCheck, r.x + 14.0f, r.y + 14.0f, 22.0f, colors::kInk);
                }
                if (onShelf && isNew(itemKey(shelf, items[i]))) {
                    redDot(draw, r.x + 18.0f, r.y + 18.0f, seconds_);
                }
                const Rect inside{r.x, std::max(r.y, area.y), r.w, std::min(r.bottom(), area.bottom()) - std::max(r.y, area.y)};
                if (ui.touch("thing " + std::to_string(items[i]), inside).clicked && tapped) {
                    clicked = items[i];
                }
            }
            draw.unclip();
            if (clicked < kGunCount + 99 && clicked != item_) {
                chooseItem(clicked);
                return;
            }
        }
    }

    // Cards with a large picture of every finish, ornament, or of the things without finishes.
    draw.panel(panel, {Color{20, 32, 74, 225}, Color{10, 17, 46, 225}, colors::kLine.withAlpha(0.45f), 2.0f, 8.0f, 0.0f});
    const Rect finishTab{panel.x + 6.0f, panel.y + 6.0f, kind == SkinKind::kGun && hasFinishes ? panel.w * 0.5f - 9.0f : panel.w - 84.0f, 56.0f};
    const auto tab = [&](const char* text, Rect r, bool on) {
        draw.panel(r, {on ? rgb(0x2FA7A0) : rgb(0x1C3068), on ? rgb(0x1B5C74) : rgb(0x122250), {}, 0.0f, 5.0f, 0.0f});
        ui.label(text, r.centerX(), r.centerY(), 27.0f, on ? colors::kWhite : colors::kSoft, Align::kCenter, Face::kTitle);
        return ui.touch(text, r).clicked && !on;
    };
    const bool guns = hasFinishes && kind == SkinKind::kGun;
    if (guns) {
        const Rect second{finishTab.right() + 6.0f, finishTab.y, finishTab.w - 66.0f, finishTab.h};
        if (tab("Finish", finishTab, !ornaments_) || tab("Ornament", second, ornaments_)) {
            ornaments_ = !ornaments_;
            cardScroll_ = 0.0f;
            newCards_ = true;
            return;
        }
    } else {
        tab(hasFinishes ? "Finish" : kPages[static_cast<int>(wardrobe_)].name, finishTab, true);
    }
    if (ui.iconButton("skins close", Icon::kClose, {panel.right() - 66.0f, panel.y + 6.0f, 60.0f, 56.0f})) {
        openWardrobe(Wardrobe::kClosed);
        return;
    }
    float top = panel.y + 70.0f;
    const bool filtered = hasFinishes && !ornaments_;
    if (filtered) {
        const Rect quality{panel.x + 8.0f, top, 262.0f, 50.0f};
        const Rect mine{quality.right() + 8.0f, top, panel.w - quality.w - 24.0f, 50.0f};
        if (ui.button("filter quality", kFilters[filter_], quality, filter_ == 0 ? colors::kLine.withAlpha(0.6f) : kQualities[static_cast<std::size_t>(filter_ - 1)].color, 23.0f)) {
            filter_ = (filter_ + 1) % 5;
            cardScroll_ = 0.0f;
        }
        if (ui.button("filter owned", onlyMine_ ? "Owned" : "Show all", mine, onlyMine_ ? colors::kGreen : colors::kLine.withAlpha(0.6f), 23.0f)) {
            onlyMine_ = !onlyMine_;
            cardScroll_ = 0.0f;
        }
        top += 58.0f;
    }

    struct Card {
        std::size_t id;
        const char* name;
        Quality quality;
        int price;
        int diamonds;
        bool owned;
        bool worn;
    };
    std::vector<Card> cards;
    if (ornaments_) {
        for (std::size_t i = 0; i < kCharms.size(); ++i) {
            cards.push_back({i, kCharms[i].name, kCharms[i].quality, kCharms[i].price, 0, save_.ownsCharm(i), save_.charm == i});
        }
    } else if (hasFinishes) {
        for (std::size_t i = 0; i < kFinishes.size(); ++i) {
            const Finish& f = kFinishes[i];
            const bool owned = save_.ownsFinish(i);
            if ((kind == SkinKind::kGun ? suitsGun(f, item_) : suitsOthers(f)) && (filter_ == 0 || static_cast<int>(f.quality) == filter_ - 1) && (owned || (!onlyMine_ && !f.closed))) {
                cards.push_back({i, f.name, f.quality, f.price, f.diamonds, owned, save_.finishOn(kind, item_) == i});
            }
        }
    } else {
        for (std::size_t i = 0; i < (ownHair ? 0 : itemsOn(shelf).count); ++i) {
            const Item& it = itemsOn(shelf).items[i];
            if (it.closed && !save_.owns(shelf, i)) {
                continue;
            }
            cards.push_back({i, it.name, LuckyDraw::qualityOf(it.price), it.price, it.diamonds, save_.owns(shelf, i), save_.wornOn(shelf) == i});
        }
    }
    const std::size_t chosen = ornaments_ ? charm_ : hasFinishes ? finish_ : item_;
    const Rect area{panel.x + 6.0f, top, panel.w - 12.0f, panel.bottom() - 102.0f - top};
    constexpr float kHigh = 208.0f;
    cardScroll_ = scroll(ui, area, cardScroll_, kHigh * static_cast<float>(cards.size()));
    const auto place = [&](std::size_t i) { return Rect{area.x + 6.0f, area.y + kHigh * static_cast<float>(i) - cardScroll_ + 4.0f, area.w - 12.0f, kHigh - 10.0f}; };
    const auto seen = [&](const Rect& r) { return r.bottom() > area.y && r.y < area.bottom(); };
    draw.clip(area);
    for (std::size_t i = 0; i < cards.size(); ++i) {
        const Rect r = place(i);
        if (!seen(r)) {
            continue;
        }
        const Color color = kQualities[static_cast<std::size_t>(cards[i].quality)].color;
        const bool on = cards[i].id == chosen;
        draw.panel(r, {mix(color, rgb(0x120C24), 0.82f), mix(color, rgb(0x120C24), 0.38f), on ? colors::kGold : mix(color, colors::kWhite, 0.15f).withAlpha(0.7f), on ? 5.0f : 2.0f, 5.0f, 0.0f});
        // Light runs over the best ones.
        if (cards[i].quality >= Quality::kLegendary) {
            const float x = r.x + std::fmod(seconds_ * 210.0f + static_cast<float>(i) * 170.0f, r.w * 2.2f);
            if (x < r.right() - 74.0f) {
                draw.polygon({{x + 34.0f, r.y + 4.0f}, {x + 70.0f, r.y + 4.0f}, {x + 36.0f, r.bottom() - 4.0f}, {x, r.bottom() - 4.0f}}, colors::kWhite.withAlpha(0.07f));
            }
        }
    }
    for (std::size_t i = 0; i < cards.size(); ++i) {
        const Rect r = place(i);
        if (!seen(r)) {
            continue;
        }
        if (hasFinishes) {
            const float w = (r.h - 14.0f) * 2.0f;
            pictures.drawLarge(draw, {r.centerX() - w * 0.5f, r.y + 2.0f, w, w * 0.5f}, cards[i].id);
        } else {
            drawPrize(ui, {Prize::Kind::kItem, shelf, cards[i].id, 0, cards[i].quality}, {r.centerX() - 90.0f, r.y + 2.0f, 180.0f, 180.0f}, 1.0f);
        }
    }
    std::size_t clicked = 999;
    for (std::size_t i = 0; i < cards.size(); ++i) {
        const Rect r = place(i);
        if (!seen(r)) {
            continue;
        }
        const Card& card = cards[i];
        const Color color = kQualities[static_cast<std::size_t>(card.quality)].color;
        draw.panel({r.x + 5.0f, r.bottom() - 52.0f, r.w - 10.0f, 46.0f}, {rgb(0x0A1230).withAlpha(0.0f), rgb(0x0A1230).withAlpha(0.85f)});
        ui.label(card.name, r.x + 16.0f, r.bottom() - 22.0f, 24.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        if (isNew(ornaments_ ? charmKey(card.id) : hasFinishes ? finishKey(card.id) : itemKey(shelf, card.id))) {
            redDot(draw, r.x + 20.0f, r.y + 20.0f, seconds_);
        }
        if (card.worn) {
            draw.polygon({{r.x, r.y}, {r.x + 62.0f, r.y}, {r.x, r.y + 62.0f}}, colors::kGold);
            draw.icon(Icon::kCheck, r.x + 20.0f, r.y + 20.0f, 30.0f, colors::kInk);
        }
        ui.label(kQualities[static_cast<std::size_t>(card.quality)].name, r.right() - 14.0f, r.y + 22.0f, 20.0f, mix(color, colors::kWhite, 0.4f), Align::kRight, Face::kTitle);
        if (card.owned) {
            ui.label(card.worn ? "In use" : "Owned", r.right() - 14.0f, r.bottom() - 22.0f, 20.0f, card.worn ? colors::kGreen : colors::kSoft, Align::kRight);
        } else if (hasFinishes && !ornaments_ && kFinishes[card.id].onlyDrawn()) {
            ui.label("Lucky Draw", r.right() - 14.0f, r.bottom() - 22.0f, 21.0f, colors::kGoldLight, Align::kRight, Face::kTitle);
        } else {
            drawPrice(ui, card.price, card.diamonds, r.right() - 14.0f, r.bottom() - 22.0f, 23.0f);
        }
        const Rect inside{r.x, std::max(r.y, area.y), r.w, std::min(r.bottom(), area.bottom()) - std::max(r.y, area.y)};
        if (ui.touch("skin card " + std::to_string(card.id), inside).clicked && tapped) {
            clicked = card.id;
        }
    }
    draw.unclip();
    if (cards.empty()) {
        ui.label(ownHair ? save_.woman ? "She keeps her own hair." : "This warrior keeps his own hair." : "Nothing here yet.", area.centerX(), area.centerY(), 26.0f, colors::kSoft, Align::kCenter);
    }
    if (clicked != 999 && clicked != chosen) {
        if (ornaments_) {
            charm_ = clicked;
        } else if (hasFinishes) {
            finish_ = clicked;
        } else {
            chooseItem(clicked);
        }
        return;
    }
    if (ownHair) {
        ui.button("skin worn", "IN USE", {panel.x + 12.0f, panel.bottom() - 90.0f, panel.w - 24.0f, 78.0f}, colors::kGreen, 34.0f);
    } else {
        drawSkinAction(ui, {panel.x + 12.0f, panel.bottom() - 90.0f, panel.w - 24.0f, 78.0f});
    }

    if (wardrobe_ == Wardrobe::kOutfits) {
        drawHeroCard(ui);
    }

    // What is looked at, below the hero.
    const std::string_view name = ownHair ? kOutfits[save_.wornOn(Shelf::kOutfit)].name : kind == SkinKind::kGun && hasFinishes ? gunOf(static_cast<int>(item_)).name
                                  : kind == SkinKind::kRide && hasFinishes ? kRides[item_] : itemsOn(shelf).items[item_].name;
    const float x = (ui.left() + panel.x - slide) * 0.5f;
    ui.title(name, x, 806.0f, 40.0f, colors::kWhite.withAlpha(panelOpen_));
    if (hasFinishes) {
        const Finish& f = kFinishes[finish_];
        ui.title(f.name, x, 850.0f, 27.0f, mix(kQualities[static_cast<std::size_t>(f.quality)].color, colors::kWhite, 0.45f).withAlpha(panelOpen_));
    }
    if (wardrobe_ == Wardrobe::kGuns && panelOpen_ > 0.9f) {
        // This one can also be in the hands of the hero at home.
        const bool on = save_.hold == static_cast<int>(item_);
        const Rect r{x - 150.0f, 696.0f, 300.0f, 60.0f};
        if (ui.button("hold this", on ? "IN THE LOBBY" : "SHOW IN LOBBY", r, on ? colors::kGreen : colors::kGold, 26.0f) && !on) {
            holdAtHome(static_cast<int>(item_));
        }
    }
    ui.touch("skins back", {panel.x, panel.y, ui.width() - panel.x, panel.h});  // touches here must not turn the hero
}

// The two characters, what the clothes are, and buttons to see all sides.
void Game::drawHeroCard(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const char* const title = kOutfits[item_].name;
    const Item& story = kOutfits[item_];
    const Quality quality = kOutfits[item_].model != nullptr ? Quality::kMythic : LuckyDraw::qualityOf(kOutfits[item_].price);
    const Color color = kQualities[static_cast<std::size_t>(std::max(quality, Quality::kEpic))].color;
    const float open = panelOpen_;
    const Rect box{ui.left() - (1.0f - open) * 380.0f, 150.0f, 318.0f, 414.0f};
    draw.panel(box, {rgb(0x1E1450).withAlpha(0.72f * open), rgb(0x0A0A2A).withAlpha(0.72f * open), mix(color, colors::kWhite, 0.2f).withAlpha(0.55f * open), 2.0f, 8.0f, 0.0f});
    draw.panel({box.x, box.y, 6.0f, box.h}, {color, mix(color, rgb(0x2A1A6A), 0.6f)});
    // Male or female.
    const float half = (box.w - 52.0f) * 0.5f;
    for (std::size_t i = 0; i < kBodies.size(); ++i) {
        const Rect r{box.x + 22.0f + static_cast<float>(i) * (half + 8.0f), box.y + 18.0f, half, 64.0f};
        const bool on = save_.woman == (i == 1);
        const Color tone = i == 1 ? rgb(0xE85A9C) : rgb(0x3A8CF0);
        draw.panel(r, {(on ? tone : rgb(0x24306A)).withAlpha(open), (on ? mix(tone, rgb(0x2A1A6A), 0.45f) : rgb(0x141C48)).withAlpha(open),
                       (on ? colors::kGold : colors::kWhite.withAlpha(0.25f)).withAlpha(on ? open : 0.25f * open), on ? 3.0f : 1.5f, 7.0f, 0.0f});
        draw.icon(Icon::kPerson, r.x + 22.0f, r.centerY(), 30.0f, on ? colors::kWhite : colors::kSoft);
        ui.label(kBodies[i], r.x + 40.0f, r.centerY(), 21.0f, on ? colors::kWhite : colors::kSoft, Align::kLeft, Face::kTitle);
        if (ui.touch(std::string("body ") + kBodies[i], r).clicked && !on) {
            save_.woman = i == 1;
            store();
            chooseItem(save_.wornOn(Shelf::kOutfit));
        }
    }
    const char* rank = kQualities[static_cast<std::size_t>(std::max(quality, Quality::kEpic))].name;
    const Rect tag{box.x + 22.0f, box.y + 100.0f, font_.measure(Face::kTitle, 20.0f, rank) + 26.0f, 30.0f};
    draw.panel(tag, {mix(color, colors::kWhite, 0.25f), color, {}, 0.0f, 5.0f, 0.0f});
    ui.label(rank, tag.centerX(), tag.centerY(), 20.0f, colors::kInk, Align::kCenter, Face::kTitle);
    const float size = 36.0f * std::min(1.0f, (box.w - 40.0f) / font_.measure(Face::kTitle, 36.0f, title));
    ui.label(title, box.x + 22.0f, box.y + 160.0f, size, colors::kWhite, Align::kLeft, Face::kTitle);
    ui.label(story.power, box.x + 22.0f, box.y + 196.0f, 21.0f, mix(color, colors::kWhite, 0.55f));
    float y = box.y + 236.0f;
    for (const char* line : story.lines) {
        ui.label(line, box.x + 22.0f, y, 20.0f, colors::kSoft);
        y += 28.0f;
    }
    // All sides. Dragging with a finger turns freely.
    constexpr const char* kSides[] = {"FRONT", "SIDE", "BACK"};
    constexpr float kTurns[] = {0.0f, 1.5707963f, 3.1415927f};
    const float w = (box.w - 44.0f - 16.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        const Rect r{box.x + 22.0f + static_cast<float>(i) * (w + 8.0f), box.bottom() - 62.0f, w, 46.0f};
        const bool on = std::fabs(std::remainder(heroTurn_ - kTurns[i], 6.2831853f)) < 0.2f;
        draw.panel(r, {on ? rgb(0x8A5CFF) : rgb(0x2A2468), on ? rgb(0x4A6CFF) : rgb(0x181848), colors::kWhite.withAlpha(on ? 0.7f : 0.2f), 1.5f, 6.0f, 0.0f});
        ui.label(kSides[i], r.centerX(), r.centerY(), 20.0f, on ? colors::kWhite : colors::kSoft, Align::kCenter, Face::kTitle);
        if (ui.touch(std::string("side ") + kSides[i], r).clicked) {
            // The shortest way around.
            heroTurn_ += std::remainder(kTurns[i] - heroTurn_, 6.2831853f);
        }
    }
}

void Game::drawSkinAction(Ui& ui, Rect rect) {
    SkinKind kind{};
    Shelf shelf{};
    const bool hasFinishes = pageKind(&kind);
    const bool onShelf = pageShelf(&shelf);
    const auto buy = [&](const char* name, const std::string& key, int price, int diamonds, const auto& pay) {
        const bool gems = diamonds > 0;
        const bool clicked = ui.button("skin buy", "BUY  " + number(gems ? diamonds : price) + (gems ? "    " : ""), rect, gems ? rgb(0x58BCFF) : colors::kGold, 34.0f);
        if (gems) {
            const float half = font_.measure(Face::kTitle, 34.0f, "BUY  " + number(diamonds) + "    ") * 0.5f;
            shine::gem(ui.draw(), rect.centerX() + half - 2.0f, rect.centerY(), 34.0f);
        }
        if (clicked && account()) {
            askToBuy(key, price, diamonds);
            return false;
        }
        if (clicked) {
            if (!pay()) {
                mixer_.play(Sound::kError);
                toast(gems ? "You need " + number(diamonds - save_.diamonds) + " more diamonds" : "You need " + number(price - save_.coins) + " more coins");
                return false;
            }
            mixer_.play(Sound::kCoin);
            toast(std::string(name) + " is yours");
            return true;
        }
        return false;
    };
    const auto keep = [&] {
        store();
        refreshPictures();
        newCards_ = true;
    };
    if (ornaments_) {
        if (!save_.ownsCharm(charm_)) {
            if (buy(kCharms[charm_].name, charmKey(charm_), kCharms[charm_].price, 0, [&] { return save_.buyCharm(charm_); })) {
                save_.charm = charm_;
                keep();
            }
        } else if (save_.charm == charm_) {
            ui.button("skin worn", "IN USE", rect, colors::kGreen, 34.0f);
        } else if (ui.button("skin use", "USE", rect, colors::kLine.withAlpha(1.0f), 34.0f)) {
            save_.charm = charm_;
            keep();
        }
        return;
    }
    if (onShelf) {
        const Item& it = itemsOn(shelf).items[item_];
        if (it.needsGameData && !content_.has(it.file)) {
            if (ui.button("get data", "GET THE UPDATE", rect, colors::kGold, 34.0f)) {
                openPopup(Popup::kGameData);
            }
            return;
        }
        if (!save_.owns(shelf, item_)) {
            if (buy(it.name, itemKey(shelf, item_), it.price, it.diamonds, [&] { return save_.buy(shelf, item_); })) {
                save_.wear(shelf, item_);
                keep();
            }
            return;
        }
    }
    const bool finishOwned = !hasFinishes || save_.ownsFinish(finish_);
    if (!finishOwned && kFinishes[finish_].onlyDrawn()) {
        // Not for sale: only the stars have it.
        if (ui.button("skin draw", "IN LUCKY DRAW", rect, colors::kGold, 34.0f)) {
            openPopup(Popup::kLucky);
        }
        return;
    }
    if (!finishOwned) {
        if (buy(kFinishes[finish_].name, finishKey(finish_), kFinishes[finish_].price, kFinishes[finish_].diamonds, [&] { return save_.buyFinish(finish_); })) {
            save_.setFinish(kind, item_, finish_);
            if (onShelf) {
                save_.wear(shelf, item_);
            }
            keep();
        }
        return;
    }
    const bool worn = (!onShelf || save_.wornOn(shelf) == item_) && (!hasFinishes || save_.finishOn(kind, item_) == finish_);
    // A finish can also go on everything at once.
    Rect first = rect;
    if (hasFinishes && kind != SkinKind::kOutfit && suitsOthers(kFinishes[finish_])) {
        first.w = rect.w * 0.52f;
        const Rect second{first.right() + 10.0f, rect.y, rect.w - first.w - 10.0f, rect.h};
        if (ui.button("skin all", "USE ON ALL", second, colors::kLine.withAlpha(0.7f), 25.0f)) {
            save_.finishEverywhere(finish_);
            keep();
            mixer_.play(Sound::kConfirm);
            toast(std::string(kFinishes[finish_].name) + " is on everything");
        }
    }
    if (worn) {
        ui.button("skin worn", "IN USE", first, colors::kGreen, 34.0f);
    } else if (ui.button("skin use", "USE", first, colors::kLine.withAlpha(1.0f), 34.0f)) {
        if (onShelf) {
            save_.wear(shelf, item_);
        }
        if (hasFinishes) {
            save_.setFinish(kind, item_, finish_);
        }
        keep();
    }
}

void Game::drawSlides(Ui& ui) {
    // Event pictures that change by themselves, or with a finger. The ones of the server come first.
    UiRenderer& draw = ui.draw();
    struct Slide {
        std::string small;
        std::string title;
        std::string button;
        std::string go;
        std::string picture;
        int own = -1;  // one of the app
        Color light;
        Prize prize{};
        std::string effect{};  // moving light behind the prize, or over the picture
    };
    static const Slide kOwn[] = {{"NEW LUCKY BOX", "Khmer Dragon", "OPEN", "box", "", 0, rgb(0x2E7BFF)},
                                 {"MYTHIC FINISH", "Angkor Glory", "LOOK", "finish/angkor", "", 1, rgb(0xE8A030)},
                                 {"NEW CHARACTER", "", "CHOOSE", "", "", 2, rgb(0xE86AC0)},
                                 {"NEW HAIR", "Colors of the sky", "TRY IT", "hair/star", "", 3, rgb(0x4AC0F0)},
                                 {"LEGENDARY", "Frozen Heart", "LOOK", "finish/ice", "", 4, rgb(0x9ADCFF)}};
    // The last clothes that came with an update, or else the Fire Mage.
    const std::size_t newest = kOutfits.size() - 1;
    std::vector<Slide> slides;
    const Json& cfg = online_.cfg();
    for (const Json& j : cfg["slides"].list()) {
        Slide s{j["small"].text(), j["title"].text(), j["button"].text(), j["go"].text(), j["picture"].text(), -1, colorText(j["color"].text(), colors::kGold)};
        if (!j["item"].text().empty()) {
            s.prize = prizeOf(j["item"].text(), 0);
        }
        s.effect = j["effect"].text();
        slides.push_back(std::move(s));
    }
    if (slides.empty() || cfg["appSlides"].yes()) {
        slides.insert(slides.end(), std::begin(kOwn), std::end(kOwn));
    }
    const int count = static_cast<int>(slides.size());
    slide_ %= count;
    const Rect box{ui.right() - 400.0f + (1.0f - arrival(3)) * 480.0f, 120.0f, 392.0f, 270.0f};
    const Ui::Touch touch = ui.touch("event slide", box);
    if (touch.held) {
        slideDrag_ += ui.fingerMove().x;
        slideTime_ = 0.0f;
    } else if (slideDrag_ != 0.0f) {
        if (std::fabs(slideDrag_) > 60.0f && count > 1) {
            slide_ += slideDrag_ < 0.0f ? 1 : count - 1;
            slideFrom_ = slideDrag_ < 0.0f ? 1.0f + slideDrag_ / box.w : -1.0f + slideDrag_ / box.w;
        } else {
            slideFrom_ = slideDrag_ / box.w;
        }
        slide_ %= count;
        slideDrag_ = 0.0f;
    }
    slideTime_ += stepSeconds_;
    if (slideTime_ > 4.5f) {
        slideTime_ = 0.0f;
        slide_ = (slide_ + 1) % count;
        slideFrom_ = count > 1 ? 1.0f : 0.0f;
    }
    slideFrom_ *= std::exp(-stepSeconds_ * 8.0f);
    const float shift = slideFrom_ + slideDrag_ / box.w;
    const Color light = slides[static_cast<std::size_t>(slide_)].light;
    draw.glow(box, light.withAlpha(0.45f), 20.0f, 10.0f);
    draw.clip(box);
    bool loaded = false;
    for (int k = -1; k <= 1; ++k) {
        const float x = box.x + (static_cast<float>(k) + shift) * box.w;
        if (x >= box.right() || x + box.w <= box.x) {
            continue;
        }
        const int which = (slide_ + k + count) % count;
        const Slide& s = slides[static_cast<std::size_t>(which)];
        const Color dark = mix(s.light, rgb(0x0A0A20), 0.78f);
        // A picture is read once, and only one in a frame.
        Backdrop* picture = nullptr;
        if (!s.picture.empty()) {
            if (const auto found = gpu_->slides.find(s.picture); found != gpu_->slides.end()) {
                picture = &found->second;
            } else if (!loaded && content_.has(s.picture)) {
                loaded = true;
                picture = &gpu_->slides[s.picture];
                picture->show({s.picture}, [this](const std::string& name) { return content_.load(name); });
            }
        }
        const Rect whole{x, box.y, box.w, box.h};
        // Each slide has its own moving picture.
        static const char kOwnPicture[16] = {};
        const Rect square{x, box.centerY() - box.w * 0.5f, box.w, box.w};
        const auto effect = [&](float opacity) {
            paintEffect(ui, s.effect, &kOwnPicture[which % 16], square, s.light, mix(s.light, colors::kWhite, 0.5f), 0.4f, opacity, false);
        };
        if (picture != nullptr && picture->ready()) {
            draw.panel(whole, {dark, dark});
            picture->drawIn(draw, whole);
            effect(0.35f);
        } else {
            draw.panel(whole, {mix(dark, s.light, 0.35f), dark});
            effect(1.0f);
            const float cx = x + box.w * 0.62f;
            const float cy = box.y + box.h * 0.46f;
            for (int i = 0; i < (s.effect.empty() ? 12 : 0); ++i) {
                const float a = seconds_ * 0.15f + static_cast<float>(i) * 0.5235988f;
                draw.polygon({{cx, cy}, {cx + std::cos(a) * 420.0f, cy + std::sin(a) * 420.0f}, {cx + std::cos(a + 0.22f) * 420.0f, cy + std::sin(a + 0.22f) * 420.0f}}, s.light.withAlpha(0.13f));
            }
            draw.glow({cx - 60.0f, cy - 60.0f, 120.0f, 120.0f}, s.light.withAlpha(0.6f), 80.0f, 60.0f);
            for (int i = 0; i < 12; ++i) {
                const float t = std::fmod(seconds_ * (0.12f + 0.02f * static_cast<float>(i % 5)) + static_cast<float>(i) * 0.37f, 1.0f);
                const float px = x + std::fmod(static_cast<float>(i) * 97.0f + t * 60.0f, box.w);
                draw.icon(Icon::kStar, px, box.bottom() - t * box.h * 1.1f, 7.0f + static_cast<float>(i % 4) * 4.0f, mix(s.light, colors::kWhite, 0.5f).withAlpha(0.7f * (1.0f - t)));
            }
            const float bob = 6.0f * std::sin(seconds_ * 1.7f + static_cast<float>(which));
            const Rect art{cx - 128.0f + shift * 60.0f, cy - 128.0f + bob, 256.0f, 256.0f};
            const Thumbnails& pictures = gpu_->match.pictures;
            switch (s.own) {
                case 0: pictures.drawFeature(draw, art, 0); break;
                case 1: pictures.drawFeature(draw, art, 1); break;
                case 2: pictures.drawItem(draw, art, SkinKind::kOutfit, newest); break;
                case 3: pictures.drawHair(draw, art, 8); break;
                case 4: pictures.drawFeature(draw, art, 4); break;
                default:
                    if (s.prize.kind != Prize::Kind::kCoins) {
                        drawPrize(ui, s.prize, {art.x + 28.0f, art.y + 28.0f, 200.0f, 200.0f}, 1.0f);
                    }
                    break;
            }
        }
        const std::string title = s.own == 2 ? std::string(kOutfits[newest].name) : s.title;
        if (!title.empty() || !s.small.empty()) {
            draw.panel({x, box.bottom() - 96.0f, box.w, 96.0f}, {dark.withAlpha(0.0f), dark.withAlpha(0.92f)});
        }
        if (!s.small.empty()) {
            if (picture != nullptr) {
                draw.panel({x, box.y, box.w, 60.0f}, {dark.withAlpha(0.8f), dark.withAlpha(0.0f)});
            }
            ui.label(s.small, x + 20.0f, box.y + 30.0f, 23.0f, mix(s.light, colors::kWhite, 0.55f), Align::kLeft, Face::kTitle);
        }
        const float wide = font_.measure(Face::kTitle, 36.0f, title);
        ui.title(title, x + 20.0f, box.bottom() - 48.0f, 36.0f * std::min(1.0f, 350.0f / std::max(1.0f, wide)), colors::kWhite, Align::kLeft);
        const std::string button = s.button;
        if (!button.empty()) {
            const Rect sign{x + box.w - 128.0f, box.bottom() - 108.0f, 112.0f, 34.0f};
            draw.panel(sign, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 6.0f, 6.0f});
            ui.label(button, sign.centerX(), sign.centerY(), 18.0f, colors::kInk, Align::kCenter, Face::kTitle);
        }
    }
    draw.unclip();
    draw.panel(box, {Color{0, 0, 0, 0}, Color{0, 0, 0, 0}, mix(light, colors::kWhite, 0.4f), 3.0f, 6.0f, 0.0f});
    for (int i = 0; i < count; ++i) {
        const bool on = i == slide_;
        const float w = on ? 26.0f : 10.0f;
        const float x = box.x + 24.0f + static_cast<float>(i) * 18.0f + (i > slide_ ? 16.0f : 0.0f);
        const Color color = on ? colors::kGold : colors::kWhite.withAlpha(0.5f);
        draw.panel({x, box.bottom() - 18.0f, w, 8.0f}, {color, color, {}, 0.0f, 4.0f, 0.0f});
    }
    if (touch.clicked && ui.fingerWay() < kFinger) {
        const Slide& s = slides[static_cast<std::size_t>(slide_)];
        if (s.own == 2) {
            save_.woman = kOutfits[newest].woman;
            store();
            openWardrobe(Wardrobe::kOutfits);
            chooseItem(newest);
        } else {
            goTo(s.go);
        }
    }
}

}  // namespace totoyo
