#pragma once

#include "storage.hpp"
#include "sizes_and_strides.hpp"
#include <memory>
#include <cstddef>

namespace kc {

template <typename T>
class TensorImpl {
    std::shared_ptr<Storage<T>> m_storage;
    std::size_t m_storage_offset = 0; // Where the view starts inside the storage

    SizesAndStrides m_sizes_and_strides;

    // Cache num of elements and if the tensor is contiguous
    std::size_t m_numel = 0;
    bool m_contiguous = false;

public:
};

}
