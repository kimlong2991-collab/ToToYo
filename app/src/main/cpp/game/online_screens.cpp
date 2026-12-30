// Accounts, friends, events and top-ups, and a keyboard of the game's own.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "game/game.h"
#include "game/shine.h"

namespace totoyo {
namespace {

using namespace shine;

const Color kGemText = rgb(0xA8ECFF);
const Color kWarn = rgb(0xFF9A8A);

int64_t nowMillis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void backdrop(Ui& ui, float seconds, Color top, Color bottom) {
    UiRenderer& draw = ui.draw();
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {top, bottom});
    draw.setLight(true);
    for (int i = 0; i < 34; ++i) {
        const float x = std::fmod(props::chance(i * 3) * ui.width() + seconds * (3.0f + 8.0f * props::chance(i * 5)), ui.width());
        const float beat = 0.4f + 0.6f * std::fabs(std::sin(seconds * (0.6f + props::chance(i * 11)) + static_cast<float>(i)));
        sparkle(draw, x, props::chance(i * 7) * ui.height(), 3.0f + 7.0f * props::chance(i * 13), rgb(0x9CC8FF).withAlpha(0.4f * beat));
    }
    draw.setLight(false);
}

Color colorOf(const std::string& text, Color usual) {
    unsigned hex = 0;
    return text.size() == 7 && std::sscanf(text.c_str(), "#%6x", &hex) == 1 ? rgb(hex) : usual;
}

std::string price(const Json& pack) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.2f %s", pack["price"].real(), pack["currency"].text().c_str());
    return text;
}

}  // namespace

std::string Game::timeLeft(int64_t until) {
    if (until <= 0) {
        return "";
    }
    const int64_t minutes = std::max<int64_t>(0, (until - nowMillis()) / 60000);
    const auto part = [](int64_t n, const char* one, const char* many) { return std::to_string(n) + (n == 1 ? one : many); };
    return minutes >= 2880 ? part(minutes / 1440, " day left", " days left") : minutes >= 120 ? part(minutes / 60, " hour left", " hours left") : part(std::max<int64_t>(1, minutes), " minute left", " minutes left");
}

float Game::paragraph(Ui& ui, const std::string& text, float x, float y, float width, float size, Color color, Align align) {
    std::string line;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find(' ', at);
        end = end == std::string::npos ? text.size() : end;
        const std::string word = text.substr(at, end - at);
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && font_.measure(Face::kBody, size, longer) > width) {
            ui.label(line, x, y, size, color, align);
            y += size * 1.3f;
            line = word;
        } else {
            line = longer;
        }
        at = end + 1;
    }
    if (!line.empty()) {
        ui.label(line, x, y, size, color, align);
        y += size * 1.3f;
    }
    return y;
}

// ---------------------------------------------------------------- Writing

void Game::textField(Ui& ui, const char* name, const char* hint, Rect rect, std::string* text, std::size_t most, bool secret) {
    UiRenderer& draw = ui.draw();
    const bool on = typing_ == text;
    if (on) {
        draw.glow(rect, colors::kLine.withAlpha(0.35f), 14.0f, 8.0f);
    }
    draw.panel(rect, {Color{6, 12, 36, 235}, Color{12, 20, 54, 235}, on ? colors::kLine.withAlpha(1.0f) : colors::kSoft.withAlpha(0.45f), on ? 3.5f : 2.0f, 9.0f, 0.0f});
    const std::string shown = secret && !showPassword_ ? std::string(text->size(), '*') : *text;
    float size = 32.0f;
    const float room = rect.w - (secret ? 130.0f : 48.0f);
    if (shown.empty()) {
        ui.label(hint, rect.x + 22.0f, rect.centerY(), 26.0f, colors::kSoft.withAlpha(0.7f));
    } else {
        size *= std::min(1.0f, room / font_.measure(Face::kBody, size, shown));
        ui.label(shown, rect.x + 22.0f, rect.centerY(), size);
    }
    if (on && std::fmod(seconds_, 1.0f) < 0.6f) {
        const float x = rect.x + 26.0f + (shown.empty() ? -6.0f : font_.measure(Face::kBody, size, shown));
        draw.panel({x, rect.y + 14.0f, 3.0f, rect.h - 28.0f}, {colors::kGoldLight, colors::kGoldLight});
    }
    if (secret) {
        const Rect eye{rect.right() - 98.0f, rect.y + 8.0f, 90.0f, rect.h - 16.0f};
        ui.label(showPassword_ ? "HIDE" : "SHOW", eye.centerX(), eye.centerY(), 21.0f, colors::kSoft, Align::kCenter, Face::kTitle);
        if (ui.touch(std::string("show ") + name, eye).clicked) {
            showPassword_ = !showPassword_;
        }
    }
    if (ui.touch(std::string("write ") + name, rect).clicked) {
        typing_ = text;
        typingMost_ = most;
        signs_ = capitals_ = false;
    }
}

