#pragma once
#include <algorithm>
#include <cmath>

namespace sc220::meter
{
// GUI-only envelope over the existing peak telemetry; no audio-thread state.
struct PeakHold
{
    static constexpr double holdMs = 1000.0;
    static constexpr double releaseDbPerSecond = 20.0;
    static constexpr float floorDb = -60.0f, ceilingDb = 6.0f;

    float update (float db, double nowMs) noexcept
    {
        const float input = std::isfinite(db) ? std::clamp(db,floorDb,ceilingDb) : floorDb;
        if (!std::isfinite(nowMs)) return peak;
        if (!initialised || nowMs < previousMs)
        {
            initialised = true;
            peak = input;
            previousMs = nowMs;
            holdUntilMs = nowMs+holdMs;
            return peak;
        }
        const double releaseMs = std::max(0.0,nowMs-std::max(previousMs,holdUntilMs));
        const float decayed = std::max(floorDb,peak-static_cast<float>(releaseMs*releaseDbPerSecond/1000.0));
        if (input >= decayed)
        {
            peak = input;
            holdUntilMs = nowMs+holdMs;
        }
        else peak = decayed;
        previousMs = nowMs;
        return peak;
    }
    float value() const noexcept { return peak; }
private:
    float peak = floorDb;
    double previousMs = 0.0, holdUntilMs = 0.0;
    bool initialised = false;
};
}
