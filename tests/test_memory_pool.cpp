#include <kc/memory/memory_pool.hpp>
#include <kc/memory/memory_pool_stl.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <list>
#include <map>
#include <new>
#include <string>

namespace {

struct Point {
    int x, y;
    Point(int x_, int y_) : x(x_), y(y_) {}
};

// Constructor throws while `fail` is set, and counts live instances
struct ThrowOnConstruct {
    static inline bool fail = false;
    static inline int live = 0;

    ThrowOnConstruct() {
        if (fail) throw 1;
        ++live;
    }
    ~ThrowOnConstruct() { --live; }
};

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4324) // padded due to alignas: intended
#endif
struct alignas(64) OverAligned {
    char c = 0;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif

bool is_aligned(const void* p, std::size_t align) {
    return reinterpret_cast<std::uintptr_t>(p) % align == 0;
}

} // namespace

// ---- MemoryPool -------------------------------------------------------------

TEST_CASE("MemoryPool constructs objects and reuses freed slots", "[memory_pool]") {
    kc::MemoryPool<Point, 4> pool;
    CHECK(pool.Capacity() == 0);   // nothing is allocated until the first Create

    Point* a = pool.Create(1, 2);
    Point* b = pool.Create(3, 4);
    CHECK(a->x == 1);
    CHECK(b->y == 4);
    CHECK(pool.Live() == 2);
    CHECK(pool.Capacity() == 4);

    pool.Destroy(a);
    CHECK(pool.Live() == 1);

    Point* c = pool.Create(5, 6);   // the free list is LIFO, so a's slot comes back first
    CHECK(c == a);
    CHECK(c->x == 5);

    pool.Destroy(b);
    pool.Destroy(c);
    CHECK(pool.Live() == 0);
}

TEST_CASE("MemoryPool grows one chunk at a time", "[memory_pool]") {
    kc::MemoryPool<int, 4> pool;
    int* ptrs[9];
    for (int i = 0; i < 9; i++) ptrs[i] = pool.Create(i);

    CHECK(pool.Capacity() == 12);   // 9 objects need 3 chunks of 4
    CHECK(pool.Live() == 9);
    for (int i = 0; i < 9; i++) CHECK(*ptrs[i] == i);

    for (int* p : ptrs) pool.Destroy(p);
    CHECK(pool.Live() == 0);
    CHECK(pool.Capacity() == 12);   // chunks are kept until the pool is destroyed
}

TEST_CASE("MemoryPool::Make returns the slot when the handle dies", "[memory_pool]") {
    kc::MemoryPool<std::string, 8> pool;
    {
        auto h = pool.Make("a string long enough to need a heap allocation of its own");
        CHECK(pool.Live() == 1);
        CHECK(h->size() > 20);
    }
    CHECK(pool.Live() == 0);
}

TEST_CASE("MemoryPool gives the slot back if the constructor throws", "[memory_pool]") {
    kc::MemoryPool<ThrowOnConstruct, 4> pool;
    ThrowOnConstruct* first = pool.Create();
    pool.Destroy(first);

    ThrowOnConstruct::fail = true;
    CHECK_THROWS((void)pool.Create());
    ThrowOnConstruct::fail = false;
    CHECK(pool.Live() == 0);

    ThrowOnConstruct* again = pool.Create();   // the same slot is still at the head of the list
    CHECK(again == first);
    pool.Destroy(again);
    CHECK(ThrowOnConstruct::live == 0);
}

TEST_CASE("MemoryPool slots fit both T and the free-list pointer", "[memory_pool]") {
    STATIC_CHECK(kc::MemoryPool<char>::SlotSize() == sizeof(void*));
    STATIC_CHECK(kc::MemoryPool<Point>::SlotSize() >= sizeof(Point));

    kc::MemoryPool<OverAligned, 4> pool;
    OverAligned* a = pool.Create();
    OverAligned* b = pool.Create();
    CHECK(is_aligned(a, 64));
    CHECK(is_aligned(b, 64));
    pool.Destroy(a);
    pool.Destroy(b);
}

// ---- UntypedMemoryPool / MemoryPoolAlloc ------------------------------------

namespace {
constexpr std::size_t kSlot = 64;
template <typename T>
using PoolAlloc = kc::MemoryPoolAlloc<T, kSlot, alignof(std::max_align_t), 16>;
using Pool = PoolAlloc<int>::memory_pool_type;
}

TEST_CASE("UntypedMemoryPool hands out aligned slots and reuses them", "[memory_pool_stl]") {
    Pool pool;
    std::byte* a = pool.allocate<alignof(int)>();
    std::byte* b = pool.allocate<alignof(int)>();
    CHECK(a != b);
    CHECK(is_aligned(a, alignof(std::max_align_t)));
    CHECK(is_aligned(b, alignof(std::max_align_t)));
    CHECK(pool.live() == 2);
    CHECK(pool.capacity() == 16);

    pool.deallocate(a);
    CHECK(pool.allocate<1>() == a);

    pool.deallocate(a);
    pool.deallocate(b);
    CHECK(pool.live() == 0);
}

TEST_CASE("MemoryPoolAlloc compares equal only for the same pool", "[memory_pool_stl]") {
    Pool p1, p2;
    PoolAlloc<int> x(p1), y(p1), z(p2);
    CHECK(x == y);
    CHECK_FALSE(x == z);

    PoolAlloc<double> rebound(x);   // rebinding keeps the pool
    CHECK(rebound == x);
}

TEST_CASE("MemoryPoolAlloc only does single-object allocations", "[memory_pool_stl]") {
    Pool pool;
    PoolAlloc<int> alloc(pool);
    CHECK_THROWS_AS((void)alloc.allocate(2), std::bad_alloc);
    CHECK(pool.live() == 0);
}

TEST_CASE("std::list can allocate from a memory pool", "[memory_pool_stl]") {
    Pool pool;
    {
        std::list<int, PoolAlloc<int>> list{PoolAlloc<int>(pool)};
        for (int i = 0; i < 100; i++) list.push_back(i);

        CHECK(list.size() == 100);
        CHECK(list.front() == 0);
        CHECK(list.back() == 99);
        CHECK(pool.live() >= 100);   // plus any sentinel/debug nodes the library allocates

        list.remove_if([](int v) { return v % 2 == 0; });
        CHECK(list.size() == 50);
    }
    CHECK(pool.live() == 0);
}

TEST_CASE("std::map can allocate from a memory pool", "[memory_pool_stl]") {
    using MapAlloc = PoolAlloc<std::pair<const int, int>>;
    Pool pool;
    {
        std::map<int, int, std::less<int>, MapAlloc> map{MapAlloc(pool)};
        for (int i = 0; i < 50; i++) map[i] = i * i;

        CHECK(map.size() == 50);
        CHECK(map.at(7) == 49);
        CHECK(pool.live() >= 50);
    }
    CHECK(pool.live() == 0);
}
