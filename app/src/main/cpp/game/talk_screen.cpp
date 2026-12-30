// Dances and talking in a match: the buttons, the choices, the messages on the screen, and the page to write.
#include <algorithm>
#include <cmath>

#include "game/game.h"
#include "game/match.h"
#include "scenes/dances.h"

namespace totoyo {
namespace {

constexpr Color kAllColor{255, 206, 84, 255};
constexpr Color kTeamColor{96, 232, 150, 255};
constexpr float kLineSeconds = 9.0f;  // a message stays on the screen
constexpr std::size_t kRangeCount = 3;

constexpr const char* kQuick[] = {"Enemy here!", "Follow me", "I need help", "Go go go!", "Wait for me", "I need bullets", "Good game!", "Let's dance!"};

const char* rangeName(Talk::Range range) {
    return range == Talk::Range::kAll ? "ALL" : range == Talk::Range::kTeam ? "TEAM" : "OFF";
}
Color rangeColor(Talk::Range range) {
    return range == Talk::Range::kAll ? kAllColor : range == Talk::Range::kTeam ? kTeamColor : colors::kSoft;
}
// Top to bottom.
Talk::Range rangeAt(std::size_t i) { return static_cast<Talk::Range>(2 - static_cast<int>(i)); }

void bar(UiRenderer& draw, Point2 a, Point2 b, float thick, Color color) {
    const float x = b.x - a.x;
    const float y = b.y - a.y;
    const float n = std::max(0.01f, std::sqrt(x * x + y * y));
    const Point2 side{-y / n * thick, x / n * thick};
    draw.polygon({{a.x + side.x, a.y + side.y}, {b.x + side.x, b.y + side.y}, {b.x - side.x, b.y - side.y}, {a.x - side.x, a.y - side.y}}, color);
    for (const Point2 p : {a, b}) {
        draw.panel({p.x - thick, p.y - thick, thick * 2.0f, thick * 2.0f}, {color, color, {}, 0.0f, thick, 0.0f});
    }
}

// A little person who really does the dance. foot: the place between the feet. unit: pixels for a meter.
void dancer(UiRenderer& draw, const HeroPose& p, Point2 foot, float unit, Color color, Color light) {
    const Mat4 body = Mat4::rotationY(p.spin + 0.25f);
    const Mat4 hips = body * Mat4::translation(p.hips) * Mat4::rotationY(p.hipTurn) * Mat4::rotationX(p.hipsLean) * Mat4::rotationZ(p.roll);
    const Mat4 chest = hips * Mat4::translation({0.0f, 0.045f, 0.0f}) * Mat4::rotationY(p.spineTurn - p.hipTurn) * Mat4::rotationZ(p.sideLean) * Mat4::rotationX(p.spineLean);
    const auto flat = [&](const Mat4& m, Vec3 at) {
        const Vec3 v = m.transformPoint(at);
        return Point2{foot.x + v.x * unit, foot.y - v.y * unit};
    };
    for (int side = 1; side >= 0; --side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Color shade = side == 0 ? color : light;
        const Mat4 thigh = hips * Mat4::translation({0.10f * sign, -0.03f, 0.0f}) * Mat4::rotationX(-p.legSwing[side]) * Mat4::rotationZ(p.legOut[side] * sign);
        const Mat4 shin = thigh * Mat4::translation({0.0f, -0.43f, 0.0f}) * Mat4::rotationX(p.knee[side]);
        bar(draw, flat(thigh, {}), flat(shin, {}), 0.062f * unit, shade);
        bar(draw, flat(shin, {}), flat(shin, {0.0f, -0.40f, 0.0f}), 0.050f * unit, shade);
        const Mat4 upper = chest * Mat4::translation({0.17f * sign, 0.385f, 0.0f}) * Mat4::rotationX(-p.armSwing[side]) * Mat4::rotationZ(p.armOut[side] * sign) * Mat4::rotationY(p.twist[side] * sign);
        const Mat4 fore = upper * Mat4::translation({0.0f, -0.28f, 0.0f}) * Mat4::rotationX(-p.elbow[side]);
        bar(draw, flat(upper, {}), flat(fore, {}), 0.046f * unit, shade);
        bar(draw, flat(fore, {}), flat(fore, {0.0f, -0.29f, 0.0f}), 0.040f * unit, shade);
    }
    bar(draw, flat(hips, {}), flat(chest, {0.0f, 0.34f, 0.0f}), 0.115f * unit, color);
    const Point2 head = flat(chest * Mat4::translation({0.0f, 0.372f, 0.0f}) * Mat4::rotationX(p.headNod), {0.0f, 0.18f, 0.0f});
    const float r = 0.135f * unit;
    draw.panel({head.x - r, head.y - r, r * 2.0f, r * 2.0f}, {color, color, {}, 0.0f, r, 0.0f});
}

Rect tileOf(const Ui& ui, std::size_t i) {
    constexpr float w = 178.0f;
    constexpr float h = 158.0f;
    const float left = ui.width() * 0.5f - 2.0f * w - 15.0f;
    return {left + static_cast<float>(i % 4) * (w + 10.0f), 282.0f + static_cast<float>(i / 4) * (h + 10.0f), w, h};
}

}  // namespace

// ---------------------------------------------------------------- Dances

void Match::dance(int style) {
    if (style < 0 || style >= static_cast<int>(kDanceCount) || !mayDance()) {
        return;
    }
    if (dance_ < 0) {
        danceYaw_ = yaw_;
        dancePitch_ = pitch_;
        danceLook_ = false;
    }
    dance_ = style;
    danceTime_ = 0.0f;
    danceTell_ = 0.0f;
    joined_ = false;
    aimOn_ = sprintOn_ = false;
    leanTo_ = 0;
    controls_.unlockRun();
}

void Match::stopDance() {
    if (dance_ < 0) {
        return;
    }
    dance_ = -1;
    if (!danceLook_) {
        // Nobody moved the camera, so the player looks again where he looked before.
        yaw_ = danceYaw_;
        pitch_ = dancePitch_;
    }
    tellDance(0, 0);
}

bool Match::mayDance() const {
    return player_.travel() == Travel::kGround && driving_ < 0 && stands(0) && helps() < 0 && !battle_.bag().healing();
}

void Match::tellDance(int fighter, int amount) {
    if (net_ != nullptr) {
        NetEvent e;
        e.kind = NetEvent::kDance;
        e.a = net_->slotOf(fighter);
        e.amount = amount;
        net_->send(e);
    }
}

void Match::updateDances(float stepSeconds) {
    if (dance_ >= 0) {
        danceTime_ += stepSeconds;
        danceLook_ = danceLook_ || controls_.lookX() != 0.0f || controls_.lookY() != 0.0f;
        danceTell_ -= stepSeconds;
        if (danceTell_ <= 0.0f) {
            // Again and again, for those who come later.
            danceTell_ = 4.0f;
            tellDance(0, dance_ + 1);
        }
    }
    auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        Bot& bot = list[i];
        if (bot.remote || !bot.alive || !bot.there) {
            continue;
        }
        const int number = static_cast<int>(i) + 1;
        bot.danceTell -= stepSeconds;
        if (bot.dance != bot.danceTold || (bot.dance >= 0 && bot.danceTell <= 0.0f)) {
            bot.danceTold = bot.dance;
            bot.danceTell = 4.0f;
            tellDance(number, bot.dance + 1);
        }
        if (bot.dance >= 0 || bot.body.travel() != Travel::kGround) {
            continue;
        }
        if (phase_ == Phase::kWaiting && random() < stepSeconds * 0.022f) {
            bots_.dance(i, static_cast<int>(random() * static_cast<float>(kDanceCount)) % static_cast<int>(kDanceCount), 0.0f, 7.0f + 8.0f * random());
        } else if (dance_ >= 0 && danceTime_ > 1.2f && !joined_ && bot.team == 0 && length(bot.body.position() - player_.position()) < 11.0f) {
            // Friends join in, step by step together.
            bots_.dance(i, dance_, danceTime_, 14.0f);
        }
    }
    joined_ = joined_ || (dance_ >= 0 && danceTime_ > 1.6f);
}

