// The backpack screen of the match: everything the player carries, with ways to use and drop it.
#include <algorithm>
#include <cmath>

#include "game/game.h"

namespace totoyo {
namespace {

struct Rarity {
    const char* name;
    Color color;
};
constexpr Rarity kCommon{"Common", rgb(0x7FC97F)};
constexpr Rarity kRare{"Rare", rgb(0x4FB4FF)};
constexpr Rarity kEpic{"Epic", rgb(0xD25CFF)};
constexpr Rarity kLegendary{"Legendary", rgb(0xFFB52E)};

struct LootText {
    Rarity rarity;
    const char* lines[3];
};

constexpr Rarity kGradeLooks[] = {kCommon, kRare, kEpic, kLegendary};

LootText textOf(Loot loot) {
    switch (loot) {
        case Loot::kRifleAmmo: return {kCommon, {"Rounds for rifles and", "machine guns. One round", "needs 1 space."}};
        case Loot::kPistolAmmo: return {kCommon, {"Rounds for pistols and", "SMGs. One round needs", "1 space."}};
        case Loot::kShellAmmo: return {kCommon, {"For shotguns.", "One shell needs", "2 space."}};
        case Loot::kHeavyAmmo: return {kRare, {"For sniper rifles, DMRs", "and strong pistols.", "One needs 2 space."}};
        case Loot::kArrowAmmo: return {kCommon, {"For bows, crossbows and", "the harpoon. One needs", "2 space."}};
        case Loot::kCellAmmo: return {kEpic, {"Energy for lasers,", "plasma and magic.", "One needs 1 space."}};
        case Loot::kRocketAmmo: return {kEpic, {"For launchers and", "cannons. One needs", "8 space."}};
        case Loot::kGrenade: return {kRare, {"Explodes after 2.6", "seconds. Hold its button", "to aim. Needs 10 space."}};
        case Loot::kMedkit: return {kRare, {"Heals 75 health in 3", "seconds.", "Needs 15 space."}};
        case Loot::kDrink: return {kCommon, {"Heals 25 health and", "fills your energy.", "Needs 5 space."}};
        case Loot::kScope: return {kEpic, {"", "", ""}};  // its own words
        default: return {kCommon, {"", "", ""}};  // guns and backpacks have their own words
    }
}

Rarity rarityOf(const Item& item) {
    if (item.id == kPacks[0].id) {
        return kEpic;  // free, but the best looking of the first ones
    }
    return item.price == 0 ? kRare : item.price < 700 ? kEpic : kLegendary;
}

// A panel with cut corners and a bright edge.
void cutPanel(UiRenderer& draw, Rect r, Color top, Color bottom, Color edge, float cut, float line) {
    const auto corners = [](Rect q, float c) {
        return std::vector<Point2>{{q.x + c, q.y},         {q.right() - c, q.y},      {q.right(), q.y + c},
                                   {q.right(), q.bottom() - c}, {q.right() - c, q.bottom()}, {q.x + c, q.bottom()},
                                   {q.x, q.bottom() - c},  {q.x, q.y + c}};
    };
    draw.polygon(corners(r, cut), edge);
    const Rect inner = r.grown(-line);
    draw.polygon(corners(inner, cut - line * 0.4f), bottom);
    // The lighter upper half.
    const Rect upper{inner.x + cut, inner.y, inner.w - cut * 2.0f, inner.h * 0.6f};
    draw.panel(upper, {top, bottom, {}, 0.0f, 0.0f, 0.0f});
}

}  // namespace

std::vector<Game::BagTile> Game::bagTiles() const {
    std::vector<BagTile> tiles;
    const Inventory& bag = match_.battle().bag();
    const auto addShelf = [&](Shelf shelf, BagTile::Kind kind) {
        // The one in use comes first.
        const std::size_t worn = save_.wornOn(shelf);
        tiles.push_back({kind, Loot::kBackpack, worn, 1, true});
        for (std::size_t i = 0; i < itemsOn(shelf).count; ++i) {
            if (i != worn && save_.owns(shelf, i) && (shelf != Shelf::kOutfit || kOutfits[i].woman == save_.woman)) {
                tiles.push_back({kind, Loot::kBackpack, i, 1, false});
            }
        }
    };
    if (bagPage_ == BagPage::kCharacter) {
        addShelf(Shelf::kOutfit, BagTile::Kind::kOutfit);
        return tiles;
    }
    if (bagTab_ == BagTab::kGift) {
        return tiles;
    }
    const auto add = [&](BagTab tab, Loot loot) {
        const int count = bag.count(loot);
        if (count > 0 && (bagTab_ == BagTab::kAll || bagTab_ == tab)) {
            if (!isGun(loot)) {
                tiles.push_back({BagTile::Kind::kLoot, loot, 0, count, false});
                return;
            }
            for (const Slot slot : {Slot::kMain, Slot::kSecond, Slot::kSide, Slot::kMelee}) {
                if (lootOf(slot) == loot && bag.owns(slot)) {
                    tiles.push_back({BagTile::Kind::kLoot, loot, static_cast<std::size_t>(bag.gun(slot)), 1, bag.current() == slot, slot});
                }
            }
        }
    };
    if (bagTab_ == BagTab::kAll) {
        tiles.push_back({BagTile::Kind::kPack, Loot::kBackpack, save_.wornOn(Shelf::kPack), 1, true});
    }
    add(BagTab::kWeapon, Loot::kMainGun);
    add(BagTab::kWeapon, Loot::kSideGun);
    add(BagTab::kWeapon, Loot::kMeleeGun);
    add(BagTab::kWeapon, Loot::kGrenade);
    for (std::size_t i = 0; i < kAmmoCount; ++i) {
        add(BagTab::kItem, lootOf(static_cast<Ammo>(i)));
    }
    add(BagTab::kSupply, Loot::kMedkit);
    add(BagTab::kSupply, Loot::kDrink);
    for (int kind = 0; kind <= Inventory::kBestScope; ++kind) {
        if (bag.scopes(kind) > 0 && (bagTab_ == BagTab::kAll || bagTab_ == BagTab::kWeapon)) {
            tiles.push_back({BagTile::Kind::kLoot, Loot::kScope, static_cast<std::size_t>(kind), bag.scopes(kind), bag.scopesOnGuns(kind) > 0});
        }
    }
    if (bagTab_ == BagTab::kAll) {
        for (std::size_t i = 0; i < kPacks.size(); ++i) {
            if (i != save_.wornOn(Shelf::kPack) && save_.owns(Shelf::kPack, i)) {
                tiles.push_back({BagTile::Kind::kPack, Loot::kBackpack, i, 1, false});
            }
        }
    }
    return tiles;
}

Slot Game::scopeSlot(int kind) const {
    const Inventory& bag = match_.battle().bag();
    const Slot first = bag.current() == Slot::kSecond ? Slot::kSecond : Slot::kMain;
    const Slot other = first == Slot::kMain ? Slot::kSecond : Slot::kMain;
    return bag.owns(first) && Inventory::scopeFits(bag.gun(first), kind) ? first : other;
}

void Game::useBagTile(const BagTile& tile) {
    Inventory& bag = match_.battle().bag();
    if (tile.kind == BagTile::Kind::kPack || tile.kind == BagTile::Kind::kOutfit) {
        save_.wear(tile.kind == BagTile::Kind::kPack ? Shelf::kPack : Shelf::kOutfit, tile.item);
        store();
        applyLook();
        mixer_.play(Sound::kConfirm);
        return;
    }
    if (tile.loot == Loot::kScope) {
        // On the gun in the hands if it fits there, otherwise on the other one. Another touch takes it off.
        const int kind = static_cast<int>(tile.item);
        const Slot slot = scopeSlot(kind);
        if (bag.scopeOn(slot) == kind) {
            bag.unmount(slot);
        } else {
            bag.mount(slot, kind);
        }
        mixer_.play(Sound::kSwitch);
        return;
    }
    if (isGun(tile.loot)) {
        bag.stopHealing();
        bag.select(tile.slot);
        mixer_.play(Sound::kSwitch);
    } else if (bag.startHealing(tile.loot)) {
        // Healing takes time in the match, so the screen makes way.
        mixer_.play(Sound::kSwitch);
        popup_ = Popup::kNone;
    } else {
        mixer_.play(Sound::kError);
        toast(tile.loot == Loot::kMedkit ? "Your health is full" : "You do not need this now");
    }
}

void Game::drawBagDetails(Ui& ui, Rect rect, const BagTile& tile) {
    const Inventory& bag = match_.battle().bag();
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    const bool pack = tile.kind == BagTile::Kind::kPack;
    const bool outfit = tile.kind == BagTile::Kind::kOutfit;
    const Item* item = pack ? &kPacks[tile.item] : outfit ? &kOutfits[tile.item] : nullptr;
    const LootText text = textOf(tile.loot);
    const Rarity rarity = item != nullptr ? rarityOf(*item)
                          : isGun(tile.loot) ? kGradeLooks[static_cast<int>(gunOf(static_cast<int>(tile.item)).grade)] : text.rarity;
    const float middle = rect.centerX();
    const bool useless = item == nullptr && match_.battle().useless(tile.loot, tile.loot == Loot::kScope ? Inventory::amountOf(static_cast<int>(tile.item)) : tile.count);

    // Light around the picture, and a ring it stands on.
    const float pulse = 0.5f + 0.5f * std::sin(seconds_ * 2.2f);
    draw.glow({middle - 60.0f, rect.y + 90.0f, 120.0f, 120.0f}, rarity.color.withAlpha(0.42f + 0.10f * pulse), 95.0f, 60.0f);
    for (int i = 0; i < 2; ++i) {
        const float w = 122.0f - 26.0f * static_cast<float>(i);
        std::vector<Point2> outer;
        for (int k = 0; k < 40; ++k) {
            const float a = static_cast<float>(k) / 40.0f * 6.2831853f;
            outer.push_back({middle + std::cos(a) * w, rect.y + 258.0f + std::sin(a) * w * 0.24f});
        }
        draw.polygon(outer, rarity.color.withAlpha(i == 0 ? 0.38f : 0.45f));
    }
    const Rect picture{middle - 135.0f, rect.y + 8.0f, 270.0f, 270.0f};
    const int level = std::max(1, bag.packLevel());
    if (pack) {
        pictures.drawPack(draw, picture, tile.item, bag.packLevel() == 0 ? 3 : level);
    } else if (outfit) {
        draw.icon(Icon::kShirt, middle, rect.y + 150.0f, 190.0f, kOutfits[tile.item].main);
        draw.icon(Icon::kStar, middle, rect.y + 150.0f, 70.0f, kOutfits[tile.item].accent);
    } else {
        if (isGun(tile.loot)) {
            pictures.drawGun(draw, picture, static_cast<int>(tile.item));
        } else if (tile.loot == Loot::kScope) {
            pictures.drawScope(draw, picture, Inventory::amountOf(static_cast<int>(tile.item)), useless ? 0.45f : 1.0f);
        } else {
            pictures.draw(draw, picture, tile.loot, useless ? 0.45f : 1.0f);
        }
    }

    if (useless) {
        drawNoSign(draw, middle + 92.0f, rect.y + 62.0f, 32.0f);
    }
    const bool scope = item == nullptr && tile.loot == Loot::kScope;
    const int kind = static_cast<int>(tile.item);
    const std::string name = item != nullptr ? item->name : scope ? "Scope x" + std::to_string(kind + 1) : lootName(tile.loot, static_cast<int>(tile.item));
    const float width = ui.font().measure(Face::kTitle, 31.0f, name);
    ui.label(name, rect.x + 18.0f, rect.y + 328.0f, 31.0f * std::min(1.0f, (rect.w - 36.0f) / width),
             mix(rarity.color, colors::kWhite, 0.25f), Align::kLeft, Face::kTitle);
    const Rect chip{rect.x + 18.0f, rect.y + 352.0f, ui.font().measure(Face::kBody, 22.0f, rarity.name) + 62.0f, 38.0f};
    draw.panel(chip, {mix(rarity.color, colors::kInk, 0.45f), mix(rarity.color, colors::kInk, 0.65f),
                      rarity.color.withAlpha(0.8f), 2.0f, 6.0f, 0.0f});
    draw.icon(Icon::kGem, chip.x + 25.0f, chip.centerY(), 24.0f, mix(rarity.color, colors::kWhite, 0.4f));
    ui.label(rarity.name, chip.x + 46.0f, chip.centerY(), 22.0f);

    std::string lines[3];
    if (pack) {
        if (bag.packLevel() == 0) {
            lines[0] = "Your design. Find a";
            lines[1] = "backpack on the island";
            lines[2] = "to wear it.";
        } else {
            lines[0] = "Backpack level " + std::to_string(level) + " of 3.";
            lines[1] = "Carries " + std::to_string(bag.space() - Inventory::kSpace[0]) + " more.";
            lines[2] = level == 3 ? "This is the best one." : "Level 3 is the best.";
        }
    } else if (outfit) {
        lines[0] = "Your clothes. More of";
        lines[1] = "them are in the store";
        lines[2] = "of the lobby.";
    } else {
        std::copy(std::begin(text.lines), std::end(text.lines), std::begin(lines));
        if (scope) {
            const Slot slot = scopeSlot(kind);
            const bool on = bag.scopeOn(slot) == kind;
            lines[0] = kind <= 2 ? "For SMGs, rifles and" : kind <= 3 ? "For rifles, snipers and" : kind <= 5 ? "For rifles, machine guns" : "Only for sniper rifles";
            lines[1] = kind <= 2 ? "snipers." : kind <= 3 ? "more, not for SMGs." : kind <= 5 ? "and snipers." : "and DMRs.";
            lines[2] = on ? std::string("On: ") + gunOf(bag.gun(slot)).name : bag.owns(slot) && Inventory::scopeFits(bag.gun(slot), kind) ? "It is in the bag." : "Find a gun for it.";
        }
        if (isGun(tile.loot)) {
            const Gun& gun = gunOf(static_cast<int>(tile.item));
            lines[0] = gun.category;
            lines[1] = std::string("Section ") + kSectionNames[static_cast<int>(gun.section)];
            const int sight = bag.sight(tile.slot);
            lines[1] = sight != Inventory::kNoSight ? "With scope x" + std::to_string(sight + 1) : takesScope(static_cast<int>(tile.item)) ? "No scope yet" : lines[1];
            lines[2] = "Damage " + std::to_string(static_cast<int>(gun.damage)) + (gun.pellets > 1 ? " x " + std::to_string(gun.pellets) : "");
        }
    }
    float y = rect.y + 420.0f;
    for (const std::string& line : lines) {
        ui.label(line, rect.x + 18.0f, y, 23.0f, rgb(0xD5DEF8));
        y += 31.0f;
    }

    // One large button for what can be done with it.
    const char* action = nullptr;
    if (scope && !useless && match_.battle().fits(Loot::kScope, Inventory::amountOf(kind)) > 0) {
        action = bag.scopeOn(scopeSlot(kind)) == kind ? "TAKE OFF" : "PUT ON";
    }
    if (item != nullptr || isGun(tile.loot)) {
        action = "EQUIP";
    } else if (tile.loot == Loot::kMedkit || tile.loot == Loot::kDrink) {
        action = "USE";
    }
    const Rect button{rect.x + 16.0f, rect.bottom() - 90.0f, rect.w - 32.0f, 72.0f};
    if (useless) {
        const Color red = rgb(0xFF4A44);
        draw.panel(button, {rgb(0x4A1424), rgb(0x2E0C1A), red.withAlpha(0.8f), 2.5f, 10.0f, 0.0f});
        ui.label("NOT FOR YOUR GUNS", button.centerX(), button.centerY(), 23.0f, rgb(0xFFB4AE), Align::kCenter, Face::kTitle);
    } else if (tile.inUse && !scope) {
        ui.button("bag action", "IN USE", button, colors::kGreen, 34.0f);
    } else if (action != nullptr) {
        const Ui::Touch touch = ui.touch("bag action", button);
        draw.glow(button, colors::kGold.withAlpha(0.35f), 18.0f, 8.0f);
        cutPanel(draw, touch.held ? button.grown(-3.0f) : button, colors::kGoldLight, rgb(0xFFB800), rgb(0xFFF3B8), 14.0f, 3.0f);
        ui.label(action, button.centerX(), button.centerY(), 38.0f, colors::kInk, Align::kCenter, Face::kTitle);
        if (touch.clicked) {
            useBagTile(tile);
        }
    }
}

void Game::drawBagGrid(Ui& ui, Rect area, const std::vector<BagTile>& tiles) {
    constexpr int kColumns = 4;
    constexpr float kGap = 9.0f;
    const float w = (area.w - kGap * (kColumns - 1)) / kColumns;
    const float h = (area.h - kGap * 3.0f) / 4.0f;
    const auto place = [&](int i) {
        return Rect{area.x + static_cast<float>(i % kColumns) * (w + kGap),
                    area.y + static_cast<float>(i / kColumns) * (h + kGap), w, h};
    };
    UiRenderer& draw = ui.draw();
    const auto fitOf = [this](const BagTile& tile) {
        const int amount = tile.loot == Loot::kScope ? Inventory::amountOf(static_cast<int>(tile.item)) : tile.count;
        return tile.kind != BagTile::Kind::kLoot ? 0 : match_.battle().useless(tile.loot, amount) ? -1 : match_.battle().fits(tile.loot, amount);
    };
    const int cells = std::max(16, static_cast<int>(tiles.size()));
    for (int i = 0; i < std::min(cells, 16); ++i) {
        const Rect r = place(i);
        const bool filled = i < static_cast<int>(tiles.size());
        const bool chosen = filled && tiles[static_cast<std::size_t>(i)].same(bagChosen_);
        if (chosen) {
            draw.glow(r, colors::kGold.withAlpha(0.65f), 14.0f, 8.0f);
        }
        // Green: for the gun in the hands. Blue: for another one. Red: for none of them.
        const int fit = filled ? fitOf(tiles[static_cast<std::size_t>(i)]) : 0;
        const Color tone = fit < 0 ? rgb(0xFF4A44) : fit == 2 ? rgb(0x3CE07A) : rgb(0x3FA8FF);
        const Color edge = chosen ? colors::kGold : fit != 0 ? tone.withAlpha(0.85f) : filled ? rgb(0x3C5CB4) : Color{60, 92, 180, 90};
        const float part = fit == 0 ? 0.0f : 0.24f;
        draw.panel(r, {filled ? mix(rgb(0x16265C), tone, part) : Color{16, 28, 70, 130}, filled ? mix(rgb(0x0D1740), tone, part * 0.4f) : Color{12, 20, 54, 130}, edge,
                       chosen ? 4.0f : 2.5f, 7.0f, 0.0f});
        if (filled) {
            const std::string name = "bag tile " + std::to_string(i);
            if (ui.touch(name, r).clicked) {
                bagChosen_ = tiles[static_cast<std::size_t>(i)];
            }
        }
    }
    const float side = std::min(w, h) - 10.0f;
    for (std::size_t i = 0; i < tiles.size() && i < 16; ++i) {
        const BagTile& tile = tiles[i];
        const Rect r = place(static_cast<int>(i));
        const Rect square{r.centerX() - side * 0.5f, r.centerY() - side * 0.5f, side, side};
        const float opacity = fitOf(tile) < 0 ? 0.38f : 1.0f;
        if (tile.kind == BagTile::Kind::kLoot) {
            if (isGun(tile.loot)) {
                gpu_->match.pictures.drawGun(draw, square, static_cast<int>(tile.item));
            } else if (tile.loot == Loot::kScope) {
                gpu_->match.pictures.drawScope(draw, square, Inventory::amountOf(static_cast<int>(tile.item)), opacity);
            } else {
                gpu_->match.pictures.draw(draw, square, tile.loot, opacity);
            }
        } else if (tile.kind == BagTile::Kind::kPack) {
            const int level = match_.battle().bag().packLevel();
            gpu_->match.pictures.drawPack(draw, square, tile.item, level == 0 ? 3 : level);
        }
    }
    for (std::size_t i = 0; i < tiles.size() && i < 16; ++i) {
        const BagTile& tile = tiles[i];
        const Rect r = place(static_cast<int>(i));
        if (tile.kind == BagTile::Kind::kOutfit) {
            draw.icon(Icon::kShirt, r.centerX(), r.centerY(), 92.0f, mix(kOutfits[tile.item].main, colors::kWhite, 0.10f));
            draw.icon(Icon::kStar, r.centerX(), r.centerY(), 34.0f, kOutfits[tile.item].accent);
        }
        if (fitOf(tile) < 0) {
            drawNoSign(draw, r.right() - 24.0f, r.y + 24.0f, 15.0f);
        }
        const bool scope = tile.kind == BagTile::Kind::kLoot && tile.loot == Loot::kScope;
        if (scope) {
            ui.title("x" + std::to_string(tile.item + 1), r.x + 12.0f, r.y + 24.0f, 29.0f, colors::kGoldLight, Align::kLeft);
        }
        if (const int sight = tile.kind == BagTile::Kind::kLoot && isGun(tile.loot) ? match_.battle().bag().sight(tile.slot) : Inventory::kNoSight; sight != Inventory::kNoSight) {
            ui.title("x" + std::to_string(sight + 1), r.x + 12.0f, r.y + 24.0f, 24.0f, colors::kGoldLight, Align::kLeft);
        }
        if (tile.inUse) {
            draw.icon(Icon::kCheck, r.right() - 26.0f, r.bottom() - 24.0f, 30.0f, colors::kGold);
        } else if (!scope || tile.count > 1) {
            ui.title(std::to_string(tile.count), r.right() - 14.0f, r.bottom() - 24.0f, 29.0f, colors::kWhite, Align::kRight);
        }
    }
}

void Game::drawBackpack(Ui& ui) {
    UiRenderer& draw = ui.draw();
    constexpr float kWidth = 1180.0f;
    const Rect box{(ui.width() - kWidth) * 0.5f, 18.0f, kWidth, 864.0f};
    const Rect body{box.x, box.y, box.w, 768.0f};
    const Color blue = colors::kLine.withAlpha(1.0f);
    draw.glow(body, rgb(0x2C6BFF).withAlpha(0.55f), 34.0f, 10.0f);
    cutPanel(draw, body, rgb(0x14255E), rgb(0x0B1436), rgb(0x46B4FF), 22.0f, 3.5f);
    // Header with light stripes.
    const Rect header{body.x + 5.0f, body.y + 5.0f, body.w - 10.0f, 74.0f};
    draw.panel(header, {rgb(0x1E4BB4), rgb(0x12265F), {}, 0.0f, 14.0f, 0.0f});
    for (int i = 0; i < 4; ++i) {
        const float x = header.x + 430.0f + 46.0f * static_cast<float>(i);
        draw.panel({x, header.y, 14.0f + 9.0f * static_cast<float>(i), header.h},
                   {rgb(0x59B8FF).withAlpha(0.34f - 0.06f * static_cast<float>(i)),
                    rgb(0x59B8FF).withAlpha(0.05f), {}, 0.0f, 0.0f, 50.0f});
    }
    draw.icon(Icon::kBag, header.x + 56.0f, header.centerY(), 64.0f, colors::kWhite);
    constexpr const char* kHeads[] = {"BACKPACK", "CHARACTER"};
    ui.title(kHeads[static_cast<int>(bagPage_)], header.x + 104.0f, header.centerY(), 50.0f, colors::kWhite, Align::kLeft);
    const Rect close{header.right() - 78.0f, header.y + 5.0f, 66.0f, 64.0f};
    const Ui::Touch closing = ui.touch("bag close", close);
    draw.icon(Icon::kClose, close.centerX(), close.centerY(), closing.held ? 38.0f : 44.0f, colors::kWhite);

    // Pages on the right.
    const float top = body.y + 92.0f;
    const Rect rail{body.right() - 154.0f, top, 144.0f, body.bottom() - top - 14.0f};
    draw.panel({rail.x - 7.0f, rail.y, 2.0f, rail.h}, {blue.withAlpha(0.5f), blue.withAlpha(0.15f)});
    struct Page {
        const char* name;
        Icon icon;
    };
    constexpr Page kPages[] = {{"BACKPACK", Icon::kBag}, {"CHARACTER", Icon::kShirt}, {"ARMORY", Icon::kRifle},
                               {"SETTING", Icon::kGear}};
    for (int i = 0; i < 4; ++i) {
        const Rect r{rail.x, rail.y + 26.0f + 150.0f * static_cast<float>(i), rail.w, 136.0f};
        const bool on = i == static_cast<int>(bagPage_);
        if (on) {
            draw.panel(r, {colors::kGold.withAlpha(0.08f), colors::kGold.withAlpha(0.38f), {}, 0.0f, 0.0f, 0.0f});
            draw.panel({r.x - 3.0f, r.y, 5.0f, r.h}, {colors::kGold, colors::kGold});
            draw.panel({r.right() - 2.0f, r.y, 5.0f, r.h}, {colors::kGold, colors::kGold});
        }
        const Ui::Touch touch = ui.touch(std::string("bag page ") + kPages[i].name, r);
        const Color ink = on ? colors::kGold : touch.held ? blue : rgb(0xD5DEF8);
        draw.icon(kPages[i].icon, r.centerX(), r.y + 52.0f, 62.0f, ink);
        ui.label(kPages[i].name, r.centerX(), r.y + 108.0f, 23.0f, ink, Align::kCenter, Face::kTitle);
        if (touch.clicked && i == 2) {
            openPopup(Popup::kArmory);
        } else if (touch.clicked && i < 2) {
            bagPage_ = static_cast<BagPage>(i);
            bagTab_ = BagTab::kAll;
            const std::vector<BagTile> first = bagTiles();
            if (!first.empty()) {
                bagChosen_ = first[0];
            }
        } else if (touch.clicked) {
            openPopup(Popup::kSettings);
        }
    }

    const Rect details{body.x + 14.0f, top, 296.0f, body.bottom() - top - 14.0f};
    draw.panel(details, {rgb(0x14225A), rgb(0x0A1130), rgb(0x2A3F84), 2.0f, 8.0f, 0.0f});
    const Rect right{details.right() + 16.0f, top, rail.x - 22.0f - details.right() - 16.0f, details.h};
    Rect grid = right;
    if (bagPage_ == BagPage::kBackpack) {
        constexpr const char* kTabs[] = {"ALL", "WEAPON", "ITEM", "SUPPLY", "GIFT"};
        const float each = (right.w - 4.0f * 9.0f) / 5.0f;
        for (int i = 0; i < 5; ++i) {
            const Rect r{right.x + static_cast<float>(i) * (each + 9.0f), right.y, each, 54.0f};
            const bool on = i == static_cast<int>(bagTab_);
            if (on) {
                draw.panel(r, {colors::kGoldLight, rgb(0xFFB800), {}, 0.0f, 7.0f, 0.0f});
            } else {
                draw.panel(r, {rgb(0x0C1538), rgb(0x0A1130), {}, 0.0f, 7.0f, 0.0f});
            }
            ui.label(kTabs[i], r.centerX(), r.centerY(), 26.0f, on ? colors::kInk : rgb(0xD5DEF8), Align::kCenter, Face::kTitle);
            if (ui.touch(std::string("bag tab ") + kTabs[i], r).clicked) {
                bagTab_ = static_cast<BagTab>(i);
                const std::vector<BagTile> first = bagTiles();
                if (!first.empty()) {
                    bagChosen_ = first[0];
                }
            }
        }
        grid.y += 66.0f;
        grid.h -= 66.0f;
    }

    std::vector<BagTile> tiles = bagTiles();
    // The chosen thing may be used up. Counts change all the time.
    const auto chosen = std::find_if(tiles.begin(), tiles.end(), [&](const BagTile& t) { return t.same(bagChosen_); });
    if (chosen != tiles.end()) {
        bagChosen_ = *chosen;
    } else if (!tiles.empty()) {
        bagChosen_ = tiles[0];
    }
    if (bagTab_ == BagTab::kGift) {
        draw.icon(Icon::kGift, right.centerX(), right.centerY() - 70.0f, 150.0f, rgb(0x3C5CB4));
        ui.title("NO GIFTS YET", right.centerX(), right.centerY() + 44.0f, 44.0f, colors::kGoldLight);
        ui.label("Lucky Draw will bring gifts soon.", right.centerX(), right.centerY() + 98.0f, 27.0f, colors::kSoft, Align::kCenter);
        ui.label("Nothing to show", details.centerX(), details.centerY(), 25.0f, colors::kSoft.withAlpha(0.6f), Align::kCenter);
    } else {
        drawBagGrid(ui, grid, tiles);
        if (tiles.empty()) {
            ui.label(bagPage_ == BagPage::kCharacter ? "Snow Angel has her own look." : "Nothing here yet. Look for items inside houses.", grid.centerX(), grid.centerY(), 27.0f, colors::kSoft,
                     Align::kCenter);
        } else {
            drawBagDetails(ui, details, bagChosen_);
        }
    }

    // Below: drop, and how full the bag is.
    const Rect row{box.x, body.bottom() + 12.0f, box.w, 80.0f};
    const Color dark = rgb(0x0A1130);
    draw.panel(row.grown(5.0f), {dark, dark, {}, 0.0f, 12.0f, 0.0f});
    const Inventory& bag = match_.battle().bag();
    const bool canDrop = !tiles.empty() && bagPage_ == BagPage::kBackpack && bagTab_ != BagTab::kGift &&
                         bagChosen_.kind == BagTile::Kind::kLoot;
    const auto dropButton = [&](std::string_view name, const char* text, Rect r, int amount) {
        const Ui::Touch touch = ui.touch(name, r);
        const Color ink = canDrop ? colors::kWhite : colors::kSoft.withAlpha(0.35f);
        cutPanel(draw, r, touch.held && canDrop ? rgb(0x2A56B8) : rgb(0x14255E), rgb(0x0D1740),
              canDrop ? rgb(0x46B4FF) : Color{70, 110, 180, 120}, 12.0f, 3.0f);
        draw.icon(Icon::kTrash, r.x + 52.0f, r.centerY(), 42.0f, ink);
        ui.label(text, r.x + 88.0f, r.centerY(), 32.0f, ink, Align::kLeft, Face::kTitle);
        if (touch.clicked && canDrop) {
            if (isGun(bagChosen_.loot)) {
                match_.battle().bag().select(bagChosen_.slot);  // the one that was touched
            }
            match_.drop(bagChosen_.loot, bagChosen_.loot == Loot::kScope ? Inventory::amountOf(static_cast<int>(bagChosen_.item)) : amount);
        }
    };
    const bool ammo = bagChosen_.loot == Loot::kRifleAmmo || bagChosen_.loot == Loot::kPistolAmmo || bagChosen_.loot == Loot::kCellAmmo;
    dropButton("bag drop all", "DROP ALL", {row.x, row.y, 266.0f, row.h}, bag.count(bagChosen_.loot));
    dropButton("bag drop", ammo ? "DROP 30" : "DROP 1", {row.x + 282.0f, row.y, 250.0f, row.h}, ammo ? 30 : 1);

    const Rect more{row.right() - 78.0f, row.y + 1.0f, 78.0f, 78.0f};
    const float part = static_cast<float>(bag.used()) / static_cast<float>(bag.space());
    ui.title(std::to_string(bag.used()) + "/" + std::to_string(bag.space()), more.x - 22.0f, row.y + 28.0f, 38.0f,
             part > 0.965f ? rgb(0xFF8A80) : colors::kWhite, Align::kRight);
    match_.drawBagBar(ui, {more.x - 322.0f, row.y + 54.0f, 300.0f, 20.0f}, 20.0f, 1.0f);
    const Ui::Touch plus = ui.touch("bag more", more);
    cutPanel(draw, more, plus.held ? rgb(0x2A56B8) : rgb(0x14255E), rgb(0x0D1740), rgb(0x46B4FF), 12.0f, 3.0f);
    draw.icon(Icon::kPlus, more.centerX(), more.centerY(), 44.0f, colors::kWhite);
    if (plus.clicked) {
        const int level = bag.packLevel();
        toast(level == Inventory::kBestPack
                  ? "You have the best backpack"
                  : "Find a level " + std::to_string(level + 1) + " backpack for " +
                        std::to_string(Inventory::kSpace[level + 1]) + " space");
    }
    if (closing.clicked) {
        popup_ = Popup::kNone;
    }
}

}  // namespace totoyo
