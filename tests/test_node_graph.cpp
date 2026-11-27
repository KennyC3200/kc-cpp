#include <kc/graph/node_graph.hpp>

#include "test_helpers.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>

#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using kc::DirectedGraph;
using kc::UndirectedGraph;

namespace {
template <typename G>
std::vector<std::size_t> edges_of(const G& g, std::size_t i) {
    const auto& e = g[i].Edges();
    return {e.begin(), e.end()};
}

template <typename G>
std::string printed(const G& g) {
    std::ostringstream os;
    g.Print(os);
    return os.str();
}
}

TEST_CASE("AddNode returns consecutive indices and AddEdge links them", "[node_graph]") {
    DirectedGraph<int> g;
    CHECK(g.Empty());

    auto a = g.AddNode(1);
    auto b = g.AddNode(2);
    auto c = g.AddNode(3);
    CHECK(a == 0); CHECK(b == 1); CHECK(c == 2);
    CHECK(g.Size() == 3);

    g.AddEdge(a, b);
    g.AddEdge(a, c);
    g.AddEdge(b, c);
    CHECK(printed(g) == "1: 2 3 \n2: 3 \n3: \n");
}

TEST_CASE("Undirected AddEdge adds both directions", "[node_graph]") {
    UndirectedGraph<char> g;
    for (char ch : {'a', 'b', 'c'}) g.AddNode(ch);
    g.AddEdge(0, 2);

    CHECK(edges_of(g, 0) == std::vector<std::size_t>{2});
    CHECK(edges_of(g, 2) == std::vector<std::size_t>{0});
    CHECK(edges_of(g, 1).empty());
}

TEST_CASE("Out-of-range indices throw", "[node_graph]") {
    DirectedGraph<int> g;
    g.AddNode(1);
    CHECK_THROWS_AS(g.At(1), std::out_of_range);
    CHECK_THROWS_AS(g.AddEdge(0, 1), std::out_of_range);
    CHECK_THROWS_AS(g.RemoveNode(5), std::out_of_range);
}

TEST_CASE("AddNode can copy an existing node's value while growing", "[node_graph]") {
    DirectedGraph<std::string> g;
    for (int i = 0; i < 4; i++) g.AddNode(std::string(40, static_cast<char>('a' + i)));
    REQUIRE(g.Size() == g.Capacity());   // the next AddNode must reallocate

    g.AddNode(g[0].Val());               // the argument refers into the old buffer
    CHECK(g[4].Val() == std::string(40, 'a'));
    CHECK(g[0].Val() == std::string(40, 'a'));
}

TEST_CASE("Reserve grows capacity without adding nodes", "[node_graph]") {
    DirectedGraph<int> g;
    g.Reserve(100);
    CHECK(g.Capacity() >= 100);
    CHECK(g.Size() == 0);
}

TEST_CASE("RemoveNode shifts nodes and renumbers edges", "[node_graph]") {
    SECTION("directed: incoming edges are dropped, later indices shift down") {
        DirectedGraph<char> g;
        for (char ch : {'a', 'b', 'c', 'd'}) g.AddNode(ch);
        g.AddEdge(0, 1); g.AddEdge(2, 1); g.AddEdge(0, 3);

        g.RemoveNode(1);
        CHECK(printed(g) == "a: d \nc: \nd: \n");
    }
    SECTION("undirected with a self-loop on the removed node") {
        UndirectedGraph<char> g;
        for (char ch : {'a', 'b', 'c', 'd'}) g.AddNode(ch);
        g.AddEdge(0, 1); g.AddEdge(1, 1); g.AddEdge(1, 3); g.AddEdge(2, 3);

        g.RemoveNode(1);
        CHECK(printed(g) == "a: \nc: d \nd: c \n");
    }
    SECTION("removing the first node") {
        DirectedGraph<char> g;
        for (char ch : {'a', 'b', 'c', 'd'}) g.AddNode(ch);
        g.AddEdge(1, 0); g.AddEdge(2, 3); g.AddEdge(3, 1);

        g.RemoveNode(0);
        CHECK(printed(g) == "b: \nc: d \nd: b \n");
    }
    SECTION("removing the last node") {
        DirectedGraph<char> g;
        for (char ch : {'a', 'b', 'c', 'd'}) g.AddNode(ch);
        g.AddEdge(0, 3); g.AddEdge(3, 0); g.AddEdge(1, 2);

        g.RemoveNode(3);
        CHECK(printed(g) == "a: \nb: c \nc: \n");
    }
    SECTION("removing the only node") {
        DirectedGraph<char> g;
        g.AddNode('x');
        g.AddEdge(0, 0);
        g.RemoveNode(0);
        CHECK(g.Empty());
    }
}

TEST_CASE("Copies are independent of the original", "[node_graph]") {
    DirectedGraph<std::string> a;
    a.AddNode("x"); a.AddNode("y");
    a.AddEdge(0, 1);

    DirectedGraph<std::string> b(a);
    b[0].Val() = "changed";
    b.AddEdge(1, 0);

    CHECK(a[0].Val() == "x");
    CHECK(edges_of(a, 1).empty());

    DirectedGraph<std::string> c;
    c = a;
    CHECK(printed(c) == printed(a));
}

TEST_CASE("Moved-from graphs are empty and reusable", "[node_graph]") {
    DirectedGraph<int> a;
    a.AddNode(1); a.AddNode(2);

    DirectedGraph<int> b(std::move(a));
    CHECK(b.Size() == 2);
    CHECK(a.Empty());   // NOLINT(bugprone-use-after-move): checking the documented state

    a.AddNode(7);
    CHECK(a[0].Val() == 7);
}

TEMPLATE_TEST_CASE_SIG("Stateful allocators: no leaks and nothing freed by the wrong arena",
                       "[node_graph][allocator]", ((bool Propagate), Propagate), false, true) {
    using kc::test::AllocLog;
    using Alloc = kc::test::TrackingAlloc<std::string, Propagate>;
    using G = DirectedGraph<std::string, Alloc>;

    AllocLog log;
    {
        G a{Alloc(1, log)}, b{Alloc(2, log)};
        for (int i = 0; i < 6; i++) {
            a.AddNode(std::string(30, static_cast<char>('a' + i)));
            b.AddNode(std::string(30, static_cast<char>('p' + i)));
        }
        a.AddEdge(0, 1);
        b.AddEdge(2, 3);

        G c(a);                     // copy
        G d(a, Alloc(3, log));      // copy into another arena
        G e(std::move(d), Alloc(4, log));   // move into a different arena: element by element
        c = b;                      // copy assignment
        a = std::move(b);           // move assignment across arenas

        G f{a.GetAllocator()};      // swap is only valid between equal allocators
        f.AddNode("swapped");
        swap(a, f);
        CHECK(a[0].Val() == "swapped");
        CHECK(e.Size() == 6);
    }
    CHECK(log.live.empty());
    CHECK(log.wrong_arena_frees == 0);
}

TEST_CASE("A throwing move during reallocation leaks nothing", "[node_graph][exceptions]") {
    using kc::test::ThrowOnMove;
    {
        DirectedGraph<ThrowOnMove> g;
        for (int i = 0; i < 4; i++) g.AddNode(i);
        const int before = ThrowOnMove::live;

        ThrowOnMove::moves_before_throw = 1;   // the 2nd node moved during Relocate throws
        CHECK_THROWS(g.AddNode(99));
        ThrowOnMove::moves_before_throw = -1;

        CHECK(ThrowOnMove::live == before);
    }
    CHECK(ThrowOnMove::live == 0);
}
