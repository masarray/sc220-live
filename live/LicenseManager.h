// Stateless compatibility facade for the free SC220 host.
// No identification, clock, registry, network, activation, or payment state.
#pragma once
#include <juce_core/juce_core.h>
namespace askp {
class LicenseManager final {
public:
    enum class State { Licensed };
    void refresh() const noexcept {}
    constexpr State state() const noexcept { return State::Licensed; }
    constexpr bool editingAllowed() const noexcept { return true; }
    constexpr bool isLicensed() const noexcept { return true; }
    constexpr int daysRemaining() const noexcept { return 0; }
    juce::String statusText() const { return "FREE"; }
    juce::String licensedTo() const { return {}; }
};
}