float Match::danceMusic(Sound music) const {
    float loud = 0.0f;
    if (dance_ >= 0 && kDances[static_cast<std::size_t>(dance_)].music == music && !eliminated_) {
        loud = 0.75f;
    }
    for (const Bot& bot : bots_.list()) {
        if (bot.alive && bot.there && bot.dance >= 0 && kDances[static_cast<std::size_t>(bot.dance)].music == music) {
            float near = 0.0f;
            float side = 0.0f;
            hear(bot.body.position() + Vec3{0.0f, 1.0f, 0.0f}, 7.0f, &near, &side);
            loud = std::max(loud, near < 0.03f ? 0.0f : 0.70f * near);
        }
    }
    // Only one piece at a time next to the own one.
    return dance_ >= 0 && kDances[static_cast<std::size_t>(dance_)].music != music ? 0.0f : loud;
}

void Match::drawDances(SceneRenderer& renderer) const {
    if (dance_ >= 0 && !eliminated_) {
        drawDanceLight(renderer, static_cast<std::size_t>(dance_), danceTime_, player_.position(), player_.heading(), std::min(1.0f, danceTime_ * 2.5f), length(player_.position() - drawnFrom().eye));
    }
    for (const Bot& bot : bots_.list()) {
        if (bot.alive && bot.there && bot.dance >= 0 && bot.body.travel() == Travel::kGround) {
            const Vec3 at = bot.body.position();
            const float far = length(at - drawnFrom().eye);
            if (far < 90.0f && renderer.sees(at + Vec3{0.0f, 1.2f, 0.0f}, 2.4f)) {
                drawDanceLight(renderer, static_cast<std::size_t>(bot.dance), bot.danceTime, at, bot.body.heading(), std::min(1.0f, bot.danceTime * 2.5f), far);
            }
        }
    }
}

