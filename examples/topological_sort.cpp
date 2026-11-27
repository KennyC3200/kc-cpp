// Three topological sorts of the same DAG, using a stack arena for scratch memory

#include <kc/algorithm/topological_sort.hpp>
#include <kc/graph/node_graph.hpp>
#include <kc/memory/stack_arena.hpp>

#include <iostream>

constexpr std::size_t arena_bytes = 4096;
constexpr std::size_t node_count = 8;

int main() {
    using Graph = kc::DirectedGraph<int>;
    using Topo = kc::TopoSort<Graph, kc::short_alloc<int, arena_bytes>>;

    Topo::allocator_type::arena_type arena;

    Graph graph;
    for (std::size_t i = 0; i < node_count; i++) graph.AddNode(static_cast<int>(i));

    graph.AddEdge(5, 0);
    graph.AddEdge(5, 2);
    graph.AddEdge(4, 0);
    graph.AddEdge(4, 1);
    graph.AddEdge(2, 3);
    graph.AddEdge(3, 1);
    graph.Print();

    Topo topo(graph, arena);

    auto bfs = topo.SortBFS();
    std::cout << "BFS:           ";
    Topo::PrintList(bfs);

    auto dfs = topo.SortDFS();
    std::cout << "DFS:           ";
    Topo::PrintList(dfs);

    auto dfs_iter = topo.SortDFSIteratively();
    std::cout << "DFS iterative: ";
    Topo::PrintList(dfs_iter);

    std::cout << "all valid: " << std::boolalpha
              << (Topo::Sorted(graph, bfs, arena) && Topo::Sorted(graph, dfs, arena) &&
                  Topo::Sorted(graph, dfs_iter, arena))
              << '\n';
}
