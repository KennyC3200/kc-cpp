// A binary CompleteTree allocated from a stack arena, drawn with Print()

#include <kc/graph/complete_tree.hpp>
#include <kc/memory/stack_arena.hpp>

constexpr std::size_t arena_bytes = 1024;

template <class T, std::size_t BufferSize = arena_bytes>
using Tree = kc::CompleteTree<T, kc::short_alloc<T, BufferSize>, 2>;
using BinaryTree = Tree<int>;

int main() {
    BinaryTree::allocator_type::arena_type arena;
    BinaryTree tree(arena);

    for (int i = 0; i < 12; i++) tree.push_back(i);
    tree.Print();
}
