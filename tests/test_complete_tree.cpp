#include <kc/graph/complete_tree.hpp>

#include "test_helpers.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <new>
#include <numeric>
#include <sstream>
#include <string>

using kc::CompleteTree;

namespace {
template <typename Tree>
std::string printed(const Tree& t) {
    std::ostringstream os;
    t.Print(os);
    return os.str();
}
}

TEST_CASE("push_back / pop_back keep size and values in order", "[complete_tree]") {
    CompleteTree<int> t;
    for (int i = 0; i < 10; i++) t.push_back(i);

    REQUIRE(t.size() == 10);
    CHECK(t.front() == 0);
    CHECK(t[9] == 9);

    t.pop_back();
    t.pop_back();
    CHECK(t.size() == 8);
    CHECK(t[7] == 7);
}

TEST_CASE("pop_back on an empty tree does nothing", "[complete_tree]") {
    CompleteTree<int> t;
    t.pop_back();
    CHECK(t.empty());
}

TEST_CASE("Popping everything keeps the tree consistent", "[complete_tree]") {
    CompleteTree<int, std::allocator<int>, 3> t;
    for (int i = 0; i < 50; i++) t.push_back(i);
    while (!t.empty()) t.pop_back();   // in debug builds, PopLast() checks for dangling edges
    CHECK(t.size() == 0);

    t.push_back(42);
    CHECK(t.front() == 42);
}

TEST_CASE("Print draws the tree with branches", "[complete_tree]") {
    SECTION("binary") {
        CompleteTree<int> t;
        for (int i = 0; i < 6; i++) t.push_back(i);
        CHECK(printed(t) ==
            "0\n"
            "|-- 1\n"
            "|   |-- 3\n"
            "|   `-- 4\n"
            "`-- 2\n"
            "    `-- 5\n");
    }
    SECTION("3-ary") {
        CompleteTree<int, std::allocator<int>, 3> t;
        for (int i = 0; i < 5; i++) t.push_back(i);
        CHECK(printed(t) ==
            "0\n"
            "|-- 1\n"
            "|   `-- 4\n"
            "|-- 2\n"
            "`-- 3\n");
    }
    SECTION("empty") {
        CompleteTree<int> t;
        CHECK(printed(t).empty());
    }
}

TEST_CASE("Iterators work with standard algorithms", "[complete_tree][iterator]") {
    CompleteTree<int> t;
    for (int v : {5, 3, 8, 1, 9}) t.push_back(v);

    CHECK(std::accumulate(t.begin(), t.end(), 0) == 26);
    CHECK(*std::max_element(t.cbegin(), t.cend()) == 9);
    CHECK(t.end() - t.begin() == 5);

    std::sort(t.begin(), t.end());   // random-access iterators
    CHECK(std::is_sorted(t.begin(), t.end()));
    CHECK(t.front() == 1);
}

TEST_CASE("emplace_back rolls back if the parent edge can't be added", "[complete_tree][exceptions]") {
    bool fail = false;
    using Alloc = kc::test::FailingAlloc<int, std::size_t>;   // only edge vectors fail
    CompleteTree<int, Alloc> t{Alloc(fail)};

    t.push_back(0);
    fail = true;
    CHECK_THROWS_AS(t.push_back(1), std::bad_alloc);
    fail = false;
    CHECK(t.size() == 1);

    for (int i = 1; i < 6; i++) t.push_back(i);
    while (!t.empty()) t.pop_back();
    CHECK(t.empty());
}
