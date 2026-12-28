// The Lucky Draw: a star falls, breaks open and shows what is inside.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.h"
#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kTau = 6.2831853f;
constexpr float kFallSeconds = 1.9f;
constexpr float kFlashSeconds = 0.55f;
constexpr float kBetweenCards = 0.17f;
constexpr float kFlipSeconds = 0.42f;

Color colorOf(Quality quality) { return kQualities[static_cast<std::size_t>(quality)].color; }

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// A star with four long points.
void sparkle(UiRenderer& draw, float x, float y, float size, Color color) {
    draw.polygon({{x, y - size}, {x + size * 0.13f, y}, {x, y + size}, {x - size * 0.13f, y}}, color);
    draw.polygon({{x - size, y}, {x, y - size * 0.13f}, {x + size, y}, {x, y + size * 0.13f}}, color);
}

void rays(UiRenderer& draw, float x, float y, float inner, float outer, int count, float turn, Color color) {
    for (int i = 0; i < count; ++i) {
        const float a = turn + static_cast<float>(i) / static_cast<float>(count) * kTau;
        const float half = 0.30f / static_cast<float>(count) * kTau * (i % 2 == 0 ? 1.0f : 0.55f);
        const auto at = [&](float angle, float r) { return Point2{x + std::cos(angle) * r, y + std::sin(angle) * r}; };
        draw.polygon({at(a - half * 0.4f, inner), at(a - half, outer), at(a + half, outer), at(a + half * 0.4f, inner)}, color);
    }
}

// Rings of light with marks on them, like a seal of a sword master.
void seal(UiRenderer& draw, float x, float y, float radius, float turn, Color color) {
    const auto ring = [&](float r, float width, Color c) {
        draw.panel({x - r, y - r, r * 2.0f, r * 2.0f}, {c.withAlpha(0.0f), c.withAlpha(0.0f), c, width, r, 0.0f});
    };
    ring(radius, 3.0f, color);
    ring(radius * 0.92f, 1.5f, color);
    ring(radius * 0.66f, 2.5f, color);
    for (int k = 0; k < 2; ++k) {
        // Two squares make a star with eight corners.
        for (int i = 0; i < 4; ++i) {
            const float a = -turn * 0.7f + static_cast<float>(k) * kTau / 8.0f + static_cast<float>(i) * kTau / 4.0f;
            const float b = a + kTau / 4.0f;
            const Point2 p{x + std::cos(a) * radius * 0.92f, y + std::sin(a) * radius * 0.92f};
            const Point2 q{x + std::cos(b) * radius * 0.92f, y + std::sin(b) * radius * 0.92f};
            const float nx = std::cos((a + b) * 0.5f) * 1.6f;
            const float ny = std::sin((a + b) * 0.5f) * 1.6f;
            draw.polygon({{p.x - nx, p.y - ny}, {p.x + nx, p.y + ny}, {q.x + nx, q.y + ny}, {q.x - nx, q.y - ny}}, color.withAlpha(0.55f));
        }
    }
    for (int i = 0; i < 24; ++i) {
        const float a = turn + static_cast<float>(i) / 24.0f * kTau;
        const float r = radius * 0.79f;
        const float size = i % 3 == 0 ? 9.0f : 4.0f;
        sparkle(draw, x + std::cos(a) * r, y + std::sin(a) * r, size, color);
    }
}

}  // namespace

