#pragma once

#include <memory>
#include <algorithm>

namespace kc {

template <typename T>
class Storage {
public:
    explicit Storage(std::size_t size) : m_size(size) {
        m_data = std::make_unique_for_overwrite<T[]>(size);
    }

    // Fills the m_data with val
    Storage(std::size_t size, const T& val) : m_size(size) {
        m_data = std::make_unique_for_overwrite<T[]>(size);
        std::fill_n(m_data.get(), size, val);
    }

    ~Storage() = default;

    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&&) noexcept = default;
    Storage& operator=(Storage&&) noexcept = default;

    T* Data() noexcept { return m_data.get(); }
    const T* Data() const noexcept { return m_data.get(); }
    std::size_t Size() const noexcept { return m_size; };

private:
    std::unique_ptr<T[]> m_data;
    std::size_t m_size;
};

}
