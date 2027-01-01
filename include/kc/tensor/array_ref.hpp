#pragma once

// We would use std::span<T>, but it doesn't have a constructor for std::initializer_list<T>
// This means that every method we write with std::span<T> would need an overload with
// std::initializer_list<T>
// Therefore, we create our own ArrayRef<T>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <initializer_list>
#include <utility>

namespace kc {

template <typename T>
class ArrayRef {
public:
    using value_type = T;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using reference = value_type&;
    using const_reference = const value_type&;
    using iterator = const_pointer;
    using const_iterator = const_pointer;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;

    // Construct an empty ArrayRef
    ArrayRef() = default;

    // Construct an ArrayRef from a pointer and a length
    constexpr ArrayRef(const T* data, std::size_t length): m_data(data), m_size(length) {}

    // Construct an ArrayRef from a range
    constexpr ArrayRef(const T* begin, const T* end): m_data(begin), m_size(end - begin) {}

    // Construct an ArrayRef from a type that has a data() method that returns a pointer
    // convertible to const T*. This allows it to construct from std::vector<T>.
    template <typename C> requires
    // Evaluates to true or false at compile time checking whether statements inside {...}
    // are well-formed
        requires(const C &v) {
            // Use SFINAE to test substition for data() and size() methods on dummy parameter v
            v.data();
            v.size();
        }
        && std::is_convertible_v<decltype(std::declval<const C&>().data()) *, const T* const*>
        && std::integral<decltype(std::declval<const C&>().size())>
    constexpr ArrayRef(const C& v): m_data(v.data()), m_size(v.size()) {}

    // Construct from a C array
    template <std::size_t N>
    constexpr ArrayRef(const T(&arr)[N]): m_data(arr), m_size(N) {}

    constexpr ArrayRef(std::initializer_list<T> vec)
        : m_data(vec.begin()), m_size(vec.end() - vec.begin()) {}

    constexpr const_reference front() const noexcept {
        return m_data[0];
    }

    constexpr const_reference back() const noexcept {
        return m_data[m_size - 1];
    }

    constexpr iterator begin() const noexcept {
        return m_data;
    }

    constexpr iterator end() const noexcept {
        return m_data + m_size;
    }

    constexpr bool empty() const noexcept {
        return m_size == 0;
    }

    constexpr const_pointer data() const noexcept {
        return m_data;
    }

    constexpr size_type size() const noexcept {
        return m_size;
    }

    constexpr const_reference operator[](size_type index) const {
        return m_data[index];
    }

    constexpr bool operator==(ArrayRef<T> other) const {
        if (m_size != other.m_size) return false;
        for (size_type i = 0; i < m_size; i++) {
            if (m_data[i] != other.m_data[i]) return false;
        }
        return true;
    }

    // Disallow accidental assignment from a temporary
    template <typename U>
    std::enable_if_t<std::is_same_v<U, T>, ArrayRef<T>>& operator=(U&& temp) = delete;

    // Disallow accidental assignment from a temporary
    ArrayRef& operator=(std::initializer_list<T>) = delete;

private:
    const_pointer m_data = nullptr;
    size_type m_size = 0;
};

using IntArrayRef = ArrayRef<std::int64_t>;

}
