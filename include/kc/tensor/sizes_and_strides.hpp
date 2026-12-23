#pragma once

#include <cstddef>
#include <format>
#include <stdexcept>

namespace kc {

template <typename... Args>
void Assert(bool condition, std::format_string<Args...> fmt, Args&&... args) {
    if (!condition) {
        std::string msg = std::format(fmt, std::forward<Args>(args)...);
        throw std::runtime_error(msg);
    }
}

constexpr std::size_t TENSOR_MAX_RANK = 3;

class SizesAndStrides {
public:
    SizesAndStrides() {
        SizeAt(0) = 0;
        StrideAt(0) = 1;
    }

    std::size_t& SizeAt(std::size_t size_index) noexcept {
        AssertIndex(size_index);
        return m_storage[size_index];
    }

    std::size_t& StrideAt(std::size_t stride_index) noexcept {
        AssertIndex(stride_index);
        return m_storage[stride_index + TENSOR_MAX_RANK];
    }

private:
    std::size_t m_rank{1};
    std::size_t m_storage[TENSOR_MAX_RANK * 2]{};

    void AssertIndex(std::size_t index) const {
        Assert(index < m_rank, "Index {} out of range for rank {}", index, m_rank);
    }

    void AssertRank(std::size_t rank) const {
        Assert(rank < m_rank, "Rank {} out of range {}", rank, TENSOR_MAX_RANK);
    }
};

}
