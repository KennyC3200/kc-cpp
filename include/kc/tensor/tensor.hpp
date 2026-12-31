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
};

}
