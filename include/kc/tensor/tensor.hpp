#pragma once

#include "tensor_impl.hpp"
#include <memory>
#include <vector>
#include <cmath>
#include <type_traits>
#include <concepts>
#include <format>
#include <array>
#include <stdexcept>
#include <utility>
#include <algorithm>
#include <optional>

namespace kc {

template <typename T>
concept StrictNumeric =
    (std::integral<T> || std::floating_point<T>)
    && !std::same_as<std::remove_cv_t<T>, bool>
    && !std::same_as<std::remove_cv_t<T>, char>;

template <typename T>
class Tensor {
public:
    Tensor() = default;
    Tensor(const Tensor&) = default;
    Tensor& operator=(const Tensor&) = default;
    Tensor(Tensor&&) = default;
    Tensor& operator=(Tensor&&) = default;
    ~Tensor() = default;

    bool Defined() const noexcept {
        return m_impl != nullptr;
    }

    std::int64_t& SizeAt(std::size_t size_index) noexcept {
        return m_impl->SizeAt(size_index);
    }

    std::int64_t& StrideAt(std::size_t stride_index) noexcept {
        return m_impl->StrideAt(stride_index);
    }

    IntArrayRef Sizes() {
        return m_impl->Sizes();
    }

    IntArrayRef Strides() {
        return m_impl->Strides();
    }

    std::size_t Rank() const noexcept {
        return m_impl->Rank();
    }

    std::size_t Numel() const noexcept {
        return m_impl->Numel();
    }

    bool IsContiguous() const noexcept {
        return m_impl->IsContiguous();
    }

    T* Data() noexcept {
        return m_impl->Data();
    }

    Tensor& Fill(const T& value) {
        T* data = Data();

        if (IsContiguous()) {
            std::fill_n(data, Numel(), value);
            return *this;
        }

        auto strides = m_impl->Strides();
        ForEachIndex(Sizes(), [&](const std::vector<int64_t>& index) {
            std::size_t offset = m_impl->LinearOffset(index);
            data[offset] = value;
        });

        return *this;
    }

    static Tensor Empty(IntArrayRef sizes) {
        return Tensor<T>(std::make_shared<TensorImpl<T>>(sizes));
    }

    static Tensor Zeros(IntArrayRef sizes) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(T{0});
        return tensor;
    }

    static Tensor Ones(IntArrayRef sizes) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(T{1});
        return tensor;
    }

    static Tensor Full(IntArrayRef sizes, const T& value) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(value);
        return tensor;
    }

    // The input vector is read in row-major order
    static Tensor FromVector(ArrayRef<T> data, IntArrayRef sizes) {
        Tensor tensor = Empty(sizes);
        Assert(
            tensor.Numel() == data.size(),
            "FromVector: data has {} elements while sizes requires {} elements",
            data.size(), tensor.Numel());
        Assert(tensor.IsContiguous(), "FromVector: created tensor is not contiguous");
        std::copy(data.begin(), data.end(), tensor.Data());
        return tensor;
    }

    static Tensor Arange(T n) {
        if constexpr(std::is_signed_v<T>) Assert(n >= T{0}, "Arange: n = {} must be >=0", n);

        std::int64_t N = static_cast<std::int64_t>(std::ceil(n));

        Tensor tensor = Empty({N});
        T* data = tensor.Data();
        for (std::int64_t i = 0; i < N; i++) {
            data[i] = static_cast<T>(i);
        }
        return tensor;
    }

    static Tensor Arange(T start, T end, T step) {
        if constexpr(std::is_signed_v<T>) {
            Assert(step != T{0}, "Arange: step must be non-zero");
            Assert(step > T{0} ? end >= start : end <= start,
                "Arange: start = {}, end = {}, doesn't work for step = {}", start, end, step);
        }

        double span = static_cast<double>(end) - static_cast<double>(start);
        std::int64_t N = static_cast<std::int64_t>(std::ceil(span / static_cast<double>(step)));

        Tensor tensor = Empty({N});
        T* data = tensor.Data();
        for (std::int64_t i = 0; i < N; i++) {
            data[i] = static_cast<T>(start + i * step);
        }
        return tensor;
    }

    static Tensor Eye(std::int64_t n) {
        Assert(n >= 0, "Eye: n = {} cannot be negative", n);
        Tensor tensor = Zeros({n, n});
        T* data = tensor.Data();
        for (std::int64_t i = 0; i < n; i++) {
            data[tensor.m_impl->LinearOffsetUnchecked({i, i})] = T{1};
        }
        return tensor;
    }

    bool SharesStorageWith(const Tensor& other) const {
        return Defined() && other.Defined() && m_impl->GetStorage() == other.m_impl->GetStorage();
    }

    template <std::integral... Index>
    T& operator()(Index... index) const {
        static_assert(sizeof...(Index) <= TENSOR_MAX_RANK, "operator(): too many indices");
        Assert(
            sizeof...(Index) == m_impl->Rank(),
            "operator(): number of indices doesn't match rank of tensor");

        const std::array<std::int64_t, sizeof...(Index)> idx {static_cast<std::int64_t>(index)...};
        return m_impl->Data()[m_impl->LinearOffsetUnchecked(idx)];
    }

    T& At(IntArrayRef index) const {
        Assert(
            index.size() == m_impl->Rank(),
            "At: received {} indices for tensor of rank {}", index.size(), m_impl->Rank());

        // Check bounds for indices
        for (std::size_t i = 0; i < index.size(); i++) {
            const std::int64_t size = m_impl->SizeAt(i);
            if (index[i] < 0 || index[i] >= size) {
                throw std::out_of_range(
                    std::format(
                        "At: index {} is out of range for dim {} with size {}",
                        index[i], i, size));
            }
        }

        return m_impl->Data()[m_impl->LinearOffsetUnchecked(index)];
    }

    T Item() const {
        Assert(m_impl->Numel() == 1, "Item: has {} elements, expected 1", m_impl->Numel());
        return m_impl->Data()[0];
    }

    Tensor View(IntArrayRef sizes) const {
    }

    Tensor Reshape(IntArrayRef sizes) const {
    }

    Tensor Transpose(std::int64_t dim0, std::int64_t dim1) const {
        auto rank = m_impl->Rank();
        Assert(
            dim0 >= 0 && dim0 < static_cast<std::int64_t>(rank)
            && dim1 >= 0 && dim1 < static_cast<std::int64_t>(rank),
            "Transpose: dims ({}, {}) out of range for rank {}", dim0, dim1, rank);

        std::array<std::int64_t, TENSOR_MAX_RANK> sizes{}, strides{};
        std::ranges::copy(m_impl->Sizes(), sizes.begin());
        std::ranges::copy(m_impl->Strides(), strides.begin());
        std::swap(sizes[dim0], sizes[dim1]);
        std::swap(strides[dim0], strides[dim1]);

        return Tensor(std::make_shared<TensorImpl<T>>(
            m_impl->GetStorage(),
            IntArrayRef(sizes.data(), rank), IntArrayRef(strides.data(), rank),
            m_impl->StorageOffset()));
    }

