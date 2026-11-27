#include <kc/heap/heap.hpp>
#include <kc/graph/complete_tree.hpp>
#include <kc/memory/stack_arena.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>

#include <functional>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using kc::CompleteTree;
using kc::Heap;

namespace {
// Runs random pushes and pops against std::priority_queue and checks they always agree
template <typename H, typename PQ>
void fuzz_against_priority_queue(unsigned seed) {
    std::mt19937 rng(seed);
    H heap;
    PQ reference;

    for (int step = 0; step < 5000; step++) {
        const auto op = rng() % 10;
        if (op < 6 || reference.empty()) {
            const int v = static_cast<int>(rng() % 1000);
            heap.push(v);
            reference.push(v);
        } else if (op < 9) {
            heap.pop();
            reference.pop();
        } else {
            heap.push(heap.top());        // push a reference to an element already in the heap
            reference.push(reference.top());
        }
        REQUIRE(heap.size() == reference.size());
        if (!reference.empty()) REQUIRE(heap.top() == reference.top());
    }

    // Copy, move and copy-assign, then drain and compare again
    H copy = heap;
    H moved = std::move(copy);
    heap = moved;
    while (!reference.empty()) {
        REQUIRE(heap.top() == reference.top());
        heap.pop();
        reference.pop();
    }
    CHECK(heap.empty());
}
}

TEST_CASE("Heap matches std::priority_queue", "[heap][fuzz]") {
    using MaxPQ = std::priority_queue<int>;
    using MinPQ = std::priority_queue<int, std::vector<int>, std::greater<int>>;

    SECTION("std::vector, binary max-heap") {
        fuzz_against_priority_queue<Heap<int>, MaxPQ>(1);
    }
    SECTION("std::vector, 4-ary max-heap") {
        fuzz_against_priority_queue<Heap<int, std::vector<int>, std::less<int>, 4>, MaxPQ>(2);
    }
    SECTION("std::vector, binary min-heap") {
        fuzz_against_priority_queue<Heap<int, std::vector<int>, std::greater<int>>, MinPQ>(3);
    }
    SECTION("CompleteTree, binary max-heap") {
        fuzz_against_priority_queue<Heap<int, CompleteTree<int>>, MaxPQ>(4);
    }
    SECTION("CompleteTree, 3-ary max-heap") {
        fuzz_against_priority_queue<Heap<int, CompleteTree<int, std::allocator<int>, 3>>, MaxPQ>(5);
    }
    SECTION("CompleteTree, binary min-heap") {
        fuzz_against_priority_queue<Heap<int, CompleteTree<int>, std::greater<int>>, MinPQ>(6);
    }
}

TEST_CASE("Heapify constructor builds a valid heap", "[heap]") {
    Heap<int> heap(std::less<int>{}, std::vector<int>{6, 2, 9, 4, 1, 8, 5});
    std::vector<int> popped;
    while (!heap.empty()) { popped.push_back(heap.top()); heap.pop(); }
    CHECK(popped == std::vector<int>{9, 8, 6, 5, 4, 2, 1});
}

TEST_CASE("top() and pop() on an empty heap throw", "[heap]") {
    Heap<int> heap;
    CHECK_THROWS_AS(heap.top(), std::out_of_range);
    CHECK_THROWS_AS(heap.pop(), std::out_of_range);
}

TEST_CASE("Custom comparators order by a field", "[heap]") {
    struct Task { int priority; std::string name; };
    struct ByPriority {
        bool operator()(const Task& a, const Task& b) const { return a.priority < b.priority; }
    };

    Heap<Task, CompleteTree<Task>, ByPriority> pq;
    pq.push({3, "write report"});
    pq.push({9, "fix outage"});
    pq.emplace(Task{5, "review PR"});

    CHECK(pq.top().name == "fix outage");
    pq.pop();
    CHECK(pq.top().name == "review PR");
}

TEST_CASE("print draws the heap as a tree", "[heap]") {
    Heap<int> heap;
    for (int v : {3, 9, 5, 7}) heap.push(v);
    std::ostringstream os;
    heap.print(os);
    CHECK(os.str() ==
        "9\n"
        "|-- 7\n"
        "|   `-- 3\n"
        "`-- 5\n");
}

TEST_CASE("A heap can allocate from a stack arena", "[heap][arena]") {
    constexpr std::size_t kBytes = 4096;
    using Alloc = kc::short_alloc<int, kBytes>;
    using Tree  = CompleteTree<int, Alloc>;

    Alloc::arena_type arena;                              // must outlive the heap
    {
        Heap<int, Tree> heap(std::less<int>{}, Tree(arena));
        for (int v : {5, 12, 3, 9, 1, 7, 10}) heap.push(v);

        CHECK(arena.used() > 0);
        CHECK(heap.top() == 12);

        std::vector<int> popped;
        while (!heap.empty()) { popped.push_back(heap.top()); heap.pop(); }
        CHECK(popped == std::vector<int>{12, 10, 9, 7, 5, 3, 1});
    }
}
