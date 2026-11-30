#pragma once
#include <mutex>
#include <string>

namespace askp::live {
// Control/worker-only endpoint admission. A lease spans native open through
// native close. No lock or endpoint identity is read by the ASIO callback.
class EndpointInterlock final
{
public:
    enum class Role { capture, aux };
    class Lease final
    {
    public:
        Lease() = default;
        ~Lease() { reset(); }
        Lease (const Lease&) = delete;
        Lease& operator= (const Lease&) = delete;

        bool acquire (EndpointInterlock* owner, Role requested, const std::wstring& id)
        {
            if (registry != nullptr || id.empty()) return false;
            if (owner == nullptr) return true; // Standalone worker (no peer).
            const std::lock_guard<std::mutex> lock (owner->mutex);
            auto& own = owner->slot (requested);
            const auto& peer = owner->slot (requested == Role::capture ? Role::aux : Role::capture);
            if (! own.empty() || peer == id) return false;
            own = id;
            role = requested;
            registry = owner;
            return true;
        }
        void reset()
        {
            if (registry == nullptr) return;
            const std::lock_guard<std::mutex> lock (registry->mutex);
            registry->slot (role).clear();
            registry = nullptr;
        }
    private:
        EndpointInterlock* registry = nullptr;
        Role role = Role::capture;
    };
private:
    std::wstring& slot (Role role) noexcept { return role == Role::capture ? capture : aux; }
    std::mutex mutex;
    std::wstring capture, aux;
};
}