// ---------------------------------------------------------------- Buttons

void Match::addTalkButtons(const Ui& ui, std::vector<MatchControls::Button>* buttons) const {
    std::vector<MatchControls::Button> first;
    const auto box = [&](MatchButton id, Rect r) { first.push_back({id, r.centerX(), r.centerY(), r.h * 0.5f, r.w * 0.5f}); };
    if (panel_ == Panel::kDance) {
        for (std::size_t i = 0; i < kDanceCount; ++i) {
            box(static_cast<MatchButton>(static_cast<int>(MatchButton::kDance0) + static_cast<int>(i)), tileOf(ui, i));
        }
        const Rect last = tileOf(ui, 3);
        first.push_back({MatchButton::kPanelClose, last.right() - 24.0f, last.y - 34.0f, 28.0f, 0.0f});
    } else if (panel_ != Panel::kNone) {
        for (std::size_t i = 0; i < kRangeCount; ++i) {
            box(static_cast<MatchButton>(static_cast<int>(MatchButton::kRange0) + static_cast<int>(i)), rangeBox(ui, i));
        }
    }
    for (const MatchButton id : {MatchButton::kChat, MatchButton::kMic, MatchButton::kListen}) {
        first.push_back(talkPlace(ui, id));
    }
    if (mayDance()) {
        first.push_back(talkPlace(ui, MatchButton::kDance));
    }
    buttons->insert(buttons->begin(), first.begin(), first.end());
}

MatchControls::Button Match::talkPlace(const Ui& ui, MatchButton id) const {
    MatchControls::Button button = layout_.place(ui, id);
    // On short screens the health bar or the arrows for watching others need this place. Where the player
    // put a button it stays.
    if (layout_.change(ControlLayout::indexOf(id)).isNormal()) {
        const float edge = ui.left() + 525.0f;
        if (watching() && ui.width() * 0.5f - 370.0f < edge) {
            button.y -= 130.0f;
        } else if (ui.width() * 0.5f - 320.0f < edge) {
            button.y -= 66.0f;
        }
    }
    return button;
}

Rect Match::rangeBox(const Ui& ui, std::size_t i) const {
    const MatchControls::Button at = talkPlace(ui, panel_ == Panel::kMic ? MatchButton::kMic : MatchButton::kListen);
    const MatchControls::Button other = talkPlace(ui, MatchButton::kChat);
    // Above both rows of buttons if they are where they were.
    const float bottom = std::max(230.0f, (std::fabs(other.x - at.x) < 120.0f ? std::min(at.y, other.y) : at.y) - at.radius - 14.0f);
    const float x = std::clamp(at.x - at.radius, ui.left(), ui.right() - 330.0f);
    return {x, bottom - 62.0f * static_cast<float>(kRangeCount - i), 330.0f, 56.0f};
}

