#include <kc/algorithm/topological_sort.hpp>
#include <kc/graph/node_graph.hpp>
#include <kc/memory/stack_arena.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

namespace {
using Graph = kc::DirectedGraph<int>;

// The example graph from DSA/cpp/sort/test.cpp
Graph make_graph() {
    Graph g;
    for (int i = 0; i < 8; i++) g.AddNode(i);
    g.AddEdge(5, 0);
    g.AddEdge(5, 2);
    g.AddEdge(4, 0);
    g.AddEdge(4, 1);
    g.AddEdge(2, 3);
    g.AddEdge(3, 1);
    return g;
}

// Independent check: every edge u -> v must have u before v in `order`
template <typename List>
bool respects_edges(const Graph& g, const List& order) {
    std::vector<std::size_t> position(g.Size());
    for (std::size_t i = 0; i < order.size(); i++)
        position[static_cast<std::size_t>(order[i])] = i;
    for (std::size_t u = 0; u < g.Size(); u++)
        for (std::size_t v : g[u].Edges())
            if (position[v] < position[u]) return false;
    return true;
}
}

TEST_CASE("Topological sorts respect every edge", "[topological_sort]") {
    Graph g = make_graph();
    kc::TopoSort<Graph> topo(g);

    SECTION("Kahn's algorithm (BFS)") {
        auto order = topo.SortBFS();
        REQUIRE(order.size() == g.Size());
        CHECK(respects_edges(g, order));
        CHECK(kc::TopoSort<Graph>::Sorted(g, order));
    }
    SECTION("recursive DFS") {
        auto order = topo.SortDFS();
        REQUIRE(order.size() == g.Size());
        CHECK(respects_edges(g, order));
        CHECK(kc::TopoSort<Graph>::Sorted(g, order));
    }
    SECTION("iterative DFS") {
        auto order = topo.SortDFSIteratively();
        REQUIRE(order.size() == g.Size());
        CHECK(respects_edges(g, order));
        CHECK(kc::TopoSort<Graph>::Sorted(g, order));
    }
}

TEST_CASE("Topological sort can use a stack arena for its scratch memory", "[topological_sort][arena]") {
    constexpr std::size_t kBytes = 4096;
    using Topo = kc::TopoSort<Graph, kc::short_alloc<int, kBytes>>;

    Topo::allocator_type::arena_type arena;
    Graph g = make_graph();
    Topo topo(g, arena);

    auto order = topo.SortBFS();
    CHECK(order.size() == g.Size());
    CHECK(respects_edges(g, order));
    CHECK(Topo::Sorted(g, order, arena));
}
