// The Lucky Draw: a star falls, breaks open and shows what is inside.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/number_text.h"
#include "game/game.h"
#include "game/lucky_boxes.h"
#include "game/shine.h"
#include "game/spin_style.h"
#include "scenes/props.h"

namespace totoyo {

using namespace shine;

namespace {

constexpr float kFallSeconds = 1.9f;
constexpr float kFlashSeconds = 0.55f;
constexpr float kBetweenCards = 0.17f;
constexpr float kFlipSeconds = 0.42f;

Color colorOf(Quality quality) { return kQualities[static_cast<std::size_t>(quality)].color; }

}  // namespace

void Game::drawPrize(Ui& ui, const Prize& prize, Rect square, float opacity) {
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    switch (prize.kind) {
        case Prize::Kind::kCoins: shine::coin(draw, square.centerX(), square.centerY(), square.w * 0.55f, opacity); return;
        case Prize::Kind::kDiamonds: gem(draw, square.centerX(), square.centerY(), square.w * 0.52f); return;
        case Prize::Kind::kFinish: pictures.drawFinish(draw, square, prize.item, opacity); return;
        case Prize::Kind::kCharm: pictures.drawCharm(draw, square, prize.item, opacity); return;
        case Prize::Kind::kItem: break;
    }
    switch (prize.shelf) {
        case Shelf::kOutfit: pictures.drawItem(draw, square, SkinKind::kOutfit, prize.item, opacity); break;
        case Shelf::kBlade: pictures.drawItem(draw, square, SkinKind::kBlade, prize.item, opacity); break;
        case Shelf::kPet: draw.icon(Icon::kPaw, square.centerX(), square.centerY(), square.w * 0.5f, colors::kGoldLight.withAlpha(opacity)); break;  // only from an old server
        case Shelf::kPack: pictures.drawPack(draw, square, prize.item, 3, opacity); break;
        case Shelf::kHair: pictures.drawHair(draw, square, prize.item, opacity); break;
        case Shelf::kSky: {
            // A small landscape below this sky.
            const Item& sky = kSkies[prize.item];
            const Rect r = square.grown(-square.w * 0.08f);
            draw.panel(r, {sky.main.withAlpha(opacity), sky.accent.withAlpha(opacity), {}, 0.0f, 10.0f, 0.0f});
            const bool night = std::string_view(sky.shape()) == "night";
            const float s = r.w * 0.11f;
            const Color sun = (night ? rgb(0xF2F4FF) : rgb(0xFFF2B8)).withAlpha(opacity);
            draw.panel({r.x + r.w * 0.66f - s, r.y + r.h * 0.26f - s, s * 2.0f, s * 2.0f}, {sun, sun, {}, 0.0f, s, 0.0f});
            const Color hill = mix(rgb(0x3E6A3A), sky.main, night ? 0.75f : 0.25f).withAlpha(opacity);
            draw.polygon({{r.x, r.bottom() - 8.0f}, {r.x + r.w * 0.30f, r.y + r.h * 0.62f}, {r.x + r.w * 0.68f, r.bottom() - 8.0f}}, mix(hill, colors::kWhite, 0.12f));
            draw.polygon({{r.x + r.w * 0.34f, r.bottom() - 8.0f}, {r.x + r.w * 0.72f, r.y + r.h * 0.54f}, {r.right(), r.y + r.h * 0.80f}, {r.right(), r.bottom() - 8.0f}}, hill);
            break;
        }
        case Shelf::kDrop: {
            const Item& item = itemsOn(prize.shelf).items[prize.item];
            const float x = square.centerX();
            const float y = square.centerY();
            const float s = square.w * 0.32f;
            draw.polygon({{x - s * 0.5f, y + s * 0.2f}, {x + s * 0.1f, y + s * 0.9f}, {x + s * 1.3f, y - s * 1.4f}}, item.accent.withAlpha(0.45f * opacity));
            draw.icon(Icon::kStar, x - s * 0.25f, y + s * 0.5f, s * 1.5f, item.accent.withAlpha(opacity));
            break;
        }
    }
}

void Game::startDraw(int count) {
    const bool free = !gemDraw_ && count == 1 && today() > save_.lastFreeDraw;
    const DrawRules now = rules(gemDraw_);
    const int cost = free ? 0 : count == 1 ? now.one : now.ten;
    if (!now.on) {
        mixer_.play(Sound::kError);
        toast("This draw is closed right now");
        return;
    }
    int& purse = gemDraw_ ? save_.diamonds : save_.coins;
    if (purse < cost) {
        mixer_.play(Sound::kError);
        toast("You need " + std::to_string(cost - purse) + (gemDraw_ ? " more diamonds. Go up in rank to get them!" : " more coins. Win them in matches!"));
        return;
    }
    if (account()) {
        // The server draws. Its answer starts the show.
        if (canAsk()) {
            online_.send(Json::object().set("t", "draw").set("gems", gemDraw_).set("count", count).set("free", free));
        }
        return;
    }
    purse -= cost;
    if (free) {
        save_.lastFreeDraw = today();
    }
    LuckyDraw box(host_.randomSeed() ^ (static_cast<uint32_t>(++draws_) * 2654435761u));
    wins_ = box.draw(&save_, count, gemDraw_);
    // Saved at once: a prize is never lost, whatever happens during the animation.
    store();
    luckyTime_ = 0.0f;
    luckyFlash_ = false;
    mixer_.play(Sound::kStarFall, 1.0f, 0.0f, 1.3f);
}

void Game::drawLucky(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float width = ui.width();
    const float high = ui.height();
    const Rect all{-10.0f, -10.0f, width + 20.0f, high + 20.0f};
    draw.panel(all, {gemDraw_ ? rgb(0x061436) : rgb(0x120A34), gemDraw_ ? rgb(0x0E4A8A) : rgb(0x3A1A5E)});
    // A quiet night sky with drifting stars.
    for (int i = 0; i < 70; ++i) {
        const float x = std::fmod(props::chance(i * 3) * width + seconds_ * (3.0f + 9.0f * props::chance(i * 5)), width);
        const float y = props::chance(i * 7) * high;
        const float beat = 0.35f + 0.65f * std::fabs(std::sin(seconds_ * (0.6f + props::chance(i * 11)) + static_cast<float>(i)));
        sparkle(draw, x, y, 3.0f + 8.0f * props::chance(i * 13), mix(rgb(0xBFD0FF), rgb(0xFFE6A8), props::chance(i * 17)).withAlpha(0.65f * beat));
    }
    const float middle = width * 0.5f;
    if (!wins_.empty() && wheelTurn_ < 0.0f) {
        drawWins(ui);
        return;
    }
    // More to try your luck with, when the server has it.
    const Json& cfg = online_.cfg();
    const bool wheel = account() && cfg["wheel"]["on"].yes();
    const bool boxes = account() && !cfg["boxes"].list().empty();
    if (wheel || boxes) {
        std::vector<std::string_view> names{"DRAW"};
        std::vector<LuckyPage> pages{LuckyPage::kDraw};
        if (wheel) {
            names.push_back("WHEEL");
            pages.push_back(LuckyPage::kWheel);
        }
        if (boxes) {
            names.push_back("BOXES");
            pages.push_back(LuckyPage::kBoxes);
        }
        const auto place = std::find(pages.begin(), pages.end(), luckyPage_);
        const int old = place == pages.end() ? 0 : static_cast<int>(place - pages.begin());
        const float w = 150.0f * static_cast<float>(names.size());
        const int next = wheelTurn_ >= 0.0f ? old : ui.choices("lucky page", names, old, {middle - w * 0.5f - 20.0f, 28.0f, w, 60.0f});
        luckyPage_ = pages[static_cast<std::size_t>(next)];
    } else {
        luckyPage_ = LuckyPage::kDraw;
    }
    if (luckyPage_ == LuckyPage::kWheel) {
        drawWheel(ui);
        return;
    }
    if (luckyPage_ == LuckyPage::kBoxes) {
        drawBoxes(ui);
        return;
    }

    ui.title(gemDraw_ ? "DIAMOND DRAW" : "LUCKY DRAW", ui.left() + 100.0f, 58.0f, wheel || boxes ? 42.0f : 58.0f, gemDraw_ ? rgb(0xA8ECFF) : colors::kGoldLight, Align::kLeft);
    // The two draws. The one with diamonds has things that nothing else has.
    const int now = ui.choices("draw kind", {"Coins", "Diamonds"}, gemDraw_ ? 1 : 0, {ui.right() - 560.0f, 28.0f, 300.0f, 60.0f});
    gemDraw_ = now == 1;
    const Rect close{ui.left(), 26.0f, 72.0f, 64.0f};
    if (ui.iconButton("lucky close", Icon::kBack, close)) {
        popup_ = Popup::kNone;
        return;
    }
    const Rect money{ui.right() - 230.0f, 28.0f, 220.0f, 60.0f};
    ui.glass(money, 10.0f, (gemDraw_ ? rgb(0x58BCFF) : colors::kGold).withAlpha(0.7f));
    if (gemDraw_) {
        gem(draw, money.x + 38.0f, money.centerY(), 40.0f);
    } else {
        shine::coin(draw, money.x + 38.0f, money.centerY(), 42.0f);
    }
    ui.label(moneyText(gemDraw_ ? save_.diamonds : save_.coins), money.right() - 26.0f, money.centerY(), 32.0f, colors::kWhite, Align::kRight, Face::kTitle);

    const DrawRules now2 = rules(gemDraw_);
    // The best prizes take turns in the middle of the seal.
    const float x = middle - 60.0f;
    const float y = 400.0f;
    constexpr float kEach = 3.4f;
    const int which = static_cast<int>(seconds_ / kEach) % 5;
    const float t = std::fmod(seconds_, kEach) / kEach;
    const float in = smooth(t * 6.0f) * smooth((1.0f - t) * 6.0f);
    constexpr std::size_t kFinishShown[] = {25, 15, 20, 16, 12};
    const Finish& shown = kFinishes[kFinishShown[which]];
    const Color glow = shown.onlyDrawn() ? shown.light : colorOf(shown.quality);
    rays(draw, x, y, 60.0f, 420.0f, 18, seconds_ * 0.10f, glow.withAlpha(0.34f));
    draw.glow({x - 120.0f, y - 120.0f, 240.0f, 240.0f}, glow.withAlpha(0.55f), 150.0f, 120.0f);
    seal(draw, x, y, 270.0f, seconds_ * 0.22f, mix(colors::kGoldLight, glow, 0.25f).withAlpha(0.85f));
    const float size = 400.0f + 30.0f * std::sin(seconds_ * 1.6f);
    gpu_->match.pictures.drawFeature(draw, {x - size * 0.5f + (1.0f - in) * (t < 0.5f ? 90.0f : -90.0f), y - size * 0.5f, size, size}, which, in);
    ui.title(kFinishes[kFinishShown[which]].name, x, y + 208.0f, 42.0f, colors::kWhite.withAlpha(in));
    ui.label(kQualities[static_cast<std::size_t>(kFinishes[kFinishShown[which]].quality)].name, x, y + 246.0f, 25.0f, mix(glow, colors::kWhite, 0.3f).withAlpha(in), Align::kCenter, Face::kTitle);

    // More prizes on both sides.
    const std::vector<Prize>& prizes = LuckyDraw::prizes();
    std::vector<const Prize*> best;
    for (const Prize& prize : prizes) {
        if (gemDraw_ ? prize.diamonds > 0 : prize.quality >= Quality::kLegendary && prize.kind != Prize::Kind::kFinish && prize.diamonds == 0) {
            best.push_back(&prize);
        }
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(4, best.size()); ++i) {
        const Prize& prize = *best[(i + static_cast<std::size_t>(seconds_ / 6.0f)) % best.size()];
        const Rect card{ui.left() + 6.0f + static_cast<float>(i % 2) * 176.0f, 150.0f + static_cast<float>(i / 2) * 232.0f + 5.0f * std::sin(seconds_ * 1.3f + static_cast<float>(i)), 164.0f, 218.0f};
        const Color color = colorOf(prize.quality);
        draw.glow(card, color.withAlpha(0.40f), 18.0f, 8.0f);
        draw.panel(card, {mix(color, rgb(0x120A34), 0.70f), mix(color, rgb(0x120A34), 0.25f), color, 2.5f, 8.0f, 0.0f});
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(4, best.size()); ++i) {
        const Prize& prize = *best[(i + static_cast<std::size_t>(seconds_ / 6.0f)) % best.size()];
        const Rect card{ui.left() + 6.0f + static_cast<float>(i % 2) * 176.0f, 150.0f + static_cast<float>(i / 2) * 232.0f + 5.0f * std::sin(seconds_ * 1.3f + static_cast<float>(i)), 164.0f, 218.0f};
        drawPrize(ui, prize, {card.x + 7.0f, card.y + 8.0f, 150.0f, 150.0f}, 1.0f);
        const float text = 21.0f * std::min(1.0f, 150.0f / font_.measure(Face::kTitle, 21.0f, prize.name()));
        ui.label(prize.name(), card.centerX(), card.bottom() - 42.0f, text, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label(prize.type(), card.centerX(), card.bottom() - 18.0f, 18.0f, colors::kSoft, Align::kCenter);
    }

    // The rules are always visible.
    const Rect rules{ui.right() - 330.0f, 150.0f, 330.0f, 450.0f};
    ui.glass(rules, 0.0f, colors::kLine.withAlpha(0.5f));
    ui.label("CHANCES", rules.x + 24.0f, rules.y + 36.0f, 30.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    float line = rules.y + 86.0f;
    for (int i = 3; i >= 0; --i) {
        const QualityLook& look = kQualities[static_cast<std::size_t>(i)];
        draw.panel({rules.x + 24.0f, line - 13.0f, 26.0f, 26.0f}, {look.color, look.color, colors::kWhite, 2.0f, 6.0f, 0.0f});
        ui.label(look.name, rules.x + 64.0f, line, 25.0f);
        ui.label(std::to_string(now2.chances[i]) + "%", rules.right() - 24.0f, line, 25.0f, colors::kWhite, Align::kRight, Face::kTitle);
        line += 42.0f;
    }
    const int sure = now2.sure;
    const int since = gemDraw_ ? save_.diamondDraws : save_.drawsSinceBest;
    const int left = sure - since;
    ui.label("Legendary or better", rules.x + 24.0f, rules.y + 276.0f, 23.0f, colors::kSoft);
    ui.label(left <= 1 ? "in the next draw!" : "in " + std::to_string(left) + " draws or less", rules.x + 24.0f, rules.y + 306.0f, 23.0f, colors::kGoldLight);
    ui.progressBar({rules.x + 24.0f, rules.y + 330.0f, rules.w - 48.0f, 18.0f}, static_cast<float>(since) / static_cast<float>(sure));
    ui.label("Got it already? Coins back.", rules.x + 24.0f, rules.y + 384.0f, 22.0f, colors::kSoft);
    ui.label(now2.until > 0 ? timeLeft(now2.until) : gemDraw_ ? "Things that nothing else has." : "Only with game coins.", rules.x + 24.0f, rules.y + 414.0f, 22.0f, colors::kSoft);

    const bool free = !gemDraw_ && today() > save_.lastFreeDraw;
    const float pulse = 0.5f + 0.5f * std::sin(seconds_ * 3.4f);
    const Rect one{x - 350.0f, 734.0f, 330.0f, 112.0f};
    const Rect ten{x + 20.0f, 734.0f, 330.0f, 112.0f};
    if (free) {
        draw.glow(one, colors::kGreen.withAlpha(0.30f + 0.30f * pulse), 26.0f, 8.0f);
    }
    if (ui.button("draw one", "", one, free ? colors::kGreen : colors::kLine.withAlpha(1.0f))) {
        startDraw(1);
    }
    draw.glow(ten, colors::kGold.withAlpha(0.25f + 0.25f * pulse), 26.0f, 8.0f);
    if (ui.button("draw ten", "", ten, colors::kGold)) {
        startDraw(10);
    }
    const auto price = [&](Rect box, const char* text, int coins) {
        ui.label(text, box.centerX(), box.y + 38.0f, 38.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        if (coins == 0) {
            ui.label("FREE today", box.centerX(), box.y + 80.0f, 28.0f, colors::kGreen, Align::kCenter, Face::kTitle);
            return;
        }
        if (gemDraw_) {
            gem(draw, box.centerX() - 40.0f, box.y + 80.0f, 30.0f);
        } else {
            shine::coin(draw, box.centerX() - 40.0f, box.y + 80.0f, 32.0f);
        }
        ui.label(std::to_string(coins), box.centerX() - 16.0f, box.y + 80.0f, 28.0f, (gemDraw_ ? save_.diamonds : save_.coins) >= coins ? colors::kGoldLight : rgb(0xFF8A7A), Align::kLeft, Face::kTitle);
    };
    price(one, "DRAW 1", free ? 0 : now2.one);
    price(ten, "DRAW 10", now2.ten);
}

void Game::drawWins(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float width = ui.width();
    const float high = ui.height();
    const float x = width * 0.5f;
    const float y = high * 0.46f;
    Quality top = Quality::kRare;
    for (const Win& win : wins_) {
        top = std::max(top, win.prize.quality);
    }
    const Color light = colorOf(top);
    const float before = luckyTime_;
    luckyTime_ += stepSeconds_;
    const auto count = static_cast<int>(wins_.size());
    // A lucky box has its own show. Everything else begins with a falling star.
    const Json& cfg = online_.cfg();
    const auto& boxes = cfg["boxes"].list();
    const bool boxed = luckyPage_ == LuckyPage::kBoxes && !boxes.empty();
    const Json& box = boxed ? boxes[static_cast<std::size_t>(std::clamp(box_, 0, static_cast<int>(boxes.size()) - 1))] : cfg["wheel"];
    const Color own = boxed ? colorText(box["color"].text(), rgb(0xA24AE0)) : light;
    const SpinStyle style = SpinStyle::of(boxed ? box["style"] : Json());
    const float fallSeconds = boxed ? style.time : kFallSeconds;
    const float start = fallSeconds + kFlashSeconds;
    const float end = start + kBetweenCards * static_cast<float>(count - 1) + kFlipSeconds;
    const bool done = luckyTime_ >= end;

    if (boxed && luckyTime_ < fallSeconds) {
        // The show was made for a certain time. A box can have more or less.
        const float pace = kBoxShowSeconds / style.time;
        const float now = luckyTime_ * pace;
        const float last = before * pace;
        const float power = std::clamp(now / kBoxOpensAt, 0.0f, 1.0f);
        paintEffect(ui, style.back, &box_, {-4.0f, -4.0f, width + 8.0f, high + 8.0f}, own, mix(own, colors::kWhite, 0.5f), power, 1.0f, false);
        paintEffect(ui, style.face, &luckyTime_, {x - 330.0f, high * 0.5f - 330.0f, 660.0f, 660.0f}, own, mix(own, colors::kWhite, 0.5f), power, 1.0f, true);
        paintEffect(ui, style.show, &wheelTo_, {x - width * 0.5f - 4.0f, high * 0.5f - width * 0.5f, width + 8.0f, width + 8.0f}, own, mix(own, colors::kWhite, 0.5f), std::clamp(now / kBoxShowSeconds, 0.0f, 1.0f), 1.0f, false);
        boxShow(draw, style, own, light, static_cast<int>(top), now, width, high, boxArt(style));
        for (std::size_t i = 0; i < std::size(kBoxBeats); ++i) {
            if (last < kBoxBeats[i] && now >= kBoxBeats[i]) {
                mixer_.play((style.layers & SpinStyle::kRings) != 0 ? Sound::kLock : Sound::kBoxLand, 0.9f, 0.0f, 0.9f + 0.14f * static_cast<float>(i));
            }
        }
        if (last < kBoxOpensAt && now >= kBoxOpensAt) {
            mixer_.play(Sound::kTeleport, 1.0f, 0.0f, 1.1f);
        }
    } else if (luckyTime_ < fallSeconds) {
        // The star comes down in a storm of light. Its color tells what is inside.
        const float t = luckyTime_ / kFallSeconds;
        for (int i = 0; i < 46; ++i) {
            const float own = std::fmod(props::chance(i * 3) + luckyTime_ * (0.8f + props::chance(i * 5)), 1.0f);
            const float sx = props::chance(i * 7) * width * 1.4f - own * width * 0.35f;
            const float sy = own * high * 1.5f - 200.0f;
            const float size = 60.0f + 170.0f * props::chance(i * 11);
            draw.polygon({{sx, sy}, {sx + 3.0f, sy + 1.0f}, {sx + size * 0.42f, sy - size}}, mix(light, colors::kWhite, 0.4f).withAlpha(0.40f * t));
        }
        const float way = t * t;
        const float px = x + (1.0f - way) * width * 0.42f;
        const float py = y - (1.0f - way) * high * 0.75f;
        const float size = 40.0f + 90.0f * way;
        for (int i = 0; i < 9; ++i) {
            const float k = static_cast<float>(i);
            const float r = size * (0.55f - 0.045f * k);
            draw.polygon({{px - r * 0.9f, py - r * 0.4f}, {px + r * 0.4f, py + r * 0.9f}, {px + (260.0f + 60.0f * k) * (0.6f + t), py - (330.0f + 75.0f * k) * (0.6f + t)}},
                         mix(light, colors::kWhite, k / 9.0f).withAlpha(0.13f));
        }
        draw.glow({px - size * 0.5f, py - size * 0.5f, size, size}, light.withAlpha(0.9f), size * 1.5f, size * 0.5f);
        rays(draw, px, py, size * 0.3f, size * 2.6f, 10, luckyTime_ * 5.0f, light.withAlpha(0.70f));
        draw.icon(Icon::kStar, px, py, size * (1.25f + 0.1f * std::sin(luckyTime_ * 30.0f)), colors::kWhite);
    } else {
        const float since = luckyTime_ - fallSeconds;
        const float open = smooth(since * 1.6f);
        const std::string effect = luckyPage_ == LuckyPage::kWheel  ? cfg["wheel"]["style"]["win"].text()
                                   : boxed                          ? box["style"]["win"].text()
                                                                    : std::string();
        // The power runs from 0 to 1 while the prize comes out.
        const float side = std::max(width, high) * 1.05f;
        paintEffect(ui, effect, &wins_, {x - side * 0.5f, y - side * 0.5f, side, side}, mix(light, rgb(0x120A34), 0.2f), mix(light, colors::kWhite, 0.4f), std::min(1.0f, since * 0.5f), open, false);
        if (boxed) {
            boxAfter(draw, style, own, light, static_cast<int>(top), since, width, high);
        }
        seal(draw, x, y, 180.0f + 200.0f * open, seconds_ * 0.3f, mix(light, colors::kWhite, 0.3f).withAlpha(0.45f));
        rays(draw, x, y, 30.0f, 980.0f * open, 24, seconds_ * 0.08f, light.withAlpha(0.36f));
        for (int i = 0; i < 60; ++i) {
            // Sparks that fly out from the break.
            const float a = props::chance(i * 3) * kTau;
            const float r = (120.0f + 700.0f * props::chance(i * 5)) * (1.0f - std::exp(-since * 1.8f));
            const float fade = std::exp(-since * (0.9f + props::chance(i * 7)));
            sparkle(draw, x + std::cos(a) * r, y + std::sin(a) * r * 0.75f + since * since * 26.0f, 8.0f + 18.0f * props::chance(i * 11), mix(light, colors::kWhite, props::chance(i * 13)).withAlpha(fade));
        }
        if (!luckyFlash_) {
            luckyFlash_ = true;
            mixer_.play(Sound::kStarLand, 0.9f);
        }
    }

    // Cards turn over one after the other.
    const int perRow = count > 5 ? 5 : count;
    const float w = count == 1 ? 300.0f : 214.0f;
    const float h = count == 1 ? 400.0f : 292.0f;
    const float gap = 20.0f;
    const int rows = (count + perRow - 1) / perRow;
    for (int i = 0; i < count; ++i) {
        const float mine = start + kBetweenCards * static_cast<float>(i);
        const float t = std::clamp((luckyTime_ - mine) / kFlipSeconds, 0.0f, 1.0f);
        if (luckyTime_ < start - 0.25f) {
            continue;
        }
        if (before < mine && luckyTime_ >= mine) {
            const Quality quality = wins_[static_cast<std::size_t>(i)].prize.quality;
            mixer_.play(quality >= Quality::kLegendary ? Sound::kMatchFound : Sound::kCoin, quality >= Quality::kLegendary ? 1.0f : 0.5f, 0.0f, 0.9f + 0.03f * static_cast<float>(i));
        }
        const Win& win = wins_[static_cast<std::size_t>(i)];
        const Color color = colorOf(win.prize.quality);
        const float cx = x + (static_cast<float>(i % perRow) - static_cast<float>(perRow - 1) * 0.5f) * (w + gap);
        const float cy = y - 20.0f + (static_cast<float>(i / perRow) - static_cast<float>(rows - 1) * 0.5f) * (h + gap);
        const float rise = smooth((luckyTime_ - start + 0.25f) * 4.0f);
        const float turn = std::fabs(std::cos(smooth(t) * 3.14159f));
        const float half = std::max(2.0f, w * 0.5f * turn) * (0.7f + 0.3f * rise);
        const Rect card{cx - half, cy - h * 0.5f + (1.0f - rise) * 60.0f, half * 2.0f, h};
        const bool front = t > 0.5f;
        if (front) {
            const bool best = win.prize.quality >= Quality::kLegendary;
            if (best) {
                rays(draw, cx, cy, w * 0.3f, w * 1.05f, 14, seconds_ * 0.5f, color.withAlpha(0.60f));
            }
            draw.glow(card, color.withAlpha(best ? 0.75f + 0.2f * std::sin(seconds_ * 5.0f) : 0.45f), best ? 34.0f : 18.0f, 10.0f);
            draw.panel(card, {mix(color, rgb(0x120A34), 0.72f), mix(color, rgb(0x120A34), 0.18f), mix(color, colors::kWhite, 0.35f), 3.0f, 10.0f, 0.0f});
        } else {
            draw.panel(card, {rgb(0x3A2A86), rgb(0x191046), colors::kGold, 3.0f, 10.0f, 0.0f});
            draw.icon(Icon::kStar, cx, card.centerY(), 90.0f * turn, colors::kGold);
        }
        if (t >= 1.0f) {
            const float side = w - 24.0f;
            drawPrize(ui, win.prize, {cx - side * 0.5f, card.y + 10.0f, side, side}, 1.0f);
            const float room = w - 20.0f;
            const float big = count == 1 ? 34.0f : 24.0f;
            const std::string name = prizeName(win.prize, win.coins);
            ui.label(name, cx, card.bottom() - (count == 1 ? 92.0f : 74.0f), big * std::min(1.0f, room / font_.measure(Face::kTitle, big, name)), colors::kWhite, Align::kCenter, Face::kTitle);
            ui.label(win.prize.type(), cx, card.bottom() - (count == 1 ? 58.0f : 48.0f), count == 1 ? 24.0f : 19.0f, colors::kSoft, Align::kCenter);
            if (win.fresh && win.prize.kind != Prize::Kind::kCoins && win.prize.kind != Prize::Kind::kDiamonds) {
                ui.label("NEW", cx, card.bottom() - 22.0f, 23.0f, colors::kGreen, Align::kCenter, Face::kTitle);
            } else if (win.prize.kind != Prize::Kind::kCoins && win.prize.kind != Prize::Kind::kDiamonds) {
                shine::coin(draw, cx - 34.0f, card.bottom() - 22.0f, 24.0f);
                ui.label("+" + std::to_string(win.coins), cx - 16.0f, card.bottom() - 22.0f, 22.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
            }
        }
    }
    if (luckyTime_ >= fallSeconds && luckyTime_ < start + 0.3f) {
        const float t = (luckyTime_ - fallSeconds) / (kFlashSeconds + 0.3f);
        const Color white = colors::kWhite.withAlpha(std::pow(1.0f - std::min(1.0f, t), 1.6f));
        draw.panel({-10.0f, -10.0f, width + 20.0f, high + 20.0f}, {white, white});
    }
    if (!done) {
        ui.label("Tap to skip", x, high - 40.0f, 24.0f, colors::kSoft, Align::kCenter);
        if (ui.touch("lucky skip", {0.0f, 0.0f, width, high}).clicked) {
            luckyTime_ = luckyTime_ < fallSeconds ? fallSeconds : end;
        }
        return;
    }
    if (ui.button("lucky fine", "OK", {x - 330.0f, high - 128.0f, 310.0f, 90.0f}, colors::kLine.withAlpha(1.0f), 38.0f)) {
        wins_.clear();
        refreshPictures();
        return;
    }
    if (luckyPage_ != LuckyPage::kDraw) {
        if (ui.button("lucky more", "MORE", {x + 20.0f, high - 128.0f, 310.0f, 90.0f}, colors::kGold, 38.0f)) {
            wins_.clear();
            refreshPictures();
        }
        return;
    }
    if (ui.button("lucky again", "AGAIN  " + std::to_string(count == 1 ? rules(gemDraw_).one : rules(gemDraw_).ten), {x + 20.0f, high - 128.0f, 310.0f, 90.0f}, colors::kGold, 38.0f)) {
        startDraw(count);
    }
}

}  // namespace totoyo
