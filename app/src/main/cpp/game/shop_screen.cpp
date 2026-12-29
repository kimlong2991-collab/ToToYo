// The shop: special things that cost diamonds.
#include <algorithm>
#include <cmath>

#include "core/number_text.h"
#include "game/game.h"
#include "game/shine.h"

namespace totoyo {

using namespace shine;

void Game::drawPrice(Ui& ui, int price, int diamonds, float right, float y, float size) {
    const std::string text = moneyText(diamonds > 0 ? diamonds : price);
    ui.label(text, right, y, size, diamonds > 0 ? rgb(0xA8ECFF) : colors::kGoldLight, Align::kRight, Face::kTitle);
    const float x = right - font_.measure(Face::kTitle, size, text) - size * 0.75f;
    if (diamonds > 0) {
        gem(ui.draw(), x, y, size * 1.05f);
    } else {
        ui.draw().icon(Icon::kCoin, x, y, size * 1.1f, colors::kGold);
    }
}

void Game::drawShop(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float width = ui.width();
    draw.panel({-10.0f, -10.0f, width + 20.0f, ui.height() + 20.0f}, {rgb(0x0B1440), rgb(0x123A78)});
    for (int i = 0; i < 40; ++i) {
        const float x = std::fmod(props::chance(i * 3) * width + seconds_ * (3.0f + 8.0f * props::chance(i * 5)), width);
        const float beat = 0.4f + 0.6f * std::fabs(std::sin(seconds_ * (0.6f + props::chance(i * 11)) + static_cast<float>(i)));
        sparkle(draw, x, props::chance(i * 7) * ui.height(), 3.0f + 7.0f * props::chance(i * 13), rgb(0xBFE8FF).withAlpha(0.5f * beat));
    }
    if (ui.iconButton("shop close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        popup_ = Popup::kNone;
        return;
    }
    ui.title(topUp_ ? "TOP UP" : "DIAMOND SHOP", ui.left() + 100.0f, 58.0f, 54.0f, rgb(0xA8ECFF), Align::kLeft);
    if (online_.exists()) {
        const int page = ui.choices("shop page", {"Things", "Top up"}, topUp_ ? 1 : 0, {ui.right() - 640.0f, 28.0f, 380.0f, 60.0f});
        if ((page == 1) != topUp_) {
            topUp_ = page == 1;
            shopScroll_ = 0.0f;
        }
    }
    const Rect money{ui.right() - 230.0f, 28.0f, 220.0f, 60.0f};
    ui.glass(money, 10.0f, rgb(0x58BCFF).withAlpha(0.8f));
    gem(draw, money.x + 38.0f, money.centerY(), 40.0f);
    ui.label(moneyText(save_.diamonds), money.right() - 26.0f, money.centerY(), 32.0f, colors::kWhite, Align::kRight, Face::kTitle);

    if (topUp_) {
        drawTopUp(ui, {ui.left(), 112.0f, ui.right() - ui.left(), 768.0f});
        return;
    }
    // Everything that costs diamonds, the newest first.
    std::vector<Prize> things;
    for (const Prize& prize : LuckyDraw::prizes()) {
        if (prize.diamonds > 0) {
            things.push_back(prize);
        }
    }
    std::stable_sort(things.begin(), things.end(), [](const Prize& a, const Prize& b) {
        return a.kind != b.kind ? a.kind == Prize::Kind::kItem : a.kind == Prize::Kind::kItem && a.shelf != b.shelf ? a.shelf < b.shelf : a.item > b.item;
    });
    const Rect area{ui.left(), 112.0f, ui.right() - ui.left() - 330.0f, 768.0f};
    const int columns = std::max(3, static_cast<int>(area.w / 275.0f));
    const float w = (area.w - 14.0f * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    constexpr float kHigh = 330.0f;
    const auto rows = static_cast<float>((things.size() + static_cast<std::size_t>(columns) - 1) / static_cast<std::size_t>(columns));
    shopScroll_ = scroll(ui, area, shopScroll_, rows * kHigh);
    const auto place = [&](std::size_t i) {
        return Rect{area.x + static_cast<float>(i % static_cast<std::size_t>(columns)) * (w + 14.0f), area.y + static_cast<float>(i / static_cast<std::size_t>(columns)) * kHigh - shopScroll_, w, kHigh - 14.0f};
    };
    const auto seen = [&](const Rect& r) { return r.bottom() > area.y && r.y < area.bottom(); };
    std::size_t clicked = things.size();
    draw.clip(area);
    for (std::size_t i = 0; i < things.size(); ++i) {
        const Rect r = place(i);
        if (!seen(r)) {
            continue;
        }
        const Color color = kQualities[static_cast<std::size_t>(things[i].quality)].color;
        draw.panel(r, {mix(color, rgb(0x0B1440), 0.80f), mix(color, rgb(0x0B1440), 0.35f), mix(color, colors::kWhite, 0.25f).withAlpha(0.8f), 2.5f, 8.0f, 0.0f});
        rays(draw, r.centerX(), r.y + 118.0f, 20.0f, 116.0f, 12, seconds_ * 0.2f + static_cast<float>(i), color.withAlpha(0.45f));
    }
    for (std::size_t i = 0; i < things.size(); ++i) {
        const Rect r = place(i);
        if (seen(r)) {
            const float size = std::min(w - 12.0f, 222.0f);
            drawPrize(ui, things[i], {r.centerX() - size * 0.5f, r.y + 4.0f, size, size}, 1.0f);
        }
    }
    for (std::size_t i = 0; i < things.size(); ++i) {
        const Rect r = place(i);
        if (!seen(r)) {
            continue;
        }
        const Prize& thing = things[i];
        const bool have = thing.kind == Prize::Kind::kFinish ? save_.ownsFinish(thing.item) : save_.owns(thing.shelf, thing.item);
        draw.panel({r.x + 4.0f, r.bottom() - 100.0f, r.w - 8.0f, 96.0f}, {rgb(0x070C28).withAlpha(0.55f), rgb(0x070C28).withAlpha(0.92f), {}, 0.0f, 6.0f, 0.0f});
        ui.label(thing.name(), r.x + 16.0f, r.bottom() - 78.0f, 25.0f * std::min(1.0f, (r.w - 32.0f) / font_.measure(Face::kTitle, 25.0f, thing.name())), colors::kWhite, Align::kLeft, Face::kTitle);
        ui.label(thing.type(), r.x + 16.0f, r.bottom() - 52.0f, 19.0f, colors::kSoft);
        if (have) {
            draw.icon(Icon::kCheck, r.right() - 30.0f, r.bottom() - 24.0f, 26.0f, colors::kGreen);
            ui.label("Yours", r.right() - 50.0f, r.bottom() - 24.0f, 22.0f, colors::kGreen, Align::kRight, Face::kTitle);
        } else {
            const auto more = [&](const auto& it) {
                if (it.was > thing.diamonds) {
                    // The price before the sale, crossed out.
                    const std::string old = std::to_string(it.was);
                    const float end = r.x + 16.0f + font_.measure(Face::kTitle, 21.0f, old);
                    ui.label(old, r.x + 16.0f, r.bottom() - 24.0f, 21.0f, colors::kSoft, Align::kLeft, Face::kTitle);
                    draw.panel({r.x + 13.0f, r.bottom() - 26.0f, end - r.x - 10.0f, 3.0f}, {colors::kRed, colors::kRed});
                }
                if (it.until > 0) {
                    const std::string left = timeLeft(it.until);
                    const Rect sign{r.x + 8.0f, r.y + 8.0f, font_.measure(Face::kTitle, 17.0f, left) + 20.0f, 28.0f};
                    draw.panel(sign, {colors::kRed, rgb(0xA01020), {}, 0.0f, 7.0f, 0.0f});
                    ui.label(left, sign.centerX(), sign.centerY(), 17.0f, colors::kWhite, Align::kCenter, Face::kTitle);
                }
            };
            thing.kind == Prize::Kind::kFinish ? more(kFinishes[thing.item]) : more(itemsOn(thing.shelf).items[thing.item]);
            drawPrice(ui, thing.price, thing.diamonds, r.right() - 16.0f, r.bottom() - 24.0f, 27.0f);
        }
        const Rect inside{r.x, std::max(r.y, area.y), r.w, std::min(r.bottom(), area.bottom()) - std::max(r.y, area.y)};
        if (ui.touch("shop " + std::to_string(i), inside).clicked && ui.fingerWay() < 16.0f) {
            clicked = i;
        }
    }
    draw.unclip();

    // How to get them.
    const Rect info{ui.right() - 314.0f, 112.0f, 314.0f, 488.0f};
    ui.glass(info, 0.0f, rgb(0x58BCFF).withAlpha(0.6f));
    gem(draw, info.centerX(), info.y + 70.0f, 92.0f + 5.0f * std::sin(seconds_ * 2.0f));
    ui.label("GET DIAMONDS", info.centerX(), info.y + 146.0f, 29.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
    const std::pair<const char*, std::string> ways[] = {{"Daily gift", "+" + std::to_string(kDailyDiamonds)}, {"Win a match", "+" + std::to_string(kWinDiamonds)}, {"New rank step", "+" + std::to_string(kLevelDiamonds)},
                                                        {"New rank", "up to 200"}, {"Title", "up to 200"}, {"End of season", "up to 440"}};
    float y = info.y + 194.0f;
    for (const auto& [name, value] : ways) {
        ui.label(name, info.x + 22.0f, y, 23.0f);
        ui.label(value, info.right() - 22.0f, y, 23.0f, rgb(0xA8ECFF), Align::kRight, Face::kTitle);
        y += 40.0f;
    }
    ui.label(online_.exists() ? "Or with a top-up." : "All of them are earned by playing.", info.centerX(), info.bottom() - 28.0f, 20.0f, colors::kSoft, Align::kCenter);
    const Rect lucky{info.x, 616.0f, info.w, 120.0f};
    draw.glow(lucky, colors::kGold.withAlpha(0.2f + 0.2f * std::sin(seconds_ * 3.0f) * std::sin(seconds_ * 3.0f)), 24.0f, 8.0f);
    if (ui.button("shop lucky", "DIAMOND DRAW", lucky, colors::kGold, 34.0f)) {
        gemDraw_ = true;
        openPopup(Popup::kLucky);
        return;
    }
    if (ui.button("shop rank", "MY RANK", {info.x, 752.0f, info.w, 100.0f}, colors::kLine.withAlpha(1.0f), 34.0f)) {
        rankShown_ = rankOf(levelFor(save_.points));
        openPopup(Popup::kRank);
        return;
    }
    if (clicked < things.size()) {
        lookAt(things[clicked]);
    }
}

// Shows this thing on the hero, where it can be bought.
void Game::lookAt(const Prize& thing) {
    popup_ = Popup::kNone;
    if (thing.kind == Prize::Kind::kFinish) {
        openWardrobe(Wardrobe::kGuns);
        finish_ = thing.item;
        applyLook();
        return;
    }
    constexpr Wardrobe kPagesOf[kShelfCount] = {Wardrobe::kOutfits, Wardrobe::kBlades, Wardrobe::kPets, Wardrobe::kSkies, Wardrobe::kPacks, Wardrobe::kDrops, Wardrobe::kHair};
    if (thing.shelf == Shelf::kOutfit) {
        save_.woman = kOutfits[thing.item].woman;
        store();
    }
    openWardrobe(kPagesOf[static_cast<std::size_t>(thing.shelf)]);
    chooseItem(thing.item);
}

}  // namespace totoyo
