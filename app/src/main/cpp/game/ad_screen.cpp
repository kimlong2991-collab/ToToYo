// Pictures that open by themselves when the game starts: a new skin that moves in the wind, with lights around it.
// They come from the server ("ads" of its settings), so a new one needs no new app.
#include <algorithm>
#include <cmath>

#include "game/game.h"
#include "game/lucky_boxes.h"
#include "game/shine.h"

namespace totoyo {

using namespace shine;

namespace {

constexpr float kEnter = 0.75f;  // seconds until the skin stands

// Goes a little too far and comes back.
float spring(float t) {
    t = std::clamp(t, 0.0f, 1.0f) - 1.0f;
    return t * t * (2.4f * t + 1.4f) + 1.0f;
}

}  // namespace

std::vector<Game::Ad> Game::adsNow() const {
    std::vector<Ad> list;
    const Json& cfg = online_.cfg();
    const auto awake = [&](const Ad& ad) {
        const auto found = save_.adsUntil.find(ad.id);
        return found == save_.adsUntil.end() || today() >= found->second;
    };
    if (!awake(Ad{})) {
        return list;  // "not again today"
    }
    for (const Json& j : cfg["ads"].list()) {
        Ad ad;
        ad.id = j["id"].text();
        ad.small = j["small"].text();
        ad.title = j["title"].text();
        ad.text = j["text"].text();
        ad.button = j["button"].text();
        ad.go = j["go"].text();
        ad.item = j["item"].text();
        ad.effect = j["effect"].text();
        ad.motion = j["motion"].text();
        ad.light = colorText(j["color"].text(), colors::kGold);
        ad.layers = SpinStyle::of(j).layers;
        ad.wind = j.has("wind") ? std::clamp(static_cast<float>(j["wind"].real()), 0.0f, 1.0f) : 0.5f;
        ad.rest = j["every"].text() == "once" ? 36500 : j["every"].text() == "day" ? 1 : 0;
        // A phone that has not loaded the picture yet shows it at the next start.
        ad.picture = content_.has(j["picture"].text()) ? j["picture"].text() : std::string();
        ad.figure = content_.has(j["figure"].text()) ? j["figure"].text() : std::string();
        if (awake(ad) && (!ad.picture.empty() || !ad.figure.empty() || !ad.item.empty())) {
            list.push_back(std::move(ad));
        }
    }
    if (!cfg.has("appAds") || cfg["appAds"].yes()) {
        Ad gun;
        gun.id = "app-khmerdragon";
        gun.small = "NEW GUN";
        gun.title = "Khmer Dragon";
        gun.text = "Royal Angkor Edition";
        gun.button = "OPEN BOX";
        gun.go = "box/khmerdragon";
        gun.item = "finish/khmerdragon";
        gun.motion = "slide";
        gun.light = rgb(0x2E7BFF);
        gun.layers = SpinStyle::kStars;
        gun.rest = 1;
        // The last clothes that came with an update.
        const std::size_t newest = kOutfits.size() - 1;
        Ad skin;
        skin.id = std::string("app-") + kOutfits[newest].id;
        skin.small = "NEW SKIN";
        skin.title = kOutfits[newest].name;
        skin.text = kOutfits[newest].woman ? "For the heroine" : "For the hero";
        skin.button = "LOOK";
        skin.go = skin.item = std::string("outfit/") + kOutfits[newest].id;
        skin.light = rgb(0xE86AC0);
        skin.layers = SpinStyle::kPetals;
        skin.rest = 1;
        for (Ad* ad : {&gun, &skin}) {
            if (awake(*ad)) {
                list.push_back(std::move(*ad));
            }
        }
    }
    if (list.size() > 5) {
        list.resize(5);
    }
    return list;
}

void Game::dropPoster() {
    glDeleteTextures(1, &poster_.picture);
    poster_ = {};
    // It is made again when the screen comes back.
    if (popup_ == Popup::kAd) {
        adTime_ = -1.0f;
        adWait_ = 0.0f;
    }
}

void Game::nextAd() {
    dropPoster();
    adTime_ = -1.0f;
    adWait_ = 0.0f;
    ++ad_;
    popup_ = Popup::kNone;
}

void Game::stepAds(float stepSeconds) {
    if (popup_ == Popup::kAd && adTime_ >= 0.0f) {
        adTime_ += stepSeconds;
        return;
    }
    if (screen_ == Screen::kMatch || screen_ == Screen::kMatchLoading) {
        adsDone_ = true;
    }
    if (adsDone_ || !gpu_ || !gpu_->sceneReady || screen_ != Screen::kLobby || nextScreen_ != screen_ || fade_ > 0.0f || wardrobe_ != Wardrobe::kClosed || searching() ||
        (popup_ != Popup::kNone && popup_ != Popup::kAd)) {
        return;
    }
    adWait_ += stepSeconds;
    if (ads_.empty()) {
        // The lobby is seen first. The server has a moment to answer.
        if (adWait_ < 0.7f || (!online_.cfg().has("t") && adWait_ < 3.0f)) {
            return;
        }
        ads_ = adsNow();
        ad_ = 0;
        adWait_ = 0.0f;
    }
    if (ad_ >= ads_.size()) {
        adsDone_ = true;
        ads_.clear();
        store();
        return;
    }
    // Everything is ready before the card opens.
    const Ad& ad = ads_[ad_];
    const bool late = adWait_ > 2.5f;
    if (!late && ((!ad.picture.empty() && pictureNamed(ad.picture) == 0) || (!ad.figure.empty() && pictureNamed(ad.figure) == 0))) {
        return;
    }
    if (ad.figure.empty() && !ad.item.empty()) {
        const Prize prize = prizeOf(ad.item, 0);
        const bool gun = prize.kind == Prize::Kind::kFinish;
        if (gun && !late && kFinishes[prize.item].body == kFileBody && !GearModels::fromFile(GearModels::shownOn(&kFinishes[prize.item]), &kFinishes[prize.item])) {
            return;  // its model is on the way
        }
        const auto shown = [&](SkinKind kind, std::size_t item, std::size_t finish) {
            poster_ = gpu_->match.pictures.poster(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles, [this](const Item& clothes) { return modelOf(clothes); }, kind, item, finish);
        };
        if (gun) {
            shown(SkinKind::kGun, 0, prize.item);
        } else if (prize.kind == Prize::Kind::kItem && prize.shelf == Shelf::kOutfit) {
            shown(SkinKind::kOutfit, prize.item, 0);
        }
    }
    if (ad.rest > 0) {
        if (save_.adsUntil.size() >= 40) {
            save_.adsUntil.erase(std::next(save_.adsUntil.begin()));
        }
        save_.adsUntil[ad.id] = today() + ad.rest;
    }
    popup_ = Popup::kAd;
    adTime_ = 0.0f;
    mixer_.play(Sound::kStarFall, 0.8f);
}

// A flat picture that lives: it comes in, breathes, and the wind moves its rims, hair and cloth.
void Game::drawFigure(UiRenderer& draw, GLuint picture, bool turned, Rect place, const Ad& ad, float time, float opacity) const {
    constexpr int kAcross = 12;
    constexpr int kDown = 18;
    const float t = time / kEnter;
    const float in = spring(t);
    const float left = 1.0f - std::clamp(t, 0.0f, 1.0f);
    float dx = 0.0f, dy = 0.0f, size = 1.0f, thin = 1.0f;
    if (ad.motion == "zoom") {
        size = 1.0f + 1.6f * left * left;
    } else if (ad.motion == "flip") {
        thin = std::cos(left * left * 4.5f * kTau * 0.5f);
    } else if (ad.motion == "slide") {
        dx = -1400.0f * (1.0f - in);
    } else if (ad.motion == "drop") {
        dy = -1000.0f * (1.0f - in);
    } else {
        dy = 640.0f * (1.0f - in);
    }
    opacity *= std::min(1.0f, t * 2.5f);
    const bool lying = place.w > place.h;  // a weapon has no feet: it floats
    const float tilt = lying ? -0.10f + 0.035f * std::sin(time * 1.3f) : 0.0f;
    dy += lying ? 12.0f * std::sin(time * 1.7f) : 0.0f;
    const float wind = ad.wind * (lying ? 0.25f : 1.0f) * place.h;
    const auto at = [&](float u, float v) {
        // Feet and face stay, everything at the rim goes with the wind.
        const float rim = std::fabs(u - 0.5f) * 2.0f;
        const float loose = rim * rim * (0.35f + 0.65f * std::sin(std::min(1.0f, v * 1.15f) * kTau * 0.5f));
        const float wave = std::sin(time * 2.6f - v * 7.0f + u * 4.0f) + 0.45f * std::sin(time * 4.3f + v * 11.0f - u * 3.0f);
        const float lean = std::sin(time * 1.1f) * 0.006f * (1.0f - v);
        float x = (u - 0.5f) * place.w * thin * size + wind * (0.022f * loose * wave + lean);
        // It breathes: the chest goes up a little.
        float y = (v - 0.5f) * place.h * size - (lying ? 0.0f : place.h * 0.007f * std::sin(time * 1.9f) * (1.0f - v)) + wind * 0.007f * loose * std::cos(time * 3.1f + u * 6.0f);
        const float c = std::cos(tilt), s = std::sin(tilt);
        return Point2{place.centerX() + dx + x * c - y * s, place.centerY() + dy + x * s + y * c};
    };
    const auto whole = [&](Color color, float ox, float oy) {
        for (int j = 0; j < kDown; ++j) {
            for (int i = 0; i < kAcross; ++i) {
                const float u0 = static_cast<float>(i) / kAcross, u1 = static_cast<float>(i + 1) / kAcross;
                const float v0 = static_cast<float>(j) / kDown, v1 = static_cast<float>(j + 1) / kDown;
                Point2 p[4] = {at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1)};
                for (Point2& q : p) {
                    q.x += ox;
                    q.y += oy;
                }
                const auto uv = [&](float u, float v) { return Point2{u, turned ? 1.0f - v : v}; };
                draw.picture(p, {uv(u0, v0), uv(u1, v0), uv(u1, v1), uv(u0, v1)}, color);
            }
        }
    };
    draw.setPicture(picture);
    if (left > 0.0f && (ad.motion == "slide" || ad.motion == "drop")) {
        // Pictures of light stay behind for a moment.
        for (int i = 3; i >= 1; --i) {
            const float k = static_cast<float>(i) * 150.0f * left;
            whole(mix(ad.light, colors::kWhite, 0.3f).withAlpha(0.22f * opacity), ad.motion == "slide" ? -k : 0.0f, ad.motion == "drop" ? -k : 0.0f);
        }
    }
    // A soft shadow lifts it off the card.
    whole(Color{4, 4, 20, 255}.withAlpha(0.35f * opacity), 14.0f, 16.0f);
    whole(Color{}.withAlpha(opacity), 0.0f, 0.0f);
    const float flash = std::max(0.0f, 1.0f - std::fabs(time - kEnter) * 3.2f) + 0.10f + 0.06f * std::sin(time * 2.2f);
    draw.setLight(true);
    whole(mix(ad.light, colors::kWhite, 0.35f).withAlpha(std::min(0.8f, flash) * opacity), 0.0f, 0.0f);
    draw.setLight(false);
}