bool Game::drawKeyboard(Ui& ui, const char* last, bool words) {
    if (typing_ == nullptr) {
        return false;
    }
    UiRenderer& draw = ui.draw();
    constexpr const char* kLetters[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
    constexpr const char* kSigns[4] = {"1234567890", "@#$%&*()-_", "+=/:;!?'\"", ".,~^<>|"};
    const float wide = std::min(1500.0f, ui.right() - ui.left());
    const float from = (ui.width() - wide) * 0.5f;
    const Rect board{from - 12.0f, 474.0f, wide + 24.0f, 418.0f};
    draw.panel(board, {Color{16, 26, 66, 245}, Color{8, 13, 38, 250}, colors::kLine.withAlpha(0.5f), 2.0f, 14.0f, 0.0f});
    const float w = wide / 10.0f;
    constexpr float kHigh = 80.0f;
    const auto key = [&](const std::string& name, const std::string& label, Rect r, bool strong) {
        const Rect inside{r.x + 5.0f, r.y + 5.0f, r.w - 10.0f, r.h - 10.0f};
        const Ui::Touch t = ui.touch("key " + name, r);
        draw.panel(inside, {t.held ? rgb(0x4E9CFF) : strong ? rgb(0x2C4E9C) : rgb(0x2A3A6E), t.held ? rgb(0x2C6CD0) : strong ? rgb(0x1E3A7C) : rgb(0x1C2850), colors::kWhite.withAlpha(0.14f), 1.5f, 8.0f, 0.0f});
        ui.label(label, inside.centerX(), inside.centerY(), label.size() > 1 ? 24.0f : 35.0f, colors::kWhite, Align::kCenter, label.size() > 1 ? Face::kTitle : Face::kBody);
        return t.clicked;
    };
    for (int row = 0; row < 4; ++row) {
        const std::string_view keys = (signs_ ? kSigns : kLetters)[row];
        const float x = from + (wide - w * static_cast<float>(keys.size())) * 0.5f;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            char c = keys[i];
            if (capitals_ && c >= 'a' && c <= 'z') {
                c = static_cast<char>(c - 32);
            }
            if (key(std::string(1, keys[i]) + std::to_string(row), std::string(1, c), {x + w * static_cast<float>(i), 482.0f + kHigh * static_cast<float>(row), w, kHigh}, false) && typing_->size() < typingMost_) {
                *typing_ += c;
                capitals_ = false;
            }
        }
    }
    const float y = 482.0f + kHigh * 3.0f;
    if (key("shift", capitals_ ? "abc" : "ABC", {from, y, w * 1.5f, kHigh}, true)) {
        capitals_ = !capitals_;
    }
    if (key("delete", "DEL", {from + w * 8.5f, y, w * 1.5f, kHigh}, true) && !typing_->empty()) {
        typing_->pop_back();
    }
    const float low = y + kHigh;
    if (key("signs", signs_ ? "ABC" : "#+=", {from, low, w * 1.5f, kHigh}, true)) {
        signs_ = !signs_;
    }
    if (words) {
        // Messages have more than one word.
        if (key("space", "SPACE", {from + w * 1.5f, low, w * 3.0f, kHigh}, false) && !typing_->empty() && typing_->size() < typingMost_) {
            *typing_ += ' ';
        }
    } else if (key("under", "_", {from + w * 1.5f, low, w, kHigh}, false) && typing_->size() < typingMost_) {
        *typing_ += '_';
    }
    if (!words && key("clear", "CLEAR", {from + w * 2.5f, low, w * 2.0f, kHigh}, true)) {
        typing_->clear();
    }
    const bool hide = key("hide", "CLOSE KEYBOARD", {from + w * 4.5f, low, w * 2.75f, kHigh}, true);
    const Rect go{from + w * 7.25f + 5.0f, low + 5.0f, w * 2.75f - 10.0f, kHigh - 10.0f};
    const bool done = ui.touch("key done", go).clicked;
    draw.panel(go, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 8.0f, 0.0f});
    ui.label(last, go.centerX(), go.centerY(), 27.0f, colors::kInk, Align::kCenter, Face::kTitle);
    // The first one asked gets a touch: a miss between two keys does nothing.
    ui.touch("keyboard", board);
    if (hide) {
        typing_ = nullptr;
    }
    return done;
}

// ---------------------------------------------------------------- Account

void Game::openAccount() {
    accountPage_ = account() ? 2 : 1;
    accountNote_.clear();
    typedPassword_.clear();
    typedAgain_.clear();
    typing_ = nullptr;
    openPopup(Popup::kAccount);
}

