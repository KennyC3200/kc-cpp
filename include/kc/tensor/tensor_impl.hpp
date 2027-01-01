#pragma once

#include "storage.hpp"
#include "sizes_and_strides.hpp"
#include <memory>
#include <cstddef>

namespace kc {

template <typename T>
class TensorImpl {
public:
    TensorImpl() = delete;

    explicit TensorImpl(IntArrayRef sizes) {
        m_sizes_and_strides.SetSizes(sizes);
        RestrideContiguous();
        RefreshNumel();
        m_storage = std::make_shared<Storage<T>>(m_numel);
    }

    TensorImpl(
        std::shared_ptr<Storage<T>> storage,
        IntArrayRef sizes,
        IntArrayRef strides,
        std::size_t storage_offset)
        : m_storage(storage)
        , m_storage_offset(storage_offset)
    {
        SetSizesAndStrides(sizes, strides);
        RefreshNumel();
        RefreshContiguous();
    }

    TensorImpl(const TensorImpl&) = delete;
    TensorImpl& operator=(const TensorImpl&) = delete;
    ~TensorImpl() = default;

    void SetSizesAndStrides(
        IntArrayRef sizes,
        IntArrayRef strides) noexcept
    {
        Assert(sizes.size() == strides.size(),
            "Rank of sizes {} must match rank of strides {}", sizes.size(), strides.size());

        m_sizes_and_strides.SetSizes(sizes);
        m_sizes_and_strides.SetStrides(strides);

        RefreshNumel();
        RefreshContiguous();
    }

    std::int64_t& SizeAt(std::size_t size_index) noexcept {
        return m_sizes_and_strides.SizeAt(size_index);
    }

    std::int64_t& StrideAt(std::size_t stride_index) noexcept {
        return m_sizes_and_strides.StrideAt(stride_index);
    }

    IntArrayRef Sizes() {
        return IntArrayRef(
            m_sizes_and_strides.SizesBegin(),
            m_sizes_and_strides.SizesEnd());
    }

    IntArrayRef Strides() {
        return IntArrayRef(
            m_sizes_and_strides.StridesBegin(),
            m_sizes_and_strides.StridesEnd());
    }

    std::size_t Rank() const noexcept {
        return m_sizes_and_strides.Rank();
    }

    void RestrideContiguous() noexcept {
        std::int64_t stride = 1;
        for (std::size_t i = Rank(); i-- > 0;) {
            m_sizes_and_strides.StrideAt(i) = stride;

            // Need this in case the dimension = 0
            stride *= std::max<std::int64_t>(SizeAt(i), 1);
        }

        m_contiguous = true;
    }

    std::size_t Numel() const noexcept {
        return m_numel;
    }

    bool IsContiguous() const noexcept {
        return m_contiguous;
    }

    T* Data() noexcept {
        return m_storage->Data() + m_storage_offset;
    }

    const T* Data() const noexcept {
        return m_storage->Data() + m_storage_offset;
    }

    const std::shared_ptr<Storage<T>>& GetStorage() const noexcept {
        return m_storage;
    }

    std::size_t StorageOffset() const noexcept {
        return m_storage_offset;
    }

    std::int64_t LinearOffset(IntArrayRef index) const {
        Assert(index.size() == Rank(), "Index size {} doesn't equal rank {}", index.size(), Rank());

        std::size_t x = 0;
        for (std::size_t i = 0; i < index.size(); i++) {
            x += index[i] * m_sizes_and_strides.StrideAtUnchecked(i);
        }
        return x;
    }

    std::int64_t LinearOffsetUnchecked(IntArrayRef index) const {
        std::size_t x = 0;
        for (std::size_t i = 0; i < index.size(); i++) {
            x += index[i] * m_sizes_and_strides.StrideAtUnchecked(i);
        }
        return x;
    }

private:
    std::shared_ptr<Storage<T>> m_storage;
    std::size_t m_storage_offset = 0; // Where the view starts inside the storage

    SizesAndStrides m_sizes_and_strides;

    // Cache num of elements and if the tensor is contiguous
    std::size_t m_numel = 0;
    bool m_contiguous = false;

    void RefreshNumel() noexcept {
        m_numel = 1;
        for (std::int64_t size : Sizes()) {
            if (size == 0) { m_numel = 0; return; }
            m_numel *= size;
        }
    }

    void RefreshContiguous() noexcept {
        if (m_numel == 0) m_contiguous = true;
        std::int64_t expected_stride = 1;
        for (std::size_t i = Rank(); i-- > 0;) {
            std::int64_t size = m_sizes_and_strides.SizeAt(i);
            if (size == 1) continue;
            if (StrideAt(i) != expected_stride) { m_contiguous = false; return; }
            expected_stride *= size;
        }
        m_contiguous = true;
    }

};

}
