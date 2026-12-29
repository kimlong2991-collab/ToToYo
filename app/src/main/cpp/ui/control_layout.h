#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "ui/match_controls.h"
#include "ui/ui.h"

namespace totoyo {

// Where the touch controls are, how large and how see-through. The player can change it all.
class ControlLayout {
public:
    // What the player changed about one control. Places are in design units.
    struct Change {
        float x = 0.0f;
        float y = 0.0f;
        float scale = 1.0f;
        float opacity = 1.0f;

        bool isNormal() const { return x == 0.0f && y == 0.0f && scale == 1.0f && opacity == 1.0f; }
    };
    struct Control {
        MatchButton id;
        const char* key;   // written to the save file: never change it
        const char* name;
        Icon icon;
        bool fromRight;    // x counts from the right edge
        bool fromBottom;   // y counts from the bottom edge
        float x, y, radius;
    };
    static constexpr std::size_t kCount = 19;
    static const std::array<Control, kCount> kControls;
    static constexpr float kLeastScale = 0.6f;
    static constexpr float kMostScale = 1.7f;
    static constexpr float kLeastOpacity = 0.15f;

    static std::size_t indexOf(MatchButton id);

    // The control as it is on this screen, never outside of it.
    MatchControls::Button place(const Ui& ui, MatchButton id) const;
    float opacity(MatchButton id) const { return changes_[indexOf(id)].opacity; }

    const Change& change(std::size_t i) const { return changes_[i]; }
    // Moves by a distance. The place stays on the screen.
    void move(const Ui& ui, std::size_t i, float x, float y);
    void setScale(std::size_t i, float scale);
    void setOpacity(std::size_t i, float opacity);
    void setOpacityOfAll(float opacity);
    void reset() { changes_ = {}; }

    // One line per changed control, "control=fire 10 -20 1.2 0.8".
    std::string toText() const;
    void readLine(const std::string& value);

private:
    std::array<Change, kCount> changes_{};
};

}  // namespace totoyo
