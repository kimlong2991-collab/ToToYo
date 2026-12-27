#include "core/frame_clock.h"
#include "core/mat4.h"
#include "tests/check.h"

using totoyo::FrameClock;
using totoyo::Mat4;

namespace {

constexpr int64_t kMillisecond = 1000000;

void clockMeasuresNormalFrames() {
    FrameClock clock;
    CHECK_NEAR(clock.tick(500 * kMillisecond), 0.0f);
    CHECK_NEAR(clock.tick(516 * kMillisecond), 0.016f);
    CHECK_NEAR(clock.tick(549 * kMillisecond), 0.033f);
}

void clockLimitsLongStalls() {
    FrameClock clock;
    clock.tick(0);
    CHECK_NEAR(clock.tick(5000 * kMillisecond), FrameClock::kMaxStepSeconds);
    CHECK_NEAR(clock.tick(5010 * kMillisecond), 0.010f);
}

void clockNeverRunsBackwards() {
    FrameClock clock;
    clock.tick(100 * kMillisecond);
    CHECK_NEAR(clock.tick(50 * kMillisecond), 0.0f);
}

void clockIgnoresTimeBeforeReset() {
    FrameClock clock;
    clock.tick(0);
    clock.reset();
    CHECK_NEAR(clock.tick(60 * kMillisecond), 0.0f);
    CHECK_NEAR(clock.tick(80 * kMillisecond), 0.020f);
}

void identityChangesNothing() {
    const Mat4 rotation = Mat4::rotationZ(0.7f);
    const Mat4 left = Mat4::identity() * rotation;
    const Mat4 right = rotation * Mat4::identity();
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            CHECK_NEAR(left.at(row, column), rotation.at(row, column));
            CHECK_NEAR(right.at(row, column), rotation.at(row, column));
        }
    }
}

void quarterTurnMovesXToY() {
    const Mat4 turn = Mat4::rotationZ(3.14159265f / 2.0f);
    CHECK_NEAR(turn.at(0, 0), 0.0f);
    CHECK_NEAR(turn.at(1, 0), 1.0f);
    CHECK_NEAR(turn.at(0, 1), -1.0f);
}

void orthographicMapsEdgesToClipSpace() {
    const Mat4 view = Mat4::orthographic(0.0f, 1600.0f, 900.0f, 0.0f, -1.0f, 1.0f);
    CHECK_NEAR(view.at(0, 3), -1.0f);
    CHECK_NEAR(view.at(0, 0) * 1600.0f + view.at(0, 3), 1.0f);
    CHECK_NEAR(view.at(1, 3), 1.0f);
    CHECK_NEAR(view.at(1, 1) * 900.0f + view.at(1, 3), -1.0f);
}

void multiplyAppliesRightSideFirst() {
    const Mat4 scaleX = Mat4::orthographic(-2.0f, 2.0f, -1.0f, 1.0f, -1.0f, 1.0f);
    const Mat4 turn = Mat4::rotationZ(3.14159265f / 2.0f);
    // Turning first sends X to Y, which the X scale then leaves alone.
    CHECK_NEAR((scaleX * turn).at(1, 0), 1.0f);
    // Scaling first halves X before it is turned.
    CHECK_NEAR((turn * scaleX).at(1, 0), 0.5f);
}

}  // namespace

int main() {
    clockMeasuresNormalFrames();
    clockLimitsLongStalls();
    clockNeverRunsBackwards();
    clockIgnoresTimeBeforeReset();
    identityChangesNothing();
    quarterTurnMovesXToY();
    orthographicMapsEdgesToClipSpace();
    multiplyAppliesRightSideFirst();
    return finishTests("core_tests");
}