void Game::drawAd(Ui& ui) {
    UiRenderer& draw = ui.draw();
    if (ad_ >= ads_.size() || adTime_ < 0.0f) {
        return;
    }
    const Ad ad = ads_[ad_];
    const float t = adTime_;
    const float open = spring(t / 0.35f);
    const float seen = std::min(1.0f, t / 0.25f);
    const Color light = ad.light;
    const Color pale = mix(light, colors::kWhite, 0.5f);
    const Color dark = mix(light, rgb(0x080818), 0.80f);
    const Color night = Color{3, 5, 20, 255}.withAlpha(0.80f * seen);
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {night, night});

    const float wide = std::min(1220.0f, ui.width() - 90.0f);
    const float high = 640.0f;
    const Rect card{(ui.width() - wide * open) * 0.5f, 452.0f - high * 0.5f * open, wide * open, high * open};
    rays(draw, card.centerX(), card.centerY(), 200.0f, 1100.0f, 20, t * 0.12f, light.withAlpha(0.22f * seen));
    draw.glow(card, light.withAlpha((0.60f + 0.15f * std::sin(t * 2.4f)) * seen), 46.0f, 20.0f);
    draw.panel(card, {mix(dark, light, 0.42f), dark, {}, 0.0f, 20.0f, 0.0f});

    // ------------------------------------------------------- the background
    const GLuint figure = ad.figure.empty() ? poster_.picture : pictureNamed(ad.figure);
    const bool lying = ad.figure.empty() && poster_.shape > 1.2f;
    draw.clip(card.grown(-4.0f));
    static const char kBack = 0;
    paintEffect(ui, ad.effect, &kBack, {card.x, card.centerY() - card.w * 0.5f, card.w, card.w}, light, pale, 0.5f, seen, false);
    if (!ad.picture.empty() && pictureNamed(ad.picture) != 0) {
        // The camera goes slowly over the picture.
        Rect wide2 = card;
        const float zoom = 1.045f + 0.035f * std::sin(t * 0.5f);
        wide2.w *= zoom;
        wide2.h *= zoom;
        wide2.x = card.centerX() - wide2.w * 0.5f + 10.0f * std::sin(t * 0.37f);
        wide2.y = card.centerY() - wide2.h * 0.5f + 5.0f * std::cos(t * 0.43f);
        gpu_->slides[ad.picture].drawIn(draw, wide2, seen);
    }
    const float fx = card.x + card.w * (lying ? 0.33f : 0.30f);
    if (figure != 0 || (ad.picture.empty() && !ad.item.empty())) {
        rays(draw, fx, card.centerY() - 20.0f, 40.0f, 760.0f, 18, -t * 0.25f, pale.withAlpha(0.42f * seen));
        draw.glow({fx - 130.0f, card.centerY() - 170.0f, 260.0f, 260.0f}, light.withAlpha(0.75f * seen), 170.0f, 130.0f);
        seal(draw, fx, card.centerY() - 10.0f, (lying ? 270.0f : 250.0f) * open, t * 0.5f, pale.withAlpha(0.55f * seen));
    }
    // Large soft lights far behind.
    for (int i = 0; i < 9; ++i) {
        const float r = 26.0f + 44.0f * props::chance(i * 7 + 2);
        const float go = std::fmod(props::chance(i * 3 + 1) + t * (0.02f + 0.02f * props::chance(i * 5)), 1.0f);
        const float x = card.x + props::chance(i * 11 + 4) * card.w + 30.0f * std::sin(t * 0.6f + static_cast<float>(i));
        draw.glow({x - 2.0f, card.bottom() - go * (card.h + 120.0f) + 60.0f, 4.0f, 4.0f}, pale.withAlpha(0.30f * std::sin(go * kTau * 0.5f) * seen), r, 2.0f);
    }
    draw.unclip();

    // ------------------------------------------------------- the frame
    draw.panel(card, {Color{0, 0, 0, 0}, Color{0, 0, 0, 0}, mix(colors::kGoldLight, light, 0.25f).withAlpha(seen), 4.0f, 20.0f, 0.0f});
    draw.panel(card.grown(-10.0f), {Color{0, 0, 0, 0}, Color{0, 0, 0, 0}, pale.withAlpha(0.35f * seen), 1.5f, 13.0f, 0.0f});
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sy : {-1.0f, 1.0f}) {
            const float x = card.centerX() + sx * card.w * 0.5f;
            const float y = card.centerY() + sy * card.h * 0.5f;
            draw.polygon({{x, y - 17.0f}, {x + 17.0f, y}, {x, y + 17.0f}, {x - 17.0f, y}}, colors::kGold.withAlpha(seen));
            draw.polygon({{x, y - 9.0f}, {x + 9.0f, y}, {x, y + 9.0f}, {x - 9.0f, y}}, pale.withAlpha(seen));
            sparkle(draw, x, y, 26.0f + 8.0f * std::sin(t * 3.0f + sx + sy * 2.0f), colors::kWhite.withAlpha(0.8f * seen));
        }
    }

    // ------------------------------------------------------- the skin, larger than its card
    const bool words = !ad.title.empty() || !ad.text.empty() || !ad.small.empty();
    if (figure != 0) {
        const float shape = ad.figure.empty() ? poster_.shape : gpu_->slides[ad.figure].shape();
        float h2 = lying ? 0.0f : 800.0f;
        float w2 = h2 * shape;
        const float most = card.w * (lying ? 0.64f : words ? 0.62f : 0.95f);
        if (lying || w2 > most) {
            w2 = most;
            h2 = w2 / shape;
        }
        const float y = lying || h2 < 700.0f ? card.centerY() - 14.0f : card.bottom() - 6.0f - h2 * 0.5f;
        drawFigure(draw, figure, ad.figure.empty(), {fx - w2 * 0.5f, y - h2 * 0.5f, w2, h2}, ad, t, 1.0f);
    } else if (ad.picture.empty() && !ad.item.empty()) {
        const float s = 430.0f * open;
        drawPrize(ui, prizeOf(ad.item, 0), {fx - s * 0.5f, card.centerY() - s * 0.5f + 12.0f * std::sin(t * 1.8f), s, s}, seen);
    }

    // ------------------------------------------------------- in front
    rain(draw, ad.layers, light, t, ui.width(), ui.height(), 0.9f * seen);
    draw.clip(card);
    // A band of light runs over the card.
    const float run = std::fmod(t, 3.6f) / 1.1f;
    if (run < 1.0f) {
        const float x = card.x - 260.0f + run * (card.w + 520.0f);
        const Color none = colors::kWhite.withAlpha(0.0f);
        const Color band = colors::kWhite.withAlpha(0.30f);
        draw.setLight(true);
        draw.quad({{x, card.y}, {x + 80.0f, card.y}, {x - 90.0f, card.bottom()}, {x - 170.0f, card.bottom()}}, {none, band, band, none});
        draw.quad({{x + 80.0f, card.y}, {x + 160.0f, card.y}, {x - 10.0f, card.bottom()}, {x - 90.0f, card.bottom()}}, {band, none, none, band});
        draw.setLight(false);
    }
    draw.unclip();
    for (int i = 0; i < 12; ++i) {
        // Small stars that light up around the skin.
        const float go = std::fmod(t * 0.7f + props::chance(i * 9), 1.0f);
        const float a = (props::chance(i * 13 + static_cast<int>(t * 0.7f + props::chance(i * 9)) * 7)) * kTau;
        const float r = 150.0f + 210.0f * props::chance(i * 17);
        sparkle(draw, fx + std::cos(a) * r, card.centerY() + std::sin(a) * r, 30.0f * std::sin(go * kTau * 0.5f), colors::kWhite.withAlpha(0.85f * std::sin(go * kTau * 0.5f) * seen));
    }

    // ------------------------------------------------------- words, one after the other
    draw.clip(card.grown(-4.0f));
    const float area = card.w * (lying ? 0.35f : figure != 0 || ad.picture.empty() ? 0.40f : 0.80f);
    const float right = card.right() - 46.0f;
    const auto arrive = [&](int n) { return smooth((t - 0.35f - 0.12f * static_cast<float>(n)) / 0.35f); };
    const auto fit = [&](const std::string& s, float size, Face face) { return size * std::min(1.0f, area / std::max(1.0f, font_.measure(face, size, s))); };
    if (words && ad.picture.empty() == false) {
        draw.quad({{right - area - 60.0f, card.y + 6.0f}, {card.right() - 6.0f, card.y + 6.0f}, {card.right() - 6.0f, card.bottom() - 6.0f}, {right - area - 60.0f, card.bottom() - 6.0f}},
                  {dark.withAlpha(0.0f), dark.withAlpha(0.75f * seen), dark.withAlpha(0.75f * seen), dark.withAlpha(0.0f)});
    }
    float y = card.centerY() - 120.0f;
    if (!ad.small.empty()) {
        const float size = fit(ad.small, 27.0f, Face::kTitle);
        const float w2 = font_.measure(Face::kTitle, size, ad.small) + 44.0f;
        const float x = right - w2 + (1.0f - arrive(0)) * 200.0f;
        draw.panel({x, y - 23.0f, w2, 46.0f}, {mix(light, colors::kWhite, 0.15f).withAlpha(arrive(0)), mix(light, rgb(0x100820), 0.35f).withAlpha(arrive(0)), colors::kWhite.withAlpha(0.8f * arrive(0)), 2.0f, 6.0f, 10.0f});
        ui.label(ad.small, x + w2 * 0.5f, y, size, colors::kWhite.withAlpha(arrive(0)), Align::kCenter, Face::kTitle);
    }
    y += 82.0f;
    if (!ad.title.empty()) {
        const float k = arrive(1);
        ui.title(ad.title, right + (1.0f - k) * (area + 80.0f), y, fit(ad.title, 76.0f, Face::kTitle), mix(colors::kGoldLight, colors::kWhite, 0.45f + 0.35f * std::sin(t * 2.0f)), Align::kRight);
    }
    y += 62.0f;
    if (!ad.text.empty()) {
        ui.label(ad.text, right + (1.0f - arrive(2)) * 200.0f, y, fit(ad.text, 32.0f, Face::kBody), colors::kWhite.withAlpha(arrive(2)), Align::kRight);
    }

    draw.unclip();

    // ------------------------------------------------------- what can be touched
    bool go = false;
    if (!ad.button.empty() && !ad.go.empty()) {
        const float k = arrive(3);
        const float beat = 1.0f + 0.025f * std::sin(t * 4.0f);
        const Rect full{right - 300.0f, y + 44.0f, 300.0f, 88.0f};
        const Ui::Touch touch = ui.touch("ad go", full);
        const Rect r = full.grown(touch.held ? -4.0f : 6.0f * (beat - 1.0f) * 40.0f);
        draw.glow(r, colors::kGold.withAlpha(0.55f * k), 26.0f, 10.0f, 14.0f);
        draw.panel(r, {colors::kGoldLight.withAlpha(k), rgb(0xFFAE00).withAlpha(k), colors::kWhite.withAlpha(0.8f * k), 2.5f, 10.0f, 14.0f});
        ui.label(ad.button, r.centerX(), r.centerY(), 40.0f * std::min(1.0f, 250.0f / std::max(1.0f, font_.measure(Face::kTitle, 40.0f, ad.button))), colors::kInk.withAlpha(k), Align::kCenter, Face::kTitle);
        go = touch.clicked && k > 0.5f;
    }
    const Rect close{card.right() - 34.0f, card.y - 34.0f, 72.0f, 72.0f};
    const Ui::Touch cross = ui.touch("ad close", close.grown(10.0f));
    draw.panel(close, {rgb(0x24387E).withAlpha(seen), rgb(0x0D1740).withAlpha(seen), colors::kWhite.withAlpha(0.9f * seen), 3.0f, 36.0f, 0.0f});
    draw.icon(Icon::kClose, close.centerX(), close.centerY(), 40.0f, colors::kWhite.withAlpha(seen));
    const bool rests = save_.adsUntil.count("") != 0 && today() < save_.adsUntil[""];
    const Rect tick{card.centerX() - 170.0f, card.bottom() + 24.0f, 340.0f, 56.0f};
    if (ui.touch("ad rest", tick).clicked) {
        if (rests) {
            save_.adsUntil.erase("");
        } else {
            save_.adsUntil[""] = today() + 1;
        }
        mixer_.play(Sound::kSwitch);
    }
    const Rect box{tick.x + 6.0f, tick.centerY() - 17.0f, 34.0f, 34.0f};
    draw.panel(box, {rgb(0x0D1740).withAlpha(seen), rgb(0x0D1740).withAlpha(seen), colors::kWhite.withAlpha(0.8f * seen), 2.5f, 6.0f, 0.0f});
    if (rests) {
        draw.icon(Icon::kCheck, box.centerX(), box.centerY(), 30.0f, colors::kGreen);
    }
    ui.label("Do not show again today", box.right() + 14.0f, tick.centerY(), 24.0f, colors::kWhite.withAlpha(0.9f * seen));
    if (ads_.size() > 1) {
        const std::string place = std::to_string(ad_ + 1) + " / " + std::to_string(ads_.size());
        ui.label(place, card.right() - 24.0f, tick.centerY(), 24.0f, colors::kSoft.withAlpha(seen), Align::kRight);
    }
    if (go) {
        // Who follows one picture does not want the others now.
        dropPoster();
        popup_ = Popup::kNone;
        adsDone_ = true;
        ads_.clear();
        store();
        mixer_.play(Sound::kConfirm);
        goTo(ad.go);
    } else if (cross.clicked) {
        if (rests) {
            ad_ = ads_.size();
        }
        nextAd();
    }
}

}  // namespace totoyo
