#pragma once
#include <algorithm>
#include <cstdint>
namespace askp::live {
class AsioRecoveryPolicy final
{
public:
    using Heartbeat = std::uint32_t;
    enum class Action { none, reopen, callbackBusy };
    void reset (double now, Heartbeat heartbeat) noexcept
    {
        observed = heartbeat; lastProgress = now; healthySince = -1.0;
        nextAttempt = now; delay = 1000.0; forced = false; progressObserved = false;
    }
    void requestNow (double now) noexcept { forced = true; nextAttempt = now; }
    Action tick (double now, Heartbeat heartbeat, bool routeReady,
                 bool callbackBusy, double timeoutMs = 3000.0) noexcept
    {
        const bool progress = routeReady && heartbeat != observed;
        progressObserved = progress;
        observed = heartbeat;
        if (progress)
        {
            if (healthySince < 0.0) healthySince = now;
            lastProgress = now;
            if (now - healthySince >= timeoutMs) delay = 1000.0;
        }
        else if (! routeReady || now - lastProgress >= timeoutMs)
            healthySince = -1.0;
        if ((! forced && now - lastProgress < timeoutMs) || now < nextAttempt)
            return Action::none;
        if (callbackBusy) return Action::callbackBusy;
        forced = false; healthySince = -1.0;
        return Action::reopen;
    }
    bool observedProgress() const noexcept { return progressObserved; }
    void attempted (double now, Heartbeat heartbeat) noexcept
    {
        observed = heartbeat; lastProgress = now; progressObserved = false;
        nextAttempt = now + delay; delay = std::min (delay * 2.0, 30000.0);
    }
private:
    Heartbeat observed = 0;
    double lastProgress = 0.0, healthySince = -1.0, nextAttempt = 0.0;
    double delay = 1000.0;
    bool forced = false, progressObserved = false;
};
}
