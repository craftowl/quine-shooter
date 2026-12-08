#include "core/fixed_step.h"

#include <cassert>

namespace stg {
namespace {

// 丸める幅の両端（両端を含む）。差の絶対値で比べると、引き算の誤差で端の値が幅の外になるので、端の値と直接比べる
constexpr float SNAP_MIN = FIXED_DT - FRAME_TIME_SNAP;
constexpr float SNAP_MAX = FIXED_DT + FRAME_TIME_SNAP;

}  // namespace

int FixedStep::advance(float frame_time) {
    assert(frame_time >= 0.0f);

    if (frame_time > MAX_FRAME_TIME) {
        frame_time = MAX_FRAME_TIME;
    }
    // 1/60 秒に十分近いフレームは、ちょうど 1/60 秒とみなす（T16c）。幅の外は、今までどおり持ち越しに足す
    if (frame_time >= SNAP_MIN && frame_time <= SNAP_MAX) {
        frame_time = FIXED_DT;
    }
    accumulator_ += frame_time;

    int steps = 0;
    while (accumulator_ >= FIXED_DT) {
        accumulator_ -= FIXED_DT;
        ++steps;
    }
    return steps;
}

}  // namespace stg
