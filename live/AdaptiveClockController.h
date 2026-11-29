#pragma once
#include <algorithm>
#include <cmath>

namespace askp::live {
// Worker-only, low bandwidth FIFO fill servo. Positive correction consumes
// more input per output frame (reduces queue growth on either clock bridge).
class AdaptiveClockController final
{
public:
    void reset() noexcept
    {
        lastMs = -1.0;
        filteredError = integralPpm = correctionPpm = 0.0;
    }
    double update (double nowMs, int ready, int target, bool active) noexcept
    {
        if (! active || target <= 0 || ! std::isfinite (nowMs))
        {
            reset();
            return 0.0;
        }
        if (lastMs < 0.0 || nowMs < lastMs || nowMs - lastMs > 500.0)
        {
            reset();
            lastMs = nowMs;
            return 0.0;
        }
        const double elapsed = nowMs - lastMs;
        if (elapsed < 100.0) return correctionPpm;
        lastMs = nowMs;
        const double dt = elapsed * 0.001;
        const double error = std::clamp ((static_cast<double> (ready) - target) / target,
                                         -2.0, 2.0);
        filteredError += (dt / (0.75 + dt)) * (error - filteredError);
        constexpr double limit = 1500.0;
        const double proportional = 2400.0 * filteredError;
        const double nextIntegral = std::clamp (integralPpm + 40.0 * filteredError * dt,
                                                -limit, limit);
        const double proposed = proportional + nextIntegral;
        // Conditional integration avoids accumulating further into saturation.
        if (std::abs (proposed) <= limit || proposed * filteredError < 0.0)
            integralPpm = nextIntegral;
        const double desired = std::clamp (proportional + integralPpm, -limit, limit);
        const double maxStep = 200.0 * dt;
        correctionPpm += std::clamp (desired - correctionPpm, -maxStep, maxStep);
        return correctionPpm;
    }
private:
    double lastMs = -1.0, filteredError = 0.0, integralPpm = 0.0, correctionPpm = 0.0;
};
}