void Game::drawPrize(Ui& ui, const Prize& prize, Rect square, float opacity) {
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    switch (prize.kind) {
        case Prize::Kind::kCoins: draw.icon(Icon::kCoin, square.centerX(), square.centerY(), square.w * 0.55f, colors::kGold.withAlpha(opacity)); return;
        case Prize::Kind::kFinish: pictures.drawFinish(draw, square, prize.item, opacity); return;
        case Prize::Kind::kCharm: pictures.drawCharm(draw, square, prize.item, opacity); return;
        case Prize::Kind::kItem: break;
    }
    switch (prize.shelf) {
        case Shelf::kOutfit: pictures.drawItem(draw, square, SkinKind::kOutfit, prize.item, opacity); break;
        case Shelf::kBlade: pictures.drawItem(draw, square, SkinKind::kBlade, prize.item, opacity); break;
        case Shelf::kPet: pictures.drawItem(draw, square, SkinKind::kPet, prize.item, opacity); break;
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
    const int64_t today = host_.today();
    const bool free = count == 1 && today > save_.lastFreeDraw;
    const int cost = free ? 0 : count == 1 ? LuckyDraw::kOne : LuckyDraw::kTen;
    if (save_.coins < cost) {
        mixer_.play(Sound::kError);
        toast("You need " + std::to_string(cost - save_.coins) + " more coins. Win them in matches!");
        return;
    }
    save_.coins -= cost;
    if (free) {
        save_.lastFreeDraw = today;
    }
    LuckyDraw box(host_.randomSeed() ^ (static_cast<uint32_t>(++draws_) * 2654435761u));
    wins_ = box.draw(&save_, count);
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
    draw.panel(all, {rgb(0x120A34), rgb(0x3A1A5E)});
    // A quiet night sky with drifting stars.
    for (int i = 0; i < 70; ++i) {
        const float x = std::fmod(props::chance(i * 3) * width + seconds_ * (3.0f + 9.0f * props::chance(i * 5)), width);
        const float y = props::chance(i * 7) * high;
        const float beat = 0.35f + 0.65f * std::fabs(std::sin(seconds_ * (0.6f + props::chance(i * 11)) + static_cast<float>(i)));
        sparkle(draw, x, y, 3.0f + 8.0f * props::chance(i * 13), mix(rgb(0xBFD0FF), rgb(0xFFE6A8), props::chance(i * 17)).withAlpha(0.65f * beat));
    }
    const float middle = width * 0.5f;
    if (!wins_.empty()) {
        drawWins(ui);
        return;
    }

    ui.title("LUCKY DRAW", ui.left() + 100.0f, 58.0f, 58.0f, colors::kGoldLight, Align::kLeft);
    const Rect close{ui.left(), 26.0f, 72.0f, 64.0f};
    if (ui.iconButton("lucky close", Icon::kBack, close)) {
        popup_ = Popup::kNone;
        return;
    }
    const Rect money{ui.right() - 230.0f, 28.0f, 220.0f, 60.0f};
    ui.glass(money, 10.0f, colors::kGold.withAlpha(0.7f));
    draw.icon(Icon::kCoin, money.x + 38.0f, money.centerY(), 42.0f, colors::kGold);
    ui.label(std::to_string(save_.coins), money.right() - 26.0f, money.centerY(), 32.0f, colors::kWhite, Align::kRight, Face::kTitle);

    // The best prizes take turns in the middle of the seal.
    const float x = middle - 60.0f;
    const float y = 400.0f;
    constexpr float kEach = 3.4f;
    const int which = static_cast<int>(seconds_ / kEach) % 5;
    const float t = std::fmod(seconds_, kEach) / kEach;
    const float in = smooth(t * 6.0f) * smooth((1.0f - t) * 6.0f);
    constexpr std::size_t kFinishShown[] = {20, 15, 19, 16, 12};
    const Finish& shown = kFinishes[kFinishShown[which]];
    const Color glow = shown.onlyDrawn() ? shown.light : colorOf(shown.quality);
    rays(draw, x, y, 60.0f, 420.0f, 18, seconds_ * 0.10f, glow.withAlpha(0.10f));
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
        if (prize.quality >= Quality::kLegendary && prize.kind != Prize::Kind::kFinish) {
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
        ui.label(std::to_string(LuckyDraw::kChances[i]) + "%", rules.right() - 24.0f, line, 25.0f, colors::kWhite, Align::kRight, Face::kTitle);
        line += 42.0f;
    }
    const int left = LuckyDraw::kSure - save_.drawsSinceBest;
    ui.label("Legendary or better", rules.x + 24.0f, rules.y + 276.0f, 23.0f, colors::kSoft);
    ui.label(left <= 1 ? "in the next draw!" : "in " + std::to_string(left) + " draws or less", rules.x + 24.0f, rules.y + 306.0f, 23.0f, colors::kGoldLight);
    ui.progressBar({rules.x + 24.0f, rules.y + 330.0f, rules.w - 48.0f, 18.0f}, static_cast<float>(save_.drawsSinceBest) / static_cast<float>(LuckyDraw::kSure));
    ui.label("Got it already? Coins back.", rules.x + 24.0f, rules.y + 384.0f, 22.0f, colors::kSoft);
    ui.label("Only game coins, no money.", rules.x + 24.0f, rules.y + 414.0f, 22.0f, colors::kSoft);

    const bool free = host_.today() > save_.lastFreeDraw;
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
        draw.icon(Icon::kCoin, box.centerX() - 40.0f, box.y + 80.0f, 32.0f, colors::kGold);
        ui.label(std::to_string(coins), box.centerX() - 16.0f, box.y + 80.0f, 28.0f, save_.coins >= coins ? colors::kGoldLight : rgb(0xFF8A7A), Align::kLeft, Face::kTitle);
    };
    price(one, "DRAW 1", free ? 0 : LuckyDraw::kOne);
    price(ten, "DRAW 10", LuckyDraw::kTen);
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
    const float start = kFallSeconds + kFlashSeconds;
    const float end = start + kBetweenCards * static_cast<float>(count - 1) + kFlipSeconds;
    const bool done = luckyTime_ >= end;

    if (luckyTime_ < kFallSeconds) {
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
        rays(draw, px, py, size * 0.3f, size * 2.6f, 10, luckyTime_ * 5.0f, light.withAlpha(0.35f));
        draw.icon(Icon::kStar, px, py, size * (1.25f + 0.1f * std::sin(luckyTime_ * 30.0f)), colors::kWhite);
    } else {
        const float since = luckyTime_ - kFallSeconds;
        const float open = smooth(since * 1.6f);
        seal(draw, x, y, 180.0f + 200.0f * open, seconds_ * 0.3f, mix(light, colors::kWhite, 0.3f).withAlpha(0.45f));
        rays(draw, x, y, 30.0f, 980.0f * open, 24, seconds_ * 0.08f, light.withAlpha(0.11f));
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
                rays(draw, cx, cy, w * 0.3f, w * 1.05f, 14, seconds_ * 0.5f, color.withAlpha(0.22f));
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
            const std::string_view name = win.prize.name();
            ui.label(name, cx, card.bottom() - (count == 1 ? 92.0f : 74.0f), big * std::min(1.0f, room / font_.measure(Face::kTitle, big, name)), colors::kWhite, Align::kCenter, Face::kTitle);
            ui.label(win.prize.type(), cx, card.bottom() - (count == 1 ? 58.0f : 48.0f), count == 1 ? 24.0f : 19.0f, colors::kSoft, Align::kCenter);
            if (win.fresh && win.prize.kind != Prize::Kind::kCoins) {
                ui.label("NEW", cx, card.bottom() - 22.0f, 23.0f, colors::kGreen, Align::kCenter, Face::kTitle);
            } else if (win.prize.kind != Prize::Kind::kCoins) {
                draw.icon(Icon::kCoin, cx - 34.0f, card.bottom() - 22.0f, 24.0f, colors::kGold);
                ui.label("+" + std::to_string(win.coins), cx - 16.0f, card.bottom() - 22.0f, 22.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
            }
        }
    }
    if (luckyTime_ >= kFallSeconds && luckyTime_ < start + 0.3f) {
        const float t = (luckyTime_ - kFallSeconds) / (kFlashSeconds + 0.3f);
        const Color white = colors::kWhite.withAlpha(std::pow(1.0f - std::min(1.0f, t), 1.6f));
        draw.panel({-10.0f, -10.0f, width + 20.0f, high + 20.0f}, {white, white});
    }
    if (!done) {
        ui.label("Tap to skip", x, high - 40.0f, 24.0f, colors::kSoft, Align::kCenter);
        if (ui.touch("lucky skip", {0.0f, 0.0f, width, high}).clicked) {
            luckyTime_ = luckyTime_ < kFallSeconds ? kFallSeconds : end;
        }
        return;
    }
    if (ui.button("lucky fine", "OK", {x - 330.0f, high - 128.0f, 310.0f, 90.0f}, colors::kLine.withAlpha(1.0f), 38.0f)) {
        wins_.clear();
        refreshPictures();
        return;
    }
    if (ui.button("lucky again", count == 1 ? "AGAIN  100" : "AGAIN  900", {x + 20.0f, high - 128.0f, 310.0f, 90.0f}, colors::kGold, 38.0f)) {
        startDraw(count);
    }
}

}  // namespace totoyo
