#pragma once

// Allocators and types shared by the tests

#include <cstddef>
#include <memory>
#include <new>
#include <set>
#include <type_traits>
#include <utility>

namespace kc::test {

// ---- TrackingAlloc ----------------------------------------------------------
// A stateful allocator where each instance belongs to an "arena" id. Every live
// block is recorded with the arena that allocated it, so tests can check for
// leaks and for memory freed by the wrong arena.
struct AllocLog {
    std::multiset<std::pair<int, const void*>> live;
    int wrong_arena_frees = 0;
};

template <typename T, bool Propagate>
struct TrackingAlloc {
    using value_type = T;
    using propagate_on_container_copy_assignment = std::bool_constant<Propagate>;
    using propagate_on_container_move_assignment = std::bool_constant<Propagate>;
    using propagate_on_container_swap            = std::bool_constant<Propagate>;
    using is_always_equal                        = std::false_type;

    template <typename U> struct rebind { using other = TrackingAlloc<U, Propagate>; };

    TrackingAlloc(int arena_id, AllocLog& log) noexcept : id(arena_id), log(&log) {}
    template <typename U>
    TrackingAlloc(const TrackingAlloc<U, Propagate>& o) noexcept : id(o.id), log(o.log) {}

    T* allocate(std::size_t n) {
        T* p = std::allocator<T>{}.allocate(n);
        log->live.insert({id, p});
        return p;
    }

    void deallocate(T* p, std::size_t n) noexcept {
        auto it = log->live.find({id, p});
        if (it == log->live.end()) ++log->wrong_arena_frees;
        else log->live.erase(it);
        std::allocator<T>{}.deallocate(p, n);
    }

    template <typename U>
    bool operator==(const TrackingAlloc<U, Propagate>& o) const noexcept { return id == o.id; }

    int id;
    AllocLog* log;
};

// ---- FailingAlloc -----------------------------------------------------------
// Behaves like std::allocator, but throws std::bad_alloc for allocations of
// FailType while `fail` is set. Used to test exception safety.
template <typename T, typename FailType>
struct FailingAlloc {
    using value_type = T;
    template <typename U> struct rebind { using other = FailingAlloc<U, FailType>; };

    explicit FailingAlloc(const bool& fail_flag) noexcept : fail(&fail_flag) {}
    template <typename U>
    FailingAlloc(const FailingAlloc<U, FailType>& o) noexcept : fail(o.fail) {}

    T* allocate(std::size_t n) {
        if (std::is_same_v<T, FailType> && *fail) throw std::bad_alloc();
        return std::allocator<T>{}.allocate(n);
    }
    void deallocate(T* p, std::size_t n) noexcept { std::allocator<T>{}.deallocate(p, n); }

    template <typename U>
    bool operator==(const FailingAlloc<U, FailType>&) const noexcept { return true; }

    const bool* fail;
};

// ---- ThrowOnMove ------------------------------------------------------------
// Counts live instances, and its move constructor throws after `moves_before_throw`
// successful moves (when that counter is >= 0).
struct ThrowOnMove {
    static inline int live = 0;
    static inline int moves_before_throw = -1;

    int value;

    ThrowOnMove(int v) : value(v) { ++live; }
    ThrowOnMove(const ThrowOnMove& o) : value(o.value) { ++live; }
    ThrowOnMove(ThrowOnMove&& o) : value(o.value) {
        if (moves_before_throw == 0) throw 1;
        if (moves_before_throw > 0) --moves_before_throw;
        ++live;
    }
    ThrowOnMove& operator=(const ThrowOnMove&) = default;
    ThrowOnMove& operator=(ThrowOnMove&&) = default;
    ~ThrowOnMove() { --live; }
};

} // namespace kc::test
