#pragma once

#include <cassert>
#include <cstddef>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace kc {

// A typed object pool. Memory is grabbed from the heap in chunks of SlotsPerChunk slots, and
// freed slots are recycled through an intrusive free list, so Create/Destroy are O(1) and never
// touch the heap except when the pool has to grow
template <typename T, std::size_t SlotsPerChunk = 1024>
class MemoryPool {
    static_assert(SlotsPerChunk > 0, "SlotsPerChunk must be at least 1");

    // A slot either stores a T or, while free, is a link in the "free list" (containing free slots)
    // If the slot is not occupied, it will store the next slot, effectively creating a linked list
    // which is the free list.
    // The union makes sizeof/alignof = max(T, pointer) so the free list costs zero extra bytes.
    // That is, if sizeof(T) < sizeof(Slot*) (8 bytes on 64-bit), each slot is padded up to 8 bytes,
    // and if T is bigger, the pointer just reuses T's bytes while the slot is free
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4324) // padded due to alignas: intended
#endif
    union Slot {
        Slot* m_next;
        alignas(T) std::byte m_storage[sizeof(T)];
    };
#ifdef _MSC_VER
#pragma warning(pop)
#endif

    Slot* m_free_head = nullptr;
    std::vector<std::unique_ptr<Slot[]>> m_blocks;
    std::size_t m_live = 0;

    void Grow() {
        // push_back first, in the case it throws so m_free_head stays valid
        m_blocks.push_back(std::unique_ptr<Slot[]>(new Slot[SlotsPerChunk]));
        Slot* block = m_blocks.back().get();

        // Back-to-front so allocations walk forward through memory
        for (std::size_t i = SlotsPerChunk; i-- > 0;) {
            block[i].m_next = m_free_head;
            m_free_head = &block[i];
        }
    }

public:
    MemoryPool() = default;
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
    ~MemoryPool() { assert(m_live == 0 && "Memory pool destroyed with live objects!"); }

    template <typename... Args>
    [[nodiscard]] T* Create(Args&&... args) {
        if (!m_free_head) Grow();

        // Get the slot and increment the head
        Slot* slot = m_free_head;
        m_free_head = m_free_head->m_next;

        try {
            // This is weird syntax, but basically the static_cast<void*>(slot->m_storage)
            // (which we'll call p) is a placement argument for the new-expression, and it calls
            // the following overload:
            // void* operator new(std::size_t, void* p) noexcept { return p; }
            // Which does not create an allocation (since m_storage already allocates) and instead
            // constructs T at that address
            T* obj = ::new (static_cast<void*>(slot->m_storage)) T(std::forward<Args>(args)...);
            m_live++;
            return obj;
        } catch (...) {
            // Constructor threw: give the slot back
            slot->m_next = m_free_head;
            m_free_head = slot;
            throw;
        }
    }

    void Destroy(T* obj) noexcept {
        // Run the destructor and push the slot into the free list
        if (!obj) return;
        obj->~T();

        Slot* s = reinterpret_cast<Slot*>(obj);
        s->m_next = m_free_head;
        m_free_head = s;

        m_live--;
    }

    // unique_ptr also allows a custom deleter upon destruction
    struct Deleter {
        MemoryPool* m_pool;
        void operator()(T* ptr) const noexcept { m_pool->Destroy(ptr); }
    };

    using Handle = std::unique_ptr<T, Deleter>;

    template <typename... Args>
    [[nodiscard]] Handle Make(Args&&... args) {
        return Handle(Create(std::forward<Args>(args)...), Deleter{this});
    }

    std::size_t Live() const noexcept { return m_live; }
    std::size_t Capacity() const noexcept { return m_blocks.size() * SlotsPerChunk; }

    // Make this constexpr because Slot is determined at compile time
    static constexpr std::size_t SlotSize() noexcept { return sizeof(Slot); }
};

} // namespace kc