void Match::pressTalkButtons() {
    const auto toggle = [this](Panel panel) {
        panel_ = panel_ == panel ? Panel::kNone : panel;
        cues_.push_back({Sound::kClick, 0.7f, false, {}});
    };
    if (controls_.pressed(MatchButton::kDance)) {
        toggle(Panel::kDance);
    } else if (controls_.pressed(MatchButton::kMic)) {
        toggle(Panel::kMic);
    } else if (controls_.pressed(MatchButton::kListen)) {
        toggle(Panel::kListen);
    } else if (controls_.pressed(MatchButton::kPanelClose) || controls_.pressed(MatchButton::kChat)) {
        panel_ = Panel::kNone;
    }
    if (panel_ == Panel::kDance && !mayDance()) {
        panel_ = Panel::kNone;
    }
    for (std::size_t i = 0; i < kRangeCount; ++i) {
        if (talk_ != nullptr && controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kRange0) + static_cast<int>(i)))) {
            if (panel_ == Panel::kMic) {
                talk_->setMic(rangeAt(i));
            } else {
                talk_->setListen(rangeAt(i));
            }
            panel_ = Panel::kNone;
            cues_.push_back({Sound::kConfirm, 0.6f, false, {}});
        }
    }
    for (std::size_t i = 0; i < kDanceCount; ++i) {
        if (controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kDance0) + static_cast<int>(i)))) {
            standUp_ = player_.stance() != Stance::kStand;
            dance(static_cast<int>(i));
            panel_ = Panel::kNone;
        }
    }
}

std::array<Talk::Ear, NetPlay::kSlots> Match::ears() const {
    std::array<Talk::Ear, NetPlay::kSlots> ears{};
    if (net_ == nullptr) {
        return ears;
    }
    const auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const int slot = net_->slotOf(static_cast<int>(i) + 1);
        if (slot < 0 || slot >= NetPlay::kSlots) {
            continue;
        }
        Talk::Ear& ear = ears[static_cast<std::size_t>(slot)];
        ear.volume = 0.0f;
        if (list[i].there && list[i].alive) {
            hear(list[i].body.position() + Vec3{0.0f, 1.6f, 0.0f}, 30.0f, &ear.volume, &ear.side);
        }
        if (phase_ == Phase::kWaiting) {
            ear.volume = std::max(ear.volume, 0.45f);  // here all talk with all
        }
    }
    return ears;
}

