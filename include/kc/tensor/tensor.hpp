#pragma once

#include "tensor_impl.hpp"
#include <memory>
#include <span>
#include <vector>

namespace kc {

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

    std::span<const std::int64_t> Sizes() {
        return m_impl->Sizes();
    }

    std::span<const std::int64_t> Strides() {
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

    static Tensor Empty(std::span<const std::int64_t> sizes) {
        return Tensor<T>(std::make_shared<TensorImpl<T>>(sizes));
    }

    static Tensor Zeros(std::span<const std::int64_t> sizes) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(T{0});
        return tensor;
    }

    static Tensor Ones(std::span<const std::int64_t> sizes) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(T{1});
        return tensor;
    }

    static Tensor Full(std::span<const std::int64_t> sizes, const T& value) {
        Tensor tensor = Empty(sizes);
        tensor.Fill(value);
        return tensor;
    }

    // The input vector is read in row-major order
    static Tensor FromVector(const std::vector<T>& data, std::vector<std::int64_t> sizes) {
        Tensor tensor = Empty(sizes);
        Assert(
            tensor.Numel() == data.size(),
            "FromVector: data has {} elements while sizes requires {} elements",
            data.size(), tensor.Numel());
        Assert(tensor.IsContiguous(), "FromVector: created tensor is not contiguous");
        std::copy(data.begin(), data.end(), tensor.Data());
        return tensor;
    }

private:
    std::shared_ptr<TensorImpl<T>> m_impl;

    explicit Tensor(std::shared_ptr<TensorImpl<T>> impl): m_impl(impl) {}

    template <typename F>
    void ForEachIndex(std::span<const int64_t> sizes, F&& f) {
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
