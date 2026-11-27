#include <kc/memory/stack_arena.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace {
constexpr std::size_t kBytes = 1024;
using Arena = kc::arena<kBytes>;
constexpr std::size_t kAlign = alignof(std::max_align_t);
}

TEST_CASE("arena hands out aligned memory from its buffer", "[arena]") {
    Arena a;
    REQUIRE(a.used() == 0);

    std::byte* p = a.allocate<alignof(int)>(10);
    CHECK(reinterpret_cast<std::uintptr_t>(p) % kAlign == 0);
    // 10 bytes rounded up to a multiple of the arena's alignment. That alignment is
    // alignof(std::max_align_t): 16 on GCC/Clang x86-64 but 8 on MSVC, so compute it
    constexpr std::size_t expected = (10 + kAlign - 1) / kAlign * kAlign;
    CHECK(a.used() == expected);

    a.deallocate(p, 10);
    CHECK(a.used() == 0);
}

TEST_CASE("arena only reclaims the most recent block", "[arena]") {
    Arena a;
    std::byte* first  = a.allocate<1>(64);
    std::byte* second = a.allocate<1>(64);
    const std::size_t used = a.used();

    a.deallocate(first, 64);     // not the most recent block: space stays used
    CHECK(a.used() == used);

    a.deallocate(second, 64);    // most recent block: reclaimed
    CHECK(a.used() == used - 64);
}

TEST_CASE("arena falls back to the heap when full", "[arena]") {
    Arena a;
    std::byte* big = a.allocate<1>(kBytes * 2);   // larger than the whole buffer
    REQUIRE(big != nullptr);
    CHECK(a.used() == 0);                          // came from ::operator new, not the buffer
    a.deallocate(big, kBytes * 2);
}

TEST_CASE("arena reset() frees everything at once", "[arena]") {
    Arena a;
    (void)a.allocate<1>(100);
    (void)a.allocate<1>(200);
    REQUIRE(a.used() > 0);
    a.reset();
    CHECK(a.used() == 0);
}

TEST_CASE("short_alloc compares equal only for the same arena", "[short_alloc]") {
    using Alloc = kc::short_alloc<int, kBytes>;
    Alloc::arena_type a1, a2;

    Alloc x(a1), y(a1), z(a2);
    CHECK(x == y);
    CHECK_FALSE(x == z);

    kc::short_alloc<double, kBytes> rebound(x);    // rebinding keeps the arena
    CHECK(rebound == x);
}

TEST_CASE("std::vector can allocate from a stack arena", "[short_alloc]") {
    using Alloc = kc::short_alloc<int, kBytes>;
    Alloc::arena_type arena;
    {
        std::vector<int, Alloc> v{Alloc(arena)};
        v.reserve(16);
        for (int i = 0; i < 16; i++) v.push_back(i);

        CHECK(arena.used() >= 16 * sizeof(int));
        CHECK(v.back() == 15);
    }
    CHECK(arena.used() == 0);   // the vector's only block was the most recent one
}
