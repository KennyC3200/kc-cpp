// Max-heaps and min-heaps on std::vector, CompleteTree and a stack arena

#include <kc/heap/heap.hpp>
#include <kc/graph/complete_tree.hpp>
#include <kc/memory/stack_arena.hpp>

#include <functional>
#include <iostream>
#include <vector>

template <typename H>
void drain(H& heap) {
    std::cout << "pop order:";
    while (!heap.empty()) {
        std::cout << ' ' << heap.top();
        heap.pop();
    }
    std::cout << "\n\n";
}

int main() {
    std::cout << "Max-heap (std::vector)\n";
    kc::Heap<float> max_heap;
    for (float v : {3.5f, 10.f, 1.f, 7.25f, 9.f, 2.f, 8.f}) max_heap.push(v);
    max_heap.print();
    drain(max_heap);

    std::cout << "Min-heap (std::vector, std::greater)\n";
    kc::Heap<int, std::vector<int>, std::greater<int>> min_heap;
    for (int v : {5, 3, 8, 1, 9, 2}) min_heap.push(v);
    min_heap.print();
    drain(min_heap);

    std::cout << "3-ary max-heap (CompleteTree)\n";
    kc::Heap<int, kc::CompleteTree<int, std::allocator<int>, 3>> tree_heap;
    for (int v : {4, 12, 7, 1, 15, 9, 3, 11}) tree_heap.push(v);
    tree_heap.print();
    drain(tree_heap);

    std::cout << "Max-heap in a stack arena\n";
    using Alloc = kc::short_alloc<int, 4096>;
    using Tree  = kc::CompleteTree<int, Alloc>;
    Alloc::arena_type arena;                                   // declared before the heap
    kc::Heap<int, Tree> arena_heap(std::less<int>{}, Tree(arena));
    for (int v : {5, 12, 3, 9, 1, 7, 10}) arena_heap.push(v);
    arena_heap.print();
    std::cout << "arena used: " << arena.used() << " / " << arena.size() << " bytes\n";
    drain(arena_heap);
}
