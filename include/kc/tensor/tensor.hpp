#pragma once

#include "tensor_impl.hpp"
#include <memory>
#include <span>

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

    static Tensor Empty(std::span<const std::int64_t> sizes) {
        TensorImpl<T> impl(sizes);
        Tensor<T> tensor(impl);
        return tensor;
    }

    static Tensor Zeros(std::span<const std::int64_t> sizes) {
        TensorImpl<T> impl(sizes);
        Tensor<T> tensor(impl);
        return tensor;
    }

private:
    std::shared_ptr<TensorImpl<T>> m_impl;

    explicit Tensor(std::shared_ptr<TensorImpl<T>> impl): m_impl(impl) {}
};

}
