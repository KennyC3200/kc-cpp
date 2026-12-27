#pragma once

#include <cstddef>
#include <cstring>
#include <format>
#include <stdexcept>
#include <span>
#include <cstdint>
#include <string>
#include <algorithm>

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
    using Iterator = std::int64_t*;
    using ConstIterator = const std::int64_t*;

    SizesAndStrides() {
        SizeAt(0) = 0;
        StrideAt(0) = 1;
    }

    std::int64_t& SizeAt(std::size_t size_index) noexcept {
        AssertIndex(size_index);
        return m_storage[size_index];
    }

    std::int64_t SizeAt(std::size_t size_index) const noexcept {
        AssertIndex(size_index);
        return m_storage[size_index];
    }

    std::int64_t& SizeAtUnchecked(std::size_t size_index) noexcept {
        return m_storage[size_index];
    }

    std::int64_t SizeAtUnchecked(std::size_t size_index) const noexcept {
        return m_storage[size_index];
    }

    std::int64_t& StrideAt(std::size_t stride_index) noexcept {
        AssertIndex(stride_index);
        return m_storage[stride_index + TENSOR_MAX_RANK];
    }

    std::int64_t StrideAt(std::size_t stride_index) const noexcept {
        AssertIndex(stride_index);
        return m_storage[stride_index + TENSOR_MAX_RANK];
    }

    std::int64_t& StrideAtUnchecked(std::size_t stride_index) noexcept {
        return m_storage[stride_index + TENSOR_MAX_RANK];
    }

    std::int64_t StrideAtUnchecked(std::size_t stride_index) const noexcept {
        return m_storage[stride_index + TENSOR_MAX_RANK];
    }

    std::size_t Rank() const noexcept { return m_rank; }
    Iterator SizesBegin() noexcept { return &m_storage[0]; }
    Iterator StridesBegin() noexcept { return &m_storage[TENSOR_MAX_RANK]; }
    ConstIterator SizesBegin() const noexcept { return &m_storage[0]; }
    ConstIterator SizesEnd() const noexcept { return &m_storage[m_rank]; }
    ConstIterator StridesBegin() const noexcept { return &m_storage[TENSOR_MAX_RANK]; }
    ConstIterator StridesEnd() const noexcept { return &m_storage[m_rank + TENSOR_MAX_RANK]; }

    void SetSizes(std::span<const std::int64_t> sizes) {
        Assert(sizes.size() <= TENSOR_MAX_RANK,
            "Rank of sizes {} exceeds max rank {}", sizes.size(), TENSOR_MAX_RANK);
        Resize(sizes.size());
        std::copy(sizes.begin(), sizes.end(), SizesBegin());
    }

    void SetStrides(std::span<const std::int64_t> strides) {
        Assert(
            strides.size() == Rank(),
            "Strides size {} doesn't equal rank {}", strides.size(), m_rank);
        std::copy(strides.begin(), strides.end(), StridesBegin());
    }

    void Resize(std::size_t rank) noexcept {
        if (rank == m_rank) return;

        AssertRank(rank);

        std::size_t rank_diff = rank > m_rank ? rank - m_rank : m_rank - rank;
        std::size_t bytes_to_zero = rank_diff * sizeof(m_storage[0]);

        // Grow vs shrink
        if (rank > m_rank) {
            memset(&m_storage[m_rank], 0, bytes_to_zero);
            memset(&m_storage[m_rank + TENSOR_MAX_RANK], 0, bytes_to_zero);
        } else {
            memset(&m_storage[rank], 0, bytes_to_zero);
            memset(&m_storage[rank + TENSOR_MAX_RANK], 0, bytes_to_zero);
        }

        m_rank = rank;
    }

private:
    std::size_t m_rank{1};
    std::int64_t m_storage[TENSOR_MAX_RANK * 2]{};

    void AssertIndex(std::size_t index) const {
        Assert(index < m_rank, "Index {} out of range for rank {}", index, m_rank);
    }

    void AssertRank(std::size_t rank) const {
        Assert(rank <= TENSOR_MAX_RANK, "Rank {} out of range {}", rank, TENSOR_MAX_RANK);
    }
};

}