void Game::drawAccount(Ui& ui) {
    UiRenderer& draw = ui.draw();
    backdrop(ui, seconds_, rgb(0x0A1238), rgb(0x1A3470));
    const float middle = ui.width() * 0.5f;
    if (ui.iconButton("account close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        typing_ = nullptr;
        popup_ = Popup::kNone;
        return;
    }
    drawCrowd(ui, ui.right() - 24.0f, 58.0f, 22.0f);

    if (account()) {
        ui.title("MY ACCOUNT", ui.left() + 100.0f, 58.0f, 54.0f, colors::kWhite, Align::kLeft);
        const Rect card{middle - 460.0f, 116.0f, 920.0f, 132.0f};
        ui.glass(card, 0.0f, colors::kLine.withAlpha(0.6f));
        ui.label(online_.name(), card.x + 34.0f, card.y + 46.0f, 42.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        ui.label("Player ID  " + std::to_string(online_.id()), card.x + 34.0f, card.y + 96.0f, 30.0f, colors::kGoldLight);
        if (ui.button("account logout", "LOG OUT", {card.right() - 250.0f, card.y + 30.0f, 220.0f, 72.0f}, colors::kRed, 30.0f)) {
            online_.logout();
            useGuest();
            popup_ = Popup::kNone;
            go(Screen::kTitle);
            return;
        }
        ui.label("Change password", card.x, 284.0f, 27.0f, colors::kSoft);
        textField(ui, "old password", "Password now", {card.x, 306.0f, 450.0f, 70.0f}, &typedPassword_, 64, true);
        textField(ui, "new password", "New password (8 or more)", {card.x + 470.0f, 306.0f, 450.0f, 70.0f}, &typedAgain_, 64, true);
        ui.label(accountNote_, middle, 410.0f, 26.0f, accountGood_ ? colors::kGreen : kWarn, Align::kCenter);
        const bool change = drawKeyboard(ui, "CHANGE");
        if (typing_ == nullptr) {
            if ((ui.button("account change", "CHANGE PASSWORD", {card.x, 446.0f, 450.0f, 80.0f}, colors::kGold, 30.0f)) && canAsk()) {
                online_.send(Json::object().set("t", "password").set("pass", typedPassword_).set("next", typedAgain_));
            }
            const bool sure = sure_ == "delete account";
            if (ui.button("account delete", sure ? "SURE? EVERYTHING IS LOST" : "DELETE ACCOUNT", {card.x + 470.0f, 446.0f, 450.0f, 80.0f}, colors::kRed, 28.0f) && canAsk()) {
                if (typedPassword_.empty()) {
                    accountNote_ = "Write your password first.";
                    accountGood_ = false;
                } else if (sure) {
                    online_.send(Json::object().set("t", "delete").set("pass", typedPassword_));
                } else {
                    sure_ = "delete account";
                    sureLeft_ = 4.0f;
                }
            }
            ui.label("Never tell anybody your password. An admin never asks for it.", middle, 580.0f, 25.0f, colors::kSoft, Align::kCenter);
        } else if (change && canAsk()) {
            online_.send(Json::object().set("t", "password").set("pass", typedPassword_).set("next", typedAgain_));
        }
        return;
    }

    const bool fresh = accountPage_ == 1;
    ui.title(fresh ? "CREATE ACCOUNT" : "LOG IN", ui.left() + 100.0f, 58.0f, 54.0f, colors::kWhite, Align::kLeft);
    const int page = ui.choices("account page", {"New player", "I have an account"}, fresh ? 0 : 1, {middle - 330.0f, 112.0f, 660.0f, 62.0f});
    if (page != (fresh ? 0 : 1)) {
        accountPage_ = page == 0 ? 1 : 0;
        accountNote_.clear();
        typing_ = nullptr;
        return;
    }
    const float x = middle - 460.0f;
    const Rect name{x, 194.0f, 920.0f, 68.0f};
    textField(ui, "name", fresh ? "Name: 3 to 16 letters, numbers or _" : "Name or player ID", name, &typedName_, 16, false);
    bool good = !typedName_.empty();
    if (fresh) {
        // The server is asked while the player writes.
        if (typedName_ != online_.checkedName() && typedName_.size() >= 3 && online_.connected()) {
            online_.checkName(typedName_);
        }
        const bool answered = typedName_ == online_.checkedName() && !online_.nameAnswer().empty();
        good = answered && online_.nameIsFree();
        const char* text = typedName_.empty() ? "" : typedName_.size() < 3 ? "At least 3 letters" : answered ? online_.nameAnswer().c_str() : "Checking...";
        ui.label(text, name.right() - 24.0f, name.centerY(), 25.0f, good ? colors::kGreen : answered || typedName_.size() < 3 ? kWarn : colors::kSoft, Align::kRight);
        if (good) {
            draw.icon(Icon::kCheck, name.right() - 40.0f - font_.measure(Face::kBody, 25.0f, text), name.centerY(), 28.0f, colors::kGreen);
        }
    }
    textField(ui, "password", fresh ? "Password: 8 signs or more" : "Password", {x, 276.0f, fresh ? 450.0f : 920.0f, 68.0f}, &typedPassword_, 64, true);
    if (fresh) {
        textField(ui, "again", "Password again", {x + 470.0f, 276.0f, 450.0f, 68.0f}, &typedAgain_, 64, true);
    }
    const bool lined = online_.connected();
    const std::string note = !lined ? "No connection to the server. Check your internet." : online_.waiting() ? "One moment..." : accountNote_;
    ui.label(note, middle, 366.0f, 25.0f, online_.waiting() && lined ? colors::kSoft : kWarn, Align::kCenter);
    const bool pressed = drawKeyboard(ui, fresh ? "CREATE" : "LOG IN");
    const bool button = ui.button("account go", fresh ? "CREATE ACCOUNT" : "LOG IN", {x, 390.0f, 600.0f, 74.0f}, good ? colors::kGold : colors::kSoft, 34.0f);
    if ((pressed || button) && lined && !online_.waiting()) {
        accountGood_ = false;
        if (fresh && !good) {
            accountNote_ = "Choose another name.";
        } else if (fresh && typedPassword_.size() < 8) {
            accountNote_ = "The password needs at least 8 signs.";
        } else if (fresh && typedPassword_ != typedAgain_) {
            accountNote_ = "The two passwords are not the same.";
        } else if (!good || typedPassword_.empty()) {
            accountNote_ = "Write your name and password.";
        } else {
            accountNote_.clear();
            online_.login(typedName_, typedPassword_, fresh);
        }
    }
    if (ui.button("account guest", "PLAY AS GUEST", {x + 620.0f, 390.0f, 300.0f, 74.0f}, colors::kLine.withAlpha(0.8f), 27.0f)) {
        typing_ = nullptr;
        popup_ = Popup::kNone;
        go(Screen::kLobby);
    }
    if (typing_ == nullptr) {
        paragraph(ui, fresh ? "With an account you have friends, diamonds, events and your rank on every phone. A new account starts with its own coins and diamonds. What a guest has stays on this phone." : "Forgot your password? Ask the team of the game and tell them your player ID.", middle, 520.0f, 860.0f, 27.0f, colors::kSoft, Align::kCenter);
    }
}

// ---------------------------------------------------------------- Friends

bool Game::sureButton(Ui& ui, const std::string& name, const char* text, Rect rect, float size) {
    const bool sure = sure_ == name;
    if (!ui.button(name, sure ? "SURE?" : text, rect, sure ? colors::kRed : colors::kSoft.withAlpha(0.75f), size)) {
        return false;
    }
    if (sure) {
        sure_.clear();
        return canAsk();
    }
    sure_ = name;
    sureLeft_ = 3.0f;
    return false;
}

void Game::personRow(Ui& ui, const Online::Person& p, Rect r, const std::string& note) {
    UiRenderer& draw = ui.draw();
    const Color light = p.on == 2 ? colors::kGoldLight : p.on == 1 ? colors::kGreen : rgb(0x6A7698);
    draw.panel(r, {Color{34, 50, 104, 215}, Color{16, 26, 64, 215}, light.withAlpha(p.on > 0 ? 0.55f : 0.2f), 2.0f, 9.0f, 0.0f});
    drawBadgePicture(ui, rankOf(levelFor(p.points)), r.x + 50.0f, r.centerY(), 72.0f, 72.0f, p.on > 0 ? 1.0f : 0.5f);
    ui.label(p.name, r.x + 100.0f, r.y + 28.0f, 29.0f, p.on > 0 ? colors::kWhite : colors::kSoft, Align::kLeft, Face::kTitle);
    draw.panel({r.x + 101.0f, r.y + 53.0f, 14.0f, 14.0f}, {light, light, {}, 0.0f, 7.0f, 0.0f});
    const std::string text = note + "    " + rankName(levelFor(p.points)) + "    ID " + std::to_string(p.id);
    const float room = r.w - 124.0f - 440.0f;
    ui.label(text, r.x + 124.0f, r.y + 60.0f, 21.0f * std::min(1.0f, room / std::max(1.0f, font_.measure(Face::kBody, 21.0f, text))), colors::kSoft);
}

// Everybody who was in the last match with other people: friends of the team first.
void Game::drawLastMatch(Ui& ui, Rect area) {
    UiRenderer& draw = ui.draw();
    const Online::LastMatch& last = online_.lastMatch();
    if (last.at <= 0) {
        ui.glass(area, 0.0f, colors::kLine.withAlpha(0.3f));
        ui.label("No match with other players yet.", area.centerX(), area.centerY() - 24.0f, 32.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label("After a match you find everybody here.", area.centerX(), area.centerY() + 20.0f, 26.0f, colors::kSoft, Align::kCenter);
        return;
    }
    std::string map = last.map;
    for (const MapPlan& plan : content_.maps()) {
        map = plan.id == last.map ? plan.name : map;
    }
    const Rect top{area.x, area.y, area.w, 84.0f};
    ui.glass(top, 0.0f, (last.rank == 1 ? colors::kGold : colors::kLine).withAlpha(0.7f));
    ui.title("#" + std::to_string(last.rank), top.x + 66.0f, top.centerY(), 50.0f, last.rank == 1 ? colors::kGold : colors::kWhite);
    ui.label(map, top.x + 136.0f, top.y + 28.0f, 28.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    const int64_t minutes = std::max<int64_t>(1, (nowMillis() - last.at) / 60000);
    ui.label("of " + std::to_string(last.teams) + " teams    " + std::to_string(last.kills) + (last.kills == 1 ? " kill    " : " kills    ") +
                 (minutes < 60 ? std::to_string(minutes) + " min ago" : minutes < 2880 ? std::to_string(minutes / 60) + " h ago" : std::to_string(minutes / 1440) + " days ago"),
             top.x + 136.0f, top.y + 60.0f, 21.0f, colors::kSoft);
    const Rect list{area.x, top.bottom() + 12.0f, area.w, area.bottom() - top.bottom() - 12.0f};
    if (last.people.empty()) {
        ui.label("Only bots were with you in this match.", list.centerX(), list.y + 90.0f, 26.0f, colors::kSoft, Align::kCenter);
        return;
    }
    constexpr float kRow = 92.0f;
    friendScroll_ = scroll(ui, list, friendScroll_, kRow * static_cast<float>(last.people.size()));
    const auto isIn = [](const std::vector<Online::Person>& all, int id) { return std::any_of(all.begin(), all.end(), [id](const Online::Person& p) { return p.id == id; }); };
    draw.clip(list);
    for (std::size_t i = 0; i < last.people.size(); ++i) {
        const Online::Person& p = last.people[i];
        const Rect r{list.x, list.y + kRow * static_cast<float>(i) - friendScroll_, list.w, kRow - 10.0f};
        if (r.bottom() < list.y || r.y > list.bottom()) {
            continue;
        }
        personRow(ui, p, r, std::string(p.mate ? "Your team" : "Enemy") + "    " + std::to_string(p.kills) + (p.kills == 1 ? " kill" : " kills"));
        if (typing_ != nullptr || r.y < list.y - 40.0f || r.bottom() > list.bottom() + 40.0f) {
            continue;
        }
        const std::string id = std::to_string(p.id);
        const Rect right{r.right() - 158.0f, r.y + 11.0f, 146.0f, 60.0f};
        const Rect left{r.right() - 312.0f, r.y + 11.0f, 146.0f, 60.0f};
        if (isIn(online_.blocked(), p.id)) {
            if (ui.button("last unblock " + id, "UNBLOCK", right, colors::kLine.withAlpha(0.9f), 22.0f) && canAsk()) {
                online_.ask("unblock", "id", p.id);
            }
            continue;
        }
        if (isIn(online_.friends(), p.id)) {
            ui.label("Friend", left.centerX(), left.centerY(), 24.0f, colors::kGreen, Align::kCenter, Face::kTitle);
        } else if (isIn(online_.asked(), p.id)) {
            ui.label("Asked", left.centerX(), left.centerY(), 24.0f, colors::kSoft, Align::kCenter, Face::kTitle);
        } else if (ui.button("last add " + id, "ADD", left, colors::kGold, 26.0f) && canAsk()) {
            online_.ask("add", "who", id);
        }
        if (sureButton(ui, "last block " + id, "BLOCK", right, 23.0f)) {
            online_.ask("block", "id", p.id);
        }
    }
    draw.unclip();
}

void Game::drawBlocked(Ui& ui, Rect area) {
    UiRenderer& draw = ui.draw();
    const auto& all = online_.blocked();
    if (all.empty()) {
        ui.glass(area, 0.0f, colors::kLine.withAlpha(0.3f));
        ui.label("Nobody is blocked.", area.centerX(), area.centerY() - 24.0f, 32.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label("Blocked players cannot write, speak to you or ask to be friends.", area.centerX(), area.centerY() + 20.0f, 25.0f, colors::kSoft, Align::kCenter);
        return;
    }
    constexpr float kRow = 92.0f;
    friendScroll_ = scroll(ui, area, friendScroll_, kRow * static_cast<float>(all.size()));
    draw.clip(area);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Rect r{area.x, area.y + kRow * static_cast<float>(i) - friendScroll_, area.w, kRow - 10.0f};
        if (r.bottom() < area.y || r.y > area.bottom()) {
            continue;
        }
        personRow(ui, all[i], r, "Blocked");
        if (typing_ == nullptr && r.y >= area.y - 40.0f && r.bottom() <= area.bottom() + 40.0f &&
            ui.button("unblock " + std::to_string(all[i].id), "UNBLOCK", {r.right() - 190.0f, r.y + 11.0f, 178.0f, 60.0f}, colors::kLine.withAlpha(0.9f), 24.0f) && canAsk()) {
            online_.ask("unblock", "id", all[i].id);
        }
    }
    draw.unclip();
}

void Game::drawFriends(Ui& ui) {
    UiRenderer& draw = ui.draw();
    backdrop(ui, seconds_, rgb(0x0A1238), rgb(0x143A66));
    if (ui.iconButton("friends close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        typing_ = nullptr;
        popup_ = Popup::kNone;
        return;
    }
    ui.title("FRIENDS", ui.left() + 100.0f, 58.0f, 54.0f, colors::kWhite, Align::kLeft);
    ui.label(std::to_string(online_.friends().size()) + " / " + std::to_string(online_.mostFriends()), ui.left() + 360.0f, 60.0f, 30.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    ui.label(std::to_string(online_.friendsOnline()) + " online", ui.left() + 520.0f, 60.0f, 27.0f, colors::kGreen);
    drawCrowd(ui, ui.right() - 24.0f, 58.0f, 22.0f);

    const float sideWidth = 500.0f;
    const float listWidth = ui.right() - ui.left() - sideWidth - 20.0f;
    const int page = ui.choices("friend page", {"Friends", "Last match", "Blocked"}, friendPage_, {ui.left(), 108.0f, listWidth, 58.0f});
    if (page != friendPage_) {
        friendPage_ = page;
        friendScroll_ = 0.0f;
    }
    const Rect area{ui.left(), 180.0f, listWidth, 700.0f};
    static const std::vector<Online::Person> kNobody;
    const auto& all = friendPage_ == 0 ? online_.friends() : kNobody;
    constexpr float kRow = 92.0f;
    if (friendPage_ == 1) {
        drawLastMatch(ui, area);
    } else if (friendPage_ == 2) {
        drawBlocked(ui, area);
    } else {
        friendScroll_ = scroll(ui, area, friendScroll_, kRow * static_cast<float>(all.size()));
    }
    if (friendPage_ == 0 && all.empty()) {
        ui.glass(area, 0.0f, colors::kLine.withAlpha(0.3f));
        ui.label("No friends yet.", area.centerX(), area.centerY() - 24.0f, 32.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label("Add them by name or player ID.", area.centerX(), area.centerY() + 20.0f, 26.0f, colors::kSoft, Align::kCenter);
    }
    const auto state = [](const Online::Person& p) -> std::string {
        if (p.on > 0) {
            return p.on == 2 ? "In a match" : "Online";
        }
        const int64_t minutes = std::max<int64_t>(1, (nowMillis() - p.seen) / 60000);
        return minutes < 60 ? std::to_string(minutes) + " min ago" : minutes < 2880 ? std::to_string(minutes / 60) + " h ago" : std::to_string(minutes / 1440) + " days ago";
    };
    draw.clip(area);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Online::Person& p = all[i];
        const Rect r{area.x, area.y + kRow * static_cast<float>(i) - friendScroll_, area.w, kRow - 10.0f};
        if (r.bottom() < area.y || r.y > area.bottom()) {
            continue;
        }
        personRow(ui, p, r, state(p));
        if (r.y < area.y - 40.0f || r.bottom() > area.bottom() + 40.0f || typing_ != nullptr) {
            continue;
        }
        const std::string id = std::to_string(p.id);
        if (p.on > 0 && ui.button("invite " + id, "INVITE", {r.right() - 438.0f, r.y + 11.0f, 138.0f, 60.0f}, colors::kGold, 24.0f) && canAsk()) {
            online_.ask("invite", "id", p.id);
        }
        if (sureButton(ui, "remove " + id, "DELETE", {r.right() - 292.0f, r.y + 11.0f, 136.0f, 60.0f}, 22.0f)) {
            online_.ask("remove", "id", p.id);
        }
        if (sureButton(ui, "block " + id, "BLOCK", {r.right() - 148.0f, r.y + 11.0f, 136.0f, 60.0f}, 22.0f)) {
            online_.ask("block", "id", p.id);
        }
    }
    draw.unclip();

    const float x = ui.right() - sideWidth;
    const Rect mine{x, 112.0f, sideWidth, 92.0f};
    ui.glass(mine, 0.0f, colors::kGold.withAlpha(0.6f));
    ui.label(online_.name(), mine.x + 22.0f, mine.y + 32.0f, 30.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    ui.label("Your player ID: " + std::to_string(online_.id()), mine.x + 22.0f, mine.y + 66.0f, 25.0f, colors::kGoldLight);
    textField(ui, "friend", "Name or player ID", {x, 222.0f, sideWidth - 150.0f, 70.0f}, &typedFriend_, 16, false);
    const bool add = ui.button("friend add", "ADD", {x + sideWidth - 136.0f, 222.0f, 130.0f, 70.0f}, colors::kGold, 30.0f);
    float y = 326.0f;
    if (!online_.asks().empty()) {
        ui.label("Want to be your friend", x, y, 25.0f, colors::kSoft);
        y += 24.0f;
        for (std::size_t i = 0; i < std::min<std::size_t>(online_.asks().size(), 5) && (typing_ == nullptr || i < 1); ++i) {
            const Online::Person& p = online_.asks()[i];
            const Rect r{x, y, sideWidth, 72.0f};
            ui.glass(r, 0.0f, colors::kGreen.withAlpha(0.5f));
            ui.label(p.name, r.x + 20.0f, r.centerY(), 28.0f, colors::kWhite, Align::kLeft, Face::kTitle);
            if (ui.button("yes " + std::to_string(p.id), "YES", {r.right() - 206.0f, r.y + 8.0f, 96.0f, 56.0f}, colors::kGreen, 25.0f) && canAsk()) {
                online_.ask("accept", "id", p.id);
            }
            if (ui.button("no " + std::to_string(p.id), "NO", {r.right() - 104.0f, r.y + 8.0f, 92.0f, 56.0f}, colors::kRed, 25.0f) && canAsk()) {
                online_.ask("decline", "id", p.id);
            }
            y += 82.0f;
        }
    }
    if (typing_ == nullptr && !online_.asked().empty() && y < 760.0f) {
        ui.label("Waiting for an answer", x, y + 14.0f, 25.0f, colors::kSoft);
        std::string names;
        for (const Online::Person& p : online_.asked()) {
            names += (names.empty() ? "" : ", ") + p.name;
        }
        y = paragraph(ui, names.substr(0, 90), x, y + 48.0f, sideWidth, 25.0f, colors::kWhite, Align::kLeft) + 14.0f;
    }
    // The server knows who fits: friends of friends, and people with a rank close by.
    suggestIn_ -= stepSeconds_;
    if (suggestIn_ <= 0.0f && online_.loggedIn()) {
        suggestIn_ = 45.0f;
        online_.ask("suggest");
    }
    if (typing_ == nullptr && y < 640.0f) {
        ui.label("Players you may know", x, y + 16.0f, 25.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
        const Rect again{ui.right() - 150.0f, y - 6.0f, 144.0f, 42.0f};
        if (ui.button("suggest again", "REFRESH", again, colors::kLine.withAlpha(0.9f), 20.0f) && suggestIn_ < 43.5f && canAsk()) {
            suggestIn_ = 0.0f;
        }
        y += 46.0f;
        int shown = 0;
        for (const Online::Person& p : online_.suggested()) {
            const bool known = std::any_of(online_.friends().begin(), online_.friends().end(), [&](const Online::Person& f) { return f.id == p.id; });
            const bool asked = std::any_of(online_.asked().begin(), online_.asked().end(), [&](const Online::Person& f) { return f.id == p.id; });
            if (known || asked || y + 70.0f > 884.0f) {
                continue;
            }
            const Rect r{x, y, sideWidth, 70.0f};
            const Color light = p.on > 0 ? colors::kGreen : rgb(0x6A7698);
            ui.glass(r, 0.0f, light.withAlpha(0.45f));
            drawBadgePicture(ui, rankOf(levelFor(p.points)), r.x + 40.0f, r.centerY(), 56.0f, 56.0f, 1.0f);
            ui.label(p.name, r.x + 78.0f, r.y + 24.0f, 25.0f, colors::kWhite, Align::kLeft, Face::kTitle);
            draw.panel({r.x + 78.0f, r.y + 43.0f, 12.0f, 12.0f}, {light, light, {}, 0.0f, 6.0f, 0.0f});
            const std::string what = p.common > 0 ? std::to_string(p.common) + (p.common == 1 ? " common friend" : " common friends") : rankName(levelFor(p.points));
            ui.label(what, r.x + 97.0f, r.y + 49.0f, 19.0f, colors::kSoft);
            if (ui.button("suggest " + std::to_string(p.id), "ADD", {r.right() - 122.0f, r.y + 9.0f, 110.0f, 52.0f}, colors::kGold, 24.0f) && canAsk()) {
                online_.ask("add", "who", std::to_string(p.id));
            }
            y += 78.0f;
            ++shown;
        }
        if (shown == 0) {
            ui.label("Nobody right now. Look again later.", x, y + 24.0f, 22.0f, colors::kSoft);
        }
    }
    if ((drawKeyboard(ui, "ADD") || add) && typedFriend_.size() >= 3 && canAsk()) {
        online_.ask("add", "who", typedFriend_);
        typedFriend_.clear();
        typing_ = nullptr;
    }
}

void Game::drawInvitation(Ui& ui) {
    if (inviteLeft_ <= 0.0f || screen_ != Screen::kLobby) {
        return;
    }
    const Rect box = inviteBox(ui);
    ui.draw().glow(box, colors::kGold.withAlpha(0.4f), 30.0f, 12.0f);
    ui.draw().panel(box, {Color{36, 56, 124, 250}, Color{14, 24, 64, 250}, colors::kGold, 3.0f, 12.0f, 0.0f});
    ui.label(inviter_ + " invites you", box.x + 28.0f, box.y + 44.0f, 32.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    ui.label("Join the party?  " + std::to_string(static_cast<int>(inviteLeft_)) + " s", box.x + 28.0f, box.y + 88.0f, 25.0f, colors::kSoft);
    if (ui.button("invite join", "JOIN", inviteButton(box, true), colors::kGreen, 30.0f)) {
        inviteLeft_ = 0.0f;
        online_.ask("join", "id", invitedBy_);
    }
    if (ui.button("invite no", "NO", inviteButton(box, false), colors::kRed, 30.0f)) {
        inviteLeft_ = 0.0f;
    }
}

// ---------------------------------------------------------------- Events

void Game::drawEvents(Ui& ui) {
    UiRenderer& draw = ui.draw();
    backdrop(ui, seconds_, rgb(0x1A0E3C), rgb(0x4A1E5C));
    if (ui.iconButton("events close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        popup_ = Popup::kNone;
        return;
    }
    ui.title("EVENTS", ui.left() + 100.0f, 58.0f, 54.0f, colors::kGoldLight, Align::kLeft);
    if (!online_.cfg()["motd"].text().empty()) {
        ui.label(online_.cfg()["motd"].text(), ui.right() - 10.0f, 58.0f, 26.0f, colors::kWhite, Align::kRight);
    }
    const std::vector<Json>& all = online_.cfg()["events"].list();
    const Rect area{ui.left(), 112.0f, ui.right() - ui.left(), 768.0f};
    if (all.empty()) {
        ui.label("No events right now. Come back soon!", area.centerX(), area.centerY(), 34.0f, colors::kSoft, Align::kCenter);
        return;
    }
    constexpr float kHigh = 176.0f;
    eventScroll_ = scroll(ui, area, eventScroll_, kHigh * static_cast<float>(all.size()));
    draw.clip(area);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Json& e = all[i];
        const Rect r{area.x, area.y + kHigh * static_cast<float>(i) - eventScroll_, area.w, kHigh - 16.0f};
        if (r.bottom() < area.y || r.y > area.bottom()) {
            continue;
        }
        const Color light = colorOf(e["color"].text(), rgb(0xE8A030));
        const std::string& kind = e["kind"].text();
        draw.panel(r, {mix(light, rgb(0x120A34), 0.55f), mix(light, rgb(0x120A34), 0.85f), mix(light, colors::kWhite, 0.3f), 2.5f, 12.0f, 0.0f});
        rays(draw, r.x + 90.0f, r.centerY(), 10.0f, 150.0f, 12, seconds_ * 0.2f, light.withAlpha(0.5f));
        if (kind == "gift" || kind == "bonus") {
            gem(draw, r.x + 90.0f, r.centerY(), 84.0f);
        } else {
            if (kind == "coins") {
                shine::coin(draw, r.x + 90.0f, r.centerY(), 90.0f);
            } else {
            draw.icon(kind == "sale" ? Icon::kCart : kind == "points" ? Icon::kStar : Icon::kHorn, r.x + 90.0f, r.centerY(), 84.0f, colors::kGoldLight);
            }
        }
        ui.title(e["title"].text(), r.x + 186.0f, r.y + 44.0f, 40.0f, colors::kWhite, Align::kLeft);
        ui.label(e["text"].text(), r.x + 186.0f, r.y + 88.0f, 26.0f, colors::kSoft);
        const int value = e["value"].number();
        const std::string what = kind == "sale" ? "-" + std::to_string(value) + "% in the shop" : kind == "points" ? "Rank points x " + std::to_string(value / 100) + "." + std::to_string(value % 100 / 10) : kind == "coins" ? "Match coins x " + std::to_string(value / 100) + "." + std::to_string(value % 100 / 10) : kind == "bonus" ? "+" + std::to_string(value) + "% diamonds with top-ups" : kind == "gift" ? "+" + std::to_string(e["coins"].number()) + " coins, +" + std::to_string(e["diamonds"].number()) + " diamonds" : "";
        ui.label(what, r.x + 186.0f, r.y + 126.0f, 27.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
        ui.label(timeLeft(e["until"].large()), r.right() - 26.0f, r.y + 34.0f, 23.0f, colors::kWhite, Align::kRight);
        const Rect button{r.right() - 260.0f, r.y + 66.0f, 234.0f, 72.0f};
        if (kind == "gift") {
            const auto& claimed = online_.me()["claimed"].list();
            const bool have = std::any_of(claimed.begin(), claimed.end(), [&](const Json& c) { return c.text() == e["id"].text(); });
            if (have) {
                ui.label("You have it", button.right() - 10.0f, button.centerY(), 27.0f, colors::kGreen, Align::kRight, Face::kTitle);
            } else if (ui.button("claim " + e["id"].text(), "GET IT", button, colors::kGold, 32.0f) && canAsk()) {
                online_.ask("claim", "event", e["id"].text());
            }
        } else if ((kind == "sale" || kind == "bonus") && ui.button("event shop " + e["id"].text(), "TO THE SHOP", button, colors::kGold, 26.0f)) {
            topUp_ = kind == "bonus";
            openPopup(Popup::kShop);
        }
    }
    draw.unclip();
}

// ---------------------------------------------------------------- Diamonds for money

void Game::drawTopUp(Ui& ui, Rect area) {
    UiRenderer& draw = ui.draw();
    const auto message = [&](const char* text) { ui.label(text, area.centerX(), area.centerY(), 30.0f, colors::kSoft, Align::kCenter); };
    if (!account()) {
        message("Log in with an account to top up diamonds.");
        if (online_.exists() && ui.button("topup login", "LOG IN", {area.centerX() - 160.0f, area.centerY() + 40.0f, 320.0f, 80.0f}, colors::kGold, 34.0f)) {
            openAccount();
        }
        return;
    }
    const Json* open = nullptr;
    for (const Json& o : online_.orders()) {
        open = o["code"].text() == orderCode_ ? &o : open;
    }
    if (open != nullptr) {
        // One order: how to pay it.
        const Json& o = *open;
        const std::string& state = o["state"].text();
        ui.glass(area, 0.0f, rgb(0x58BCFF).withAlpha(0.6f));
        if (gpu_->payment.texture() == 0) {
            gpu_->payment.show({"pictures/payment.png"}, [this](const std::string& name) { return content_.load(name); });
        }
        const bool code = gpu_->payment.ready() && state == "waiting";
        const float width = code ? area.w - 440.0f : area.w;
        const float x = area.x + width * 0.5f;
        ui.label("Your order", x, area.y + 50.0f, 27.0f, colors::kSoft, Align::kCenter);
        ui.title(o["code"].text(), x, area.y + 108.0f, 68.0f, colors::kGoldLight);
        gem(draw, x - 170.0f, area.y + 188.0f, 48.0f);
        ui.label(std::to_string(o["diamonds"].number()), x - 134.0f, area.y + 188.0f, 38.0f, kGemText, Align::kLeft, Face::kTitle);
        ui.label(price(o), x + 60.0f, area.y + 188.0f, 38.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        if (state == "waiting") {
            const float y = paragraph(ui, online_.cfg()["pay"].text(), x, area.y + 264.0f, width - 80.0f, 28.0f, colors::kWhite, Align::kCenter);
            paragraph(ui, "The diamonds come as soon as the team has seen your money. You can close this and play.", x, y + 24.0f, width - 80.0f, 25.0f, colors::kSoft, Align::kCenter);
        } else {
            ui.title(state == "paid" ? "PAID. THANK YOU!" : state == "refused" ? "REFUSED" : "CANCELLED", x, area.y + 310.0f, 52.0f, state == "paid" ? colors::kGreen : kWarn);
        }
        if (code) {
            const Rect picture{area.right() - 430.0f, area.y + 40.0f, 400.0f, 400.0f};
            draw.panel(picture.grown(10.0f), {colors::kWhite, colors::kWhite, {}, 0.0f, 10.0f, 0.0f});
            gpu_->payment.drawIn(draw, picture);
        }
        const float low = area.bottom() - 110.0f;
        if (ui.button("order back", "BACK", {x - 330.0f, low, 310.0f, 82.0f}, colors::kLine.withAlpha(1.0f), 32.0f)) {
            orderCode_.clear();
        }
        if (state == "waiting") {
            const bool sure = sure_ == "cancel order";
            if (ui.button("order cancel", sure ? "SURE?" : "CANCEL ORDER", {x + 20.0f, low, 310.0f, 82.0f}, colors::kRed, 29.0f)) {
                if (sure && canAsk()) {
                    online_.ask("cancel", "code", orderCode_);
                    orderCode_.clear();
                }
                sure_ = sure ? "" : "cancel order";
                sureLeft_ = 3.0f;
            }
        }
        return;
    }
    const std::vector<Json>& packs = online_.cfg()["packs"].list();
    if (packs.empty()) {
        message("Top-ups are closed right now.");
        return;
    }
    const int waiting = static_cast<int>(std::count_if(online_.orders().begin(), online_.orders().end(), [](const Json& o) { return o["state"].text() == "waiting"; }));
    // From cheap to large.
    const int columns = packs.size() <= 6 ? 3 : std::max(3, static_cast<int>(area.w / 420.0f));
    const float w = (area.w - 16.0f * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    constexpr float kHigh = 376.0f;
    const Rect inside{area.x, area.y, area.w, area.h - (waiting > 0 ? 90.0f : 0.0f)};
    shopScroll_ = scroll(ui, inside, shopScroll_, kHigh * std::ceil(static_cast<float>(packs.size()) / static_cast<float>(columns)));
    draw.clip(inside);
    for (std::size_t i = 0; i < packs.size(); ++i) {
        const Json& p = packs[i];
        const Rect r{area.x + static_cast<float>(static_cast<int>(i) % columns) * (w + 16.0f), area.y + static_cast<float>(static_cast<int>(i) / columns) * kHigh - shopScroll_, w, kHigh - 16.0f};
        if (r.bottom() < inside.y || r.y > inside.bottom()) {
            continue;
        }
        const Ui::Touch t = ui.touch("pack " + p["id"].text(), {r.x, std::max(r.y, inside.y), r.w, std::min(r.bottom(), inside.bottom()) - std::max(r.y, inside.y)});
        const float rich = std::min(1.0f, static_cast<float>(i) / 5.0f);
        const Color light = mix(rgb(0x3A9CFF), rgb(0xC46CFF), rich);
        draw.glow(r, light.withAlpha(t.held ? 0.7f : 0.25f + 0.15f * rich), 18.0f, 12.0f);
        draw.panel(r, {mix(light, rgb(0x0B1440), 0.45f), mix(light, rgb(0x0B1440), 0.82f), mix(light, colors::kWhite, 0.4f), 2.5f, 12.0f, 0.0f});
        const float cx = r.centerX();
        const float cy = r.y + 124.0f;
        rays(draw, cx, cy, 20.0f, 130.0f + 30.0f * rich, 14, seconds_ * 0.18f + static_cast<float>(i), light.withAlpha(0.55f));
        // The more diamonds, the higher the pile.
        constexpr float kPile[7][3] = {{0, 0, 92}, {-58, 26, 62}, {58, 26, 62}, {-30, -44, 54}, {34, -42, 54}, {-92, 44, 44}, {92, 44, 44}};
        for (std::size_t k = std::min<std::size_t>(7, 1 + i); k-- > 0;) {
            gem(draw, cx + kPile[k][0], cy + kPile[k][1] + 3.0f * std::sin(seconds_ * 1.6f + static_cast<float>(k)), kPile[k][2]);
        }
        draw.setLight(true);
        for (int k = 0; k < 4; ++k) {
            const float own = seconds_ * 0.5f + props::chance(k * 5 + static_cast<int>(i) * 3) * 4.0f;
            const int seed = k * 7 + static_cast<int>(own) * 3 + static_cast<int>(i);
            sparkle(draw, cx + (props::chance(seed) - 0.5f) * 180.0f, cy + (props::chance(seed + 1) - 0.5f) * 110.0f, 16.0f * std::sin(std::fmod(own, 1.0f) * 3.14159f), colors::kWhite.withAlpha(0.9f));
        }
        draw.setLight(false);
        ui.title(std::to_string(p["diamonds"].number()), cx, r.y + 226.0f, 50.0f, colors::kWhite);
        if (p["bonus"].number() > 0) {
            ui.label("+" + std::to_string(p["bonus"].number()) + " bonus", cx, r.y + 266.0f, 28.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
        }
        const Rect tag{r.x + 14.0f, r.bottom() - 70.0f, r.w - 28.0f, 58.0f};
        draw.panel(tag, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 9.0f, 0.0f});
        ui.label(price(p), tag.centerX(), tag.centerY(), 31.0f, colors::kInk, Align::kCenter, Face::kTitle);
        if (!p["tag"].text().empty()) {
            const Rect sign{r.right() - 116.0f, r.y + 10.0f, 106.0f, 32.0f};
            draw.panel(sign, {colors::kRed, rgb(0xA01020), {}, 0.0f, 7.0f, 0.0f});
            ui.label(p["tag"].text(), sign.centerX(), sign.centerY(), 20.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        }
        if (t.clicked && ui.fingerWay() < 16.0f && canAsk()) {
            online_.ask("order", "pack", p["id"].text());
        }
    }
    draw.unclip();
    if (waiting > 0 && ui.button("orders open", "MY OPEN ORDERS: " + std::to_string(waiting), {area.centerX() - 250.0f, area.bottom() - 78.0f, 500.0f, 72.0f}, colors::kGold, 29.0f)) {
        for (const Json& o : online_.orders()) {
            if (o["state"].text() == "waiting") {
                orderCode_ = o["code"].text();
                break;
            }
        }
    }
}

}  // namespace totoyo
