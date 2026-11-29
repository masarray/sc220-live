#pragma once
#include <atomic>

namespace askp::live {
// One serialized control publisher, one audio reader (also safe for
// multiple readers). Publish before checking drained. All admission,
// pointer publication and observation share a sequentially consistent order.
// If the old pointer was observed, its reader increment precedes publication;
// it cannot be reclaimed until that reader has released its lease.
template<class T>
class RealtimeSlotPublication final
{
public:
    class Lease final
    {
    public:
        explicit Lease (RealtimeSlotPublication& p) noexcept : owner (p)
        {
            owner.readers.fetch_add (1, std::memory_order_seq_cst);
            value = owner.pointer.load (std::memory_order_seq_cst);
        }
        ~Lease() { owner.readers.fetch_sub (1, std::memory_order_seq_cst); }
        T* get() const noexcept { return value; }
        Lease (const Lease&) = delete;
        Lease& operator= (const Lease&) = delete;
    private:
        RealtimeSlotPublication& owner;
        T* value = nullptr;
    };
    void publish (T* value) noexcept { pointer.store (value, std::memory_order_seq_cst); }
    bool drained() const noexcept { return readers.load (std::memory_order_seq_cst) == 0; }
private:
    static_assert (std::atomic<T*>::is_always_lock_free);
    static_assert (std::atomic<unsigned>::is_always_lock_free);
    std::atomic<T*> pointer { nullptr };
    std::atomic<unsigned> readers { 0 };
};
}
