#pragma once
#include <cstddef>
#include <memory>
#include <utility>

namespace storage {
// Динамический массив: ёмкость удваивается, память освобождается автоматически.
template<class T>
class ArrayList {
private:
    std::unique_ptr<T[]> items;
    std::size_t count = 0;
    std::size_t capacity = 0;

public:
    ArrayList() = default;

    ArrayList(const ArrayList& other) {
        reserve(other.count);
        for (const T& item : other) {
            push_back(item);
        }
    }

    ArrayList(ArrayList&& other) noexcept
        : items(std::move(other.items)), count(other.count), capacity(other.capacity) {
        other.count = 0;
        other.capacity = 0;
    }

    ArrayList& operator=(ArrayList other) noexcept {
        std::swap(items, other.items);
        std::swap(count, other.count);
        std::swap(capacity, other.capacity);
        return *this;
    }

    void reserve(std::size_t required) {
        if (required <= capacity) {
            return;
        }
        std::unique_ptr<T[]> replacement(new T[required]{});
        for (std::size_t i = 0; i < count; ++i) {
            replacement[i] = std::move(items[i]);
        }
        items = std::move(replacement);
        capacity = required;
    }

    void push_back(const T& value) {
        if (count == capacity) {
            if (capacity == 0) {
                reserve(1);
            } else {
                reserve(capacity * 2);
            }
        }
        items[count] = value;
        count++;
    }

    std::size_t size() const { return count; }
    bool empty() const { return count == 0; }
    T& operator[](std::size_t index) { return items[index]; }
    const T& operator[](std::size_t index) const { return items[index]; }
    T* begin() { return items.get(); }
    T* end() { return count ? items.get() + count : items.get(); }
    const T* begin() const { return items.get(); }
    const T* end() const { return count ? items.get() + count : items.get(); }
};
} // namespace storage