void Match::drawTalk(Ui& ui) const {
    if (talk_ == nullptr) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const Color back{9, 16, 44, 255};
    // The messages, from the newest at the bottom to the older ones.
    const MatchControls::Button place = talkPlace(ui, MatchButton::kChat);
    const float x = std::min(place.x - place.radius, ui.right() - 470.0f);
    float y = std::max(250.0f, place.y - place.radius - 12.0f);
    if (panel_ != Panel::kMic && panel_ != Panel::kListen) {
        constexpr float kSize = 20.0f;
        constexpr float kWide = 430.0f;
        const auto& lines = talk_->lines();
        int shown = 0;
        for (auto line = lines.rbegin(); line != lines.rend() && shown < 5; ++line) {
            if (line->age > kLineSeconds) {
                break;
            }
            const float alpha = std::min(1.0f, (kLineSeconds - line->age) * 1.5f);
            const Color color = line->slot < 0 ? colors::kSoft : line->all ? kAllColor : kTeamColor;
            const std::string who = line->slot < 0 ? "" : std::string(line->all ? "[All] " : "[Team] ") + line->name + ": ";
            const float whoWide = who.empty() ? 0.0f : ui.font().measure(Face::kBody, kSize, who) + 4.0f;
            // One or two rows, words stay whole.
            std::string rows[2];
            int row = 0;
            std::size_t at = 0;
            while (at < line->text.size()) {
                std::size_t end = line->text.find(' ', at);
                end = end == std::string::npos ? line->text.size() : end;
                const std::string word = line->text.substr(at, end - at);
                const std::string longer = rows[row].empty() ? word : rows[row] + " " + word;
                if (row == 0 && !rows[0].empty() && whoWide + ui.font().measure(Face::kBody, kSize, longer) > kWide) {
                    row = 1;
                    rows[1] = word;
                } else {
                    rows[row] = longer;
                }
                at = end + 1;
            }
            const int count = rows[1].empty() ? 1 : 2;
            const float high = 27.0f * static_cast<float>(count) + 4.0f;
            const float wide = std::max(whoWide + ui.font().measure(Face::kBody, kSize, rows[0]), count == 2 ? ui.font().measure(Face::kBody, kSize, rows[1]) : 0.0f);
            y -= high + 3.0f;
            draw.panel({x, y, std::min(wide, kWide + 40.0f) + 22.0f, high}, {back.withAlpha(0.60f * alpha), back.withAlpha(0.48f * alpha), {}, 0.0f, 6.0f, 0.0f});
            ui.label(who, x + 10.0f, y + 15.5f, kSize, color.withAlpha(alpha));
            for (int i = 0; i < count; ++i) {
                float size = kSize;
                const float room = kWide + 40.0f - (i == 0 ? whoWide : 0.0f);
                size *= std::min(1.0f, room / std::max(1.0f, ui.font().measure(Face::kBody, kSize, rows[i])));
                ui.label(rows[i], x + 10.0f + (i == 0 ? whoWide : 0.0f), y + 15.5f + 27.0f * static_cast<float>(i), size, colors::kWhite.withAlpha(alpha));
            }
            ++shown;
        }
        // Who speaks right now.
        int speakers = 0;
        for (const int slot : talk_->talkers()) {
            if (!talk_->speaks(slot) || speakers >= 4) {
                continue;
            }
            const Color color = talk_->friendly(slot) ? kTeamColor : kAllColor;
            const std::string name = talk_->nameOf(slot);
            y -= 37.0f;
            const Rect r{x, y, ui.font().measure(Face::kBody, 20.0f, name) + 62.0f, 34.0f};
            draw.glow(r, color.withAlpha(0.30f), 10.0f, 17.0f);
            draw.panel(r, {back.withAlpha(0.75f), back.withAlpha(0.75f), color.withAlpha(0.9f), 2.0f, 17.0f, 0.0f});
            draw.icon(Icon::kSpeaker, r.x + 22.0f, r.centerY(), 24.0f + 3.0f * std::sin(played_ * 18.0f), color);
            ui.label(name, r.x + 42.0f, r.centerY(), 20.0f);
            ++speakers;
        }
    }
    for (const MatchControls::Button& button : controls_.buttons()) {
        const auto id = static_cast<int>(button.id);
        const bool held = controls_.held(button.id);
        const float r = button.radius;
        if (button.id == MatchButton::kChat || button.id == MatchButton::kDance || button.id == MatchButton::kMic || button.id == MatchButton::kListen) {
            const float opacity = layout_.opacity(button.id);
            const Rect circle{button.x - r, button.y - r, r * 2.0f, r * 2.0f};
            Icon icon = button.id == MatchButton::kChat ? Icon::kChat : Icon::kDance;
            Color color = colors::kWhite;
            bool on = false;
            std::string word;
            if (button.id == MatchButton::kMic) {
                const Talk::Range range = talk_->mic();
                on = range != Talk::Range::kOff;
                icon = on ? Icon::kMic : Icon::kMicOff;
                color = on ? rangeColor(range) : colors::kWhite;
                word = on && talk_->micState() == MicState::kAsking ? "..." : on ? rangeName(range) : "";
                if (on && talk_->speaking()) {
                    // Rings grow with the voice.
                    const float grow = 6.0f + 26.0f * talk_->micLevel();
                    draw.panel(circle.grown(grow), {color.withAlpha(0.0f), color.withAlpha(0.0f), color.withAlpha(0.55f * opacity), 3.0f, r + grow, 0.0f});
                }
            } else if (button.id == MatchButton::kListen) {
                const Talk::Range range = talk_->listen();
                icon = range == Talk::Range::kOff ? Icon::kSpeakerOff : Icon::kSpeaker;
                word = range == Talk::Range::kOff ? "" : rangeName(range);
                color = range == Talk::Range::kOff ? colors::kWhite : rangeColor(range);
            } else if (button.id == MatchButton::kDance) {
                on = dance_ >= 0 || panel_ == Panel::kDance;
                color = on ? colors::kGoldLight : colors::kWhite;
            }
            if (on) {
                draw.glow(circle, color.withAlpha(0.40f * opacity), 16.0f, r);
            }
            const Color fill = held ? Color{70, 110, 190, 210} : back.withAlpha(0.60f);
            draw.panel(circle, {fill.withAlpha(static_cast<float>(fill.a) / 255.0f * opacity), fill.withAlpha(static_cast<float>(fill.a) / 255.0f * opacity), color.withAlpha((on ? 1.0f : 0.60f) * opacity), on ? 4.0f : 2.5f, r, 0.0f});
            draw.icon(icon, button.x, button.y - (word.empty() ? 0.0f : r * 0.16f), r * (word.empty() ? 1.20f : 1.02f), color.withAlpha(opacity));
            if (!word.empty()) {
                ui.label(word, button.x, button.y + r * 0.58f, r * 0.40f, color.withAlpha(opacity), Align::kCenter, Face::kTitle);
            }
        } else if (id >= static_cast<int>(MatchButton::kRange0) && id <= static_cast<int>(MatchButton::kRange2)) {
            const auto i = static_cast<std::size_t>(id - static_cast<int>(MatchButton::kRange0));
            const Talk::Range range = rangeAt(i);
            const bool chosen = range == (panel_ == Panel::kMic ? talk_->mic() : talk_->listen());
            const Rect box = rangeBox(ui, i);
            const Color color = rangeColor(range);
            draw.panel(box, {held ? Color{70, 110, 190, 235} : Color{20, 32, 78, 235}, held ? Color{50, 84, 160, 235} : Color{10, 17, 48, 240}, chosen ? color : colors::kWhite.withAlpha(0.25f), chosen ? 3.5f : 1.5f, 10.0f, 0.0f});
            const bool off = range == Talk::Range::kOff;
            draw.icon(panel_ == Panel::kMic ? (off ? Icon::kMicOff : Icon::kMic) : off ? Icon::kSpeakerOff : Icon::kSpeaker, box.x + 32.0f, box.centerY(), 34.0f, color);
            ui.label(rangeName(range), box.x + 62.0f, box.centerY(), 25.0f, color, Align::kLeft, Face::kTitle);
            const char* what = panel_ == Panel::kMic ? (off ? "nobody hears you" : range == Talk::Range::kAll ? "all near you hear you" : "only your team") : off ? "hear no voices" : range == Talk::Range::kAll ? "hear everybody" : "hear your team";
            ui.label(what, box.right() - 14.0f, box.centerY(), 17.0f, colors::kSoft, Align::kRight);
        }
    }
    if (panel_ != Panel::kDance) {
        return;
    }
    const Rect a = tileOf(ui, 0);
    const Rect z = tileOf(ui, kDanceCount - 1);
    const Rect board{a.x - 14.0f, a.y - 66.0f, z.right() - a.x + 28.0f, z.bottom() - a.y + 80.0f};
    draw.panel(board, {Color{20, 30, 76, 215}, Color{8, 13, 38, 225}, colors::kLine.withAlpha(0.7f), 2.5f, 16.0f, 0.0f});
    ui.title("CHOOSE A DANCE", board.x + 22.0f, board.y + 35.0f, 30.0f, colors::kWhite, Align::kLeft);
    ui.label("Move to stop", board.x + 330.0f, board.y + 37.0f, 19.0f, colors::kSoft);
    for (std::size_t i = 0; i < kDanceCount; ++i) {
        const Dance& d = kDances[i];
        const Rect box = tileOf(ui, i);
        const bool now = dance_ == static_cast<int>(i);
        const bool held = controls_.held(static_cast<MatchButton>(static_cast<int>(MatchButton::kDance0) + static_cast<int>(i)));
        const auto tint = [](Vec3 c, float light, float alpha) {
            const auto part = [light](float v) { return static_cast<uint8_t>(std::clamp(v * light, 0.0f, 1.0f) * 255.0f); };
            return Color{part(c.x), part(c.y), part(c.z), static_cast<uint8_t>(alpha * 255.0f)};
        };
        const Color color = tint(d.color, 1.0f, 1.0f);
        draw.panel(box, {tint(d.color, held ? 0.60f : 0.36f, 0.95f), tint(d.color, 0.10f, 0.95f), color.withAlpha(now ? 1.0f : 0.55f), now ? 4.0f : 2.0f, 12.0f, 0.0f});
        draw.setLight(true);
        draw.glow({box.centerX() - 14.0f, box.y + 50.0f, 28.0f, 28.0f}, color.withAlpha(0.45f), 44.0f, 14.0f);
        draw.setLight(false);
        dancer(draw, dancePose(i, panelTime_), {box.centerX(), box.y + 114.0f}, 55.0f, colors::kWhite, tint(d.second, 0.85f, 1.0f));
        ui.label(d.name, box.centerX(), box.bottom() - 22.0f, 23.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    }
    const Rect last = tileOf(ui, 3);
    draw.icon(Icon::kClose, last.right() - 24.0f, last.y - 34.0f, 34.0f, colors::kWhite);
}

// ---------------------------------------------------------------- Writing a message

void Game::openChat() {
    openPopup(Popup::kChat);
    chatText_.clear();
    typing_ = &chatText_;
    typingMost_ = Talk::kLongest;
    signs_ = false;
    capitals_ = false;
}

void Game::drawChat(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float wide = std::min(1500.0f, ui.right() - ui.left());
    const float left = (ui.width() - wide) * 0.5f;
    const Rect box{left - 12.0f, 10.0f, wide + 24.0f, 458.0f};
    draw.panel(box, {Color{20, 32, 80, 225}, Color{9, 15, 44, 232}, colors::kLine.withAlpha(0.7f), 2.5f, 16.0f, 0.0f});
    const bool solo = match_.teamSize() < 2;
    chatAll_ = chatAll_ || solo;
    // To whom.
    for (int i = 0; i < 2; ++i) {
        const bool all = i == 0;
        const Rect r{left + 10.0f + 128.0f * static_cast<float>(i), 24.0f, 120.0f, 64.0f};
        const bool on = chatAll_ == all;
        const Color color = all ? kAllColor : kTeamColor;
        const bool useful = all || !solo;
        const Ui::Touch t = ui.touch(all ? "chat all" : "chat team", r);
        draw.panel(r, {on ? color : Color{24, 36, 84, 255}, on ? color.withAlpha(0.8f) : Color{14, 22, 58, 255}, color.withAlpha(useful ? 0.9f : 0.25f), 2.5f, 12.0f, 0.0f});
        ui.label(all ? "ALL" : "TEAM", r.centerX(), r.centerY(), 28.0f, on ? colors::kInk : color.withAlpha(useful ? 1.0f : 0.35f), Align::kCenter, Face::kTitle);
        if (t.clicked && useful) {
            chatAll_ = all;
        }
    }
    textField(ui, "message", chatAll_ ? "Message to all players" : "Message to your team", {left + 276.0f, 24.0f, wide - 276.0f - 84.0f, 64.0f}, &chatText_, Talk::kLongest, false);
    const Rect close{left + wide - 72.0f, 24.0f, 64.0f, 64.0f};
    bool leave = ui.touch("chat close", close).clicked;
    draw.icon(Icon::kClose, close.centerX(), close.centerY(), 40.0f, colors::kWhite);

    const float quickWide = std::min(420.0f, wide * 0.29f);
    const float peopleWide = std::min(330.0f, wide * 0.23f);
    const float logWide = wide - quickWide - peopleWide - 50.0f;
    // What was said.
    const Rect log{left + 10.0f, 102.0f, logWide, 354.0f};
    draw.panel(log, {Color{5, 9, 28, 170}, Color{5, 9, 28, 170}, {}, 0.0f, 10.0f, 0.0f});
    float y = log.bottom() - 24.0f;
    for (auto line = talk_.lines().rbegin(); line != talk_.lines().rend() && y > log.y + 14.0f; ++line, y -= 34.0f) {
        const Color color = line->slot < 0 ? colors::kSoft : line->all ? kAllColor : kTeamColor;
        const std::string who = line->slot < 0 ? "" : std::string(line->all ? "[All] " : "[Team] ") + line->name + ": ";
        const float whoWide = who.empty() ? 0.0f : font_.measure(Face::kBody, 21.0f, who) + 4.0f;
        ui.label(who, log.x + 14.0f, y, 21.0f, color);
        const float size = 21.0f * std::min(1.0f, (log.w - 28.0f - whoWide) / std::max(1.0f, font_.measure(Face::kBody, 21.0f, line->text)));
        ui.label(line->text, log.x + 14.0f + whoWide, y, size, line->slot < 0 ? colors::kSoft : colors::kWhite);
    }
    if (talk_.lines().empty()) {
        ui.label(talk_.possible() ? "No messages yet" : "Only bots play here. Nobody can read messages.", log.centerX(), log.centerY(), 22.0f, colors::kSoft, Align::kCenter);
    }
    // One touch and it is sent.
    const float quickLeft = log.right() + 15.0f;
    std::string send;
    for (std::size_t i = 0; i < std::size(kQuick); ++i) {
        const Rect r{quickLeft + (quickWide * 0.5f + 4.0f) * static_cast<float>(i % 2), 102.0f + 90.0f * static_cast<float>(i / 2), quickWide * 0.5f - 4.0f, 82.0f};
        const Ui::Touch t = ui.touch(std::string("quick ") + kQuick[i], r);
        draw.panel(r, {t.held ? rgb(0x4E9CFF) : Color{36, 52, 110, 255}, t.held ? rgb(0x2C6CD0) : Color{22, 33, 78, 255}, colors::kWhite.withAlpha(0.18f), 1.5f, 10.0f, 0.0f});
        const float size = 23.0f * std::min(1.0f, (r.w - 18.0f) / font_.measure(Face::kBody, 23.0f, kQuick[i]));
        ui.label(kQuick[i], r.centerX(), r.centerY(), size, colors::kWhite, Align::kCenter);
        if (t.clicked) {
            send = kQuick[i];
        }
    }
    // Who talked, and a way to have peace from them.
    const Rect people{quickLeft + quickWide + 15.0f, 102.0f, peopleWide, 354.0f};
    draw.panel(people, {Color{5, 9, 28, 170}, Color{5, 9, 28, 170}, {}, 0.0f, 10.0f, 0.0f});
    ui.label("PLAYERS WHO TALK", people.centerX(), people.y + 24.0f, 19.0f, colors::kSoft, Align::kCenter, Face::kTitle);
    float row = people.y + 44.0f;
    for (const int slot : talk_.talkers()) {
        const bool muted = talk_.muted(slot);
        const Rect r{people.x + 8.0f, row, people.w - 16.0f, 46.0f};
        const std::string name = talk_.nameOf(slot);
        const float room = r.w - 118.0f;
        ui.label(name, r.x + 8.0f, r.centerY(), 21.0f * std::min(1.0f, room / std::max(1.0f, font_.measure(Face::kBody, 21.0f, name))), muted ? colors::kSoft.withAlpha(0.6f) : talk_.friendly(slot) ? kTeamColor : colors::kWhite);
        const Rect b{r.right() - 100.0f, r.y + 3.0f, 100.0f, 40.0f};
        const Color color = muted ? rgb(0x2E9A5E) : rgb(0xB03A48);
        draw.panel(b, {color, color.withAlpha(0.85f), {}, 0.0f, 9.0f, 0.0f});
        ui.label(muted ? "UNMUTE" : "MUTE", b.centerX(), b.centerY(), 18.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        if (ui.touch("mute " + std::to_string(slot), b).clicked) {
            talk_.mute(slot, !muted);
        }
        row += 50.0f;
    }
    if (talk_.talkers().empty()) {
        ui.label("Nobody yet", people.centerX(), people.centerY(), 20.0f, colors::kSoft, Align::kCenter);
    }

    if (drawKeyboard(ui, "SEND", true)) {
        send = chatText_;
    }
    leave = leave || typing_ == nullptr;
    if (!send.empty()) {
        talk_.say(send, chatAll_);
        chatText_.clear();
        leave = true;
    }
    if (leave) {
        typing_ = nullptr;
        popup_ = Popup::kNone;
    }
}

}  // namespace totoyo