private:
    std::shared_ptr<TensorImpl<T>> m_impl;

    explicit Tensor(std::shared_ptr<TensorImpl<T>> impl): m_impl(impl) {}

    // Iterate through each index (kind of like a counter in hardware), and each index iterates up
    // up to max of dim at corresponding index position
    template <typename F>
    void ForEachIndex(IntArrayRef sizes, F&& f) {
        for (const int64_t s : sizes) {
            if (s == 0) return;
        }

        std::vector<int64_t> index(sizes.size(), 0);
        while (true) {
            f(static_cast<const std::vector<int64_t>&>(index));

            std::int64_t i = static_cast<std::int64_t>(index.size()) - 1;
            for (; i >= 0; i--) {
                if (++index[i] >= sizes[i]) {
                    index[i] = 0;
                } else {
                    break;
                }
            }

            // Carried past dim 0, so we are done
            if (i < 0) return;
        }
    }

    static std::optional<std::vector<std::int64_t>> ComputeStrides(
        IntArrayRef old_sizes,
        IntArrayRef old_strides,
        IntArrayRef new_sizes)
    {
        std::vector<std::int64_t> new_strides(new_sizes.size(), 1);
        if (old_sizes.empty()) return new_strides;

        std::int64_t numel = 1;
        for (auto size : old_sizes) numel *= size;
        if (numel == 0) {
            if (old_sizes == new_sizes) return std::vector(old_strides.begin(), old_strides.end());
            for (std::int64_t i = static_cast<std::int64_t>(new_sizes.size()) - 1; i-- > 0;) {
                new_strides[i] = new_strides[i + 1] * std::max<std::int64_t>(new_sizes[i + 1], 1);
            }
            return new_strides;
        }

        std::int64_t chunk_base_stride = old_strides.back();
        std::int64_t tensor_numel = 1, view_numel = 1;
        std::int64_t view_d = static_cast<std::int64_t>(new_sizes.size()) - 1;
        for (
            std::int64_t tensor_d = static_cast<std::int64_t>(old_sizes.size()) - 1;
            tensor_d >= 0; tensor_d--)
        {
            tensor_numel *= old_sizes[tensor_d];

            // If the chunk can be extended,
            // Requiring the new chunk's stride to work with the tensor_numel and chunk_base_stride
            if (tensor_d != 0 &&
                (old_sizes[tensor_d - 1] == 1 ||
                old_strides[tensor_d - 1] == tensor_numel * chunk_base_stride)) continue;

            while (view_d >= 0 && (view_numel < tensor_numel || new_sizes[view_d] == 1)) {
                new_strides[view_d] = view_numel * chunk_base_stride;
                view_numel *= new_sizes[view_d];
                view_d--;
            }

            if (view_numel != tensor_numel) return std::nullopt;

            if (tensor_d > 0) {
                chunk_base_stride = old_strides[tensor_d - 1];
                tensor_numel = view_numel = 1;
            }
        }

        if (view_d != -1) return std::nullopt;
        return new_strides;
    }
};

}
