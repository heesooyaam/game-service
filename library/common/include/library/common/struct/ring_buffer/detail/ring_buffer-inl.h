#ifndef LIBRARY_RING_BUFFER_H
#error "Direct inclusion of this file is not allowed, include ring_buffer.h"
// For the sake of sane code completion.
#include <library/common/struct/ring_buffer/ring_buffer.h>
#endif

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>

namespace NCommon::NStruct {

    // TBasicIterator

    template<typename T>
    template<bool IsConst>
    TRingBuffer<T>::TBasicIterator<IsConst>::TBasicIterator(
        TBufferReference buffer,
        difference_type index
    ) noexcept
        : data_(buffer.data_)
        , capacity_(buffer.capacity_)
        , head_(buffer.head_)
        , index_(index)
    {}

    template<typename T>
    template<bool IsConst>
    template<bool Enabled, typename>
    TRingBuffer<T>::TBasicIterator<IsConst>::TBasicIterator(
        const TBasicIterator<false>& other
    ) noexcept
        : data_(other.data_)
        , capacity_(other.capacity_)
        , head_(other.head_)
        , index_(other.index_)
    {}

    template<typename T>
    template<bool IsConst>
    template<bool Enabled, typename>
    TRingBuffer<T>::TBasicIterator<IsConst>::TBasicIterator(
        TBasicIterator<false>&& other
    ) noexcept
        : data_(other.data_)
        , capacity_(other.capacity_)
        , head_(other.head_)
        , index_(other.index_)
    {}

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>::reference
    TRingBuffer<T>::TBasicIterator<IsConst>::operator*() const noexcept {
        return data_[(head_ + static_cast<size_type>(index_)) % capacity_];
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>::pointer
    TRingBuffer<T>::TBasicIterator<IsConst>::operator->() const noexcept {
        return std::addressof(operator*());
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>::reference
    TRingBuffer<T>::TBasicIterator<IsConst>::operator[](
        difference_type delta
    ) const noexcept {
        return *(*this + delta);
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>&
    TRingBuffer<T>::TBasicIterator<IsConst>::operator++() noexcept {
        move_forward();
        return *this;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>
    TRingBuffer<T>::TBasicIterator<IsConst>::operator++(int) noexcept {
        TBasicIterator<IsConst> copy = *this;
        move_forward();
        return copy;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>&
    TRingBuffer<T>::TBasicIterator<IsConst>::operator--() noexcept {
        move_backward();
        return *this;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>
    TRingBuffer<T>::TBasicIterator<IsConst>::operator--(int) noexcept {
        TBasicIterator<IsConst> copy = *this;
        move_backward();
        return copy;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>&
    TRingBuffer<T>::TBasicIterator<IsConst>::operator+=(
        difference_type delta
    ) noexcept {
        move(delta);
        return *this;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>&
    TRingBuffer<T>::TBasicIterator<IsConst>::operator-=(
        difference_type delta
    ) noexcept {
        move(-delta);
        return *this;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>
    TRingBuffer<T>::TBasicIterator<IsConst>::operator+(
        difference_type delta
    ) const noexcept {
        TBasicIterator<IsConst> copy = *this;
        copy.move(delta);
        return copy;
    }

    template<typename T>
    template<bool IsConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>
    TRingBuffer<T>::TBasicIterator<IsConst>::operator-(
        difference_type delta
    ) const noexcept {
        TBasicIterator<IsConst> copy = *this;
        copy.move(-delta);
        return copy;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator==(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return data_ == other.data_ &&
                capacity_ == other.capacity_ &&
                head_ == other.head_ &&    
                index_ == other.index_;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator!=(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return !(*this == other);
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator<(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return index_ < other.index_;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator>(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return index_ > other.index_;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator<=(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return *this < other || *this == other;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    bool TRingBuffer<T>::TBasicIterator<IsConst>::operator>=(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return *this > other || *this == other;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    std::strong_ordering
    TRingBuffer<T>::TBasicIterator<IsConst>::operator<=>(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return index_ <=> other.index_;
    }

    template<typename T>
    template<bool IsConst>
    template<bool OtherConst>
    typename TRingBuffer<T>::template TBasicIterator<IsConst>::difference_type
    TRingBuffer<T>::TBasicIterator<IsConst>::operator-(
        const TBasicIterator<OtherConst>& other
    ) const noexcept {
        return index_ - other.index_;
    }

    template<typename T>
    template<bool IsConst>
    void TRingBuffer<T>::TBasicIterator<IsConst>::move_forward() noexcept {
        ++index_;
    }

    template<typename T>
    template<bool IsConst>
    void TRingBuffer<T>::TBasicIterator<IsConst>::move_backward() noexcept {
        --index_;
    }

    template<typename T>
    template<bool IsConst>
    void TRingBuffer<T>::TBasicIterator<IsConst>::move(
        difference_type delta
    ) noexcept {
        index_ += delta;
    }

    // TRingBuffer

    template<typename T>
    TRingBuffer<T>::TRingBuffer(
        std::initializer_list<value_type> init
    ) requires std::is_copy_constructible_v<value_type>
        : data_(allocate(init.size()))
        , capacity_(init.size())
        , size_(init.size())
        , head_(0)
    {
        try {
            std::uninitialized_copy(
                init.begin(),
                init.end(),
                data_
            );
        } catch (...) {
            deallocate(data_, capacity_);
            throw;
        }
    }

    template<typename T>
    TRingBuffer<T>::TRingBuffer(
        const TRingBuffer& other
    ) requires std::is_copy_constructible_v<value_type>
        : data_(allocate(other.capacity_))
        , capacity_(other.capacity_)
        , size_(other.size_)
        , head_(0)
    {
        try {
            std::uninitialized_copy(
                other.begin(),
                other.end(),
                data_
            );
        } catch (...) {
            deallocate(data_, capacity_);
            throw;
        }
    }

    template<typename T>
    TRingBuffer<T>::TRingBuffer(
        TRingBuffer&& other
    ) noexcept
        : data_(other.data_)
        , capacity_(other.capacity_)
        , size_(other.size_)
        , head_(other.head_)
    {
        other.reset();
    }

    template<typename T>
    TRingBuffer<T>&
    TRingBuffer<T>::operator=(
        const TRingBuffer& other
    ) requires std::is_copy_constructible_v<value_type> {
        if (this == std::addressof(other)) {
            return *this;
        }

        TRingBuffer copy(other);
        return operator=(std::move(copy));
    }

    template<typename T>
    TRingBuffer<T>&
    TRingBuffer<T>::operator=(
        TRingBuffer&& other
    ) noexcept {
        if (this == std::addressof(other)) {
            return *this;
        }

        clear();
        deallocate(data_, capacity_);

        data_ = other.data_;
        capacity_ = other.capacity_;
        size_ = other.size_;
        head_ = other.head_;

        other.reset();

        return *this;
    }

    template<typename T>
    TRingBuffer<T>::~TRingBuffer() {
        clear();
        deallocate(data_, capacity_);
    }

    template<typename T>
    typename TRingBuffer<T>::size_type
    TRingBuffer<T>::size() const noexcept {
        return size_;
    }

    template<typename T>
    typename TRingBuffer<T>::size_type
    TRingBuffer<T>::capacity() const noexcept {
        return capacity_;
    }

    template<typename T>
    bool TRingBuffer<T>::empty() const noexcept {
        return size() == 0;
    }

    template<typename T>
    void TRingBuffer<T>::resize(
        size_type count
    ) requires std::is_default_constructible_v<value_type> {
        if (count <= size_) {
            while (size_ > count) {
                pop_back();
            }

            return;
        }

        const size_type old_size = size_;

        if (count <= capacity_) {
            try {
                while (size_ < count) {
                    emplace_back();
                }
            } catch (...) {
                while (size_ > old_size) {
                    pop_back();
                }

                throw;
            }

            return;
        }

        pointer new_data = allocate(count);
        size_type constructed = 0;

        try {
            while (constructed < count - old_size) {
                std::construct_at(new_data + old_size + constructed);
                ++constructed;
            }

            relocate_elements(new_data);
        } catch (...) {
            std::destroy_n(new_data + old_size, constructed);
            deallocate(new_data, count);
            throw;
        }

        clear();
        deallocate(data_, capacity_);

        data_ = new_data;
        capacity_ = count;
        size_ = count;
    }

    template<typename T>
    void TRingBuffer<T>::resize(
        size_type count,
        const_reference value
    ) requires std::is_copy_constructible_v<value_type> {
        if (count <= size_) {
            while (size_ > count) {
                pop_back();
            }

            return;
        }

        const size_type old_size = size_;

        if (count <= capacity_) {
            try {
                while (size_ < count) {
                    emplace_back(value);
                }
            } catch (...) {
                while (size_ > old_size) {
                    pop_back();
                }

                throw;
            }

            return;
        }

        pointer new_data = allocate(count);
        size_type constructed = 0;

        try {
            while (constructed < count - old_size) {
                std::construct_at(
                    new_data + old_size + constructed,
                    value
                );

                ++constructed;
            }

            relocate_elements(new_data);
        } catch (...) {
            std::destroy_n(new_data + old_size, constructed);
            deallocate(new_data, count);
            throw;
        }

        clear();
        deallocate(data_, capacity_);

        data_ = new_data;
        capacity_ = count;
        size_ = count;
    }

    template<typename T>
    void TRingBuffer<T>::assign(
        size_type count,
        const_reference value
    ) requires
            std::is_copy_constructible_v<value_type> &&
            std::is_copy_assignable_v<value_type> {
        if (count <= size_) {
            std::fill_n(begin(), count, value);

            while (size_ > count) {
                pop_back();
            }

            return;
        }

        const size_type old_size = size_;

        if (count <= capacity_) {
            try {
                while (size_ < count) {
                    emplace_back(value);
                }

                std::fill_n(begin(), old_size, value);
            } catch (...) {
                while (size_ > old_size) {
                    pop_back();
                }

                throw;
            }

            return;
        }

        pointer new_data = allocate(count);

        try {
            std::uninitialized_fill_n(new_data, count, value);
        } catch (...) {
            deallocate(new_data, count);
            throw;
        }

        clear();
        deallocate(data_, capacity_);

        data_ = new_data;
        capacity_ = count;
        size_ = count;
    }

    template<typename T>
    void TRingBuffer<T>::reserve(size_type new_capacity) {
        if (new_capacity <= capacity_) {
            return;
        }

        pointer new_data = allocate(new_capacity);

        try {
            relocate_elements(new_data);
        } catch (...) {
            deallocate(new_data, new_capacity);
            throw;
        }

        const size_type old_size = size_;

        clear();
        deallocate(data_, capacity_);

        data_ = new_data;
        capacity_ = new_capacity;
        size_ = old_size;
    }

    template<typename T>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::operator[](size_type index) noexcept {
        return data_[(head_ + index) % capacity_];
    }

    template<typename T>
    typename TRingBuffer<T>::const_reference
    TRingBuffer<T>::operator[](size_type index) const noexcept {
        return data_[(head_ + index) % capacity_];
    }

    template<typename T>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::at(size_type index) {
        if (index >= size_) {
            throw std::out_of_range(
                std::format(
                    "TRingBuffer::at (index: {}, size {})",
                    index,
                    size_
                )
            );
        }

        return (*this)[index];
    }

    template<typename T>
    typename TRingBuffer<T>::const_reference
    TRingBuffer<T>::at(size_type index) const {
        if (index >= size_) {
            throw std::out_of_range(
                std::format(
                    "TRingBuffer::at (index: {}, size {})",
                    index,
                    size_
                )
            );
        }

        return (*this)[index];
    }

    template<typename T>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::front() noexcept {
        return (*this)[0];
    }

    template<typename T>
    typename TRingBuffer<T>::const_reference
    TRingBuffer<T>::front() const noexcept {
        return (*this)[0];
    }

    template<typename T>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::back() noexcept {
        return (*this)[size_ - 1];
    }

    template<typename T>
    typename TRingBuffer<T>::const_reference
    TRingBuffer<T>::back() const noexcept {
        return (*this)[size_ - 1];
    }

    template<typename T>
    void TRingBuffer<T>::push_back(const_reference value) {
        emplace_back(value);
    }

    template<typename T>
    void TRingBuffer<T>::push_back(value_type&& value) {
        emplace_back(std::move(value));
    }

    template<typename T>
    void TRingBuffer<T>::push_front(const_reference value) {
        emplace_front(value);
    }   

    template<typename T>
    void TRingBuffer<T>::push_front(value_type&& value) {
        emplace_front(std::move(value));
    }

    template<typename T>
    template<typename... Args>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::emplace_back(Args&&... args) {
        if (size_ == capacity_) {
            const size_type new_capacity = size_ == 0 ? 1 : 2 * size_;
            const size_type old_size = size_;

            pointer new_data = allocate(new_capacity);
            pointer element = nullptr;

            try {
                element = std::construct_at(
                    new_data + size_,
                    std::forward<Args>(args)...
                );

                relocate_elements(new_data);
            } catch (...) {
                if (element != nullptr) {
                    std::destroy_at(element);
                }

                deallocate(new_data, new_capacity);
                throw;
            }

            clear();
            deallocate(data_, capacity_);

            data_ = new_data;
            capacity_ = new_capacity;
            size_ = old_size + 1;

            return *element;
        } else {
            pointer element = std::construct_at(
                data_ + (head_ + size_) % capacity_,
                std::forward<Args>(args)...
            );

            ++size_;

            return *element;
        }
    }

    template<typename T>
    template<typename... Args>
    typename TRingBuffer<T>::reference
    TRingBuffer<T>::emplace_front(Args&&... args) {
        if (size_ == capacity_) {
            const size_type new_capacity = size_ == 0 ? 1 : 2 * size_;
            const size_type old_size = size_;

            pointer new_data = allocate(new_capacity);
            pointer element = nullptr;

            try {
                element = std::construct_at(
                    new_data,
                    std::forward<Args>(args)...
                );

                relocate_elements(new_data + 1);
            } catch (...) {
                if (element != nullptr) {
                    std::destroy_at(element);
                }

                deallocate(new_data, new_capacity);
                throw;
            }

            clear();
            deallocate(data_, capacity_);

            data_ = new_data;
            capacity_ = new_capacity;
            size_ = old_size + 1;

            return *element;
        } else {
            const size_type new_head = head_ == 0 ? capacity_ - 1 : head_ - 1;

            pointer element = std::construct_at(
                data_ + new_head,
                std::forward<Args>(args)...
            );

            head_ = new_head;
            ++size_;

            return *element;
        }
    }

    template<typename T>
    void TRingBuffer<T>::pop_back() {
        std::destroy_at(std::addressof(back()));
        --size_;
    }

    template<typename T>
    void TRingBuffer<T>::pop_front() {
        std::destroy_at(std::addressof(front()));
        head_ = (head_ + 1) % capacity_;
        --size_;
    }

    template<typename T>
    void TRingBuffer<T>::clear() noexcept {
        auto [first, second] = segments();
        std::destroy(first.begin(), first.end());
        std::destroy(second.begin(), second.end());

        head_ = 0;
        size_ = 0;
    }

    template<typename T>
    void TRingBuffer<T>::swap(TRingBuffer& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(capacity_, other.capacity_);
        std::swap(size_, other.size_);
        std::swap(head_, other.head_);
    }

    template<typename T>
    typename TRingBuffer<T>::TSegments
    TRingBuffer<T>::segments() noexcept {
        size_type first_size = std::min(size_, capacity_ - head_);
        size_type second_size = size_ - first_size;

        return {
            TSegment(data_ + head_, first_size),
            TSegment(data_, second_size)
        };
    }

    template<typename T>
    typename TRingBuffer<T>::TConstSegments
    TRingBuffer<T>::segments() const noexcept {
        size_type first_size = std::min(size_, capacity_ - head_);
        size_type second_size = size_ - first_size;

        return {
            TConstSegment(data_ + head_, first_size),
            TConstSegment(data_, second_size)
        };
    }

    template<typename T>
    typename TRingBuffer<T>::iterator
    TRingBuffer<T>::begin() noexcept {
        return iterator(*this, 0);
    }

    template<typename T>
    typename TRingBuffer<T>::const_iterator
    TRingBuffer<T>::begin() const noexcept {
        return const_iterator(*this, 0);
    }

    template<typename T>
    typename TRingBuffer<T>::const_iterator
    TRingBuffer<T>::cbegin() const noexcept {
        return begin();
    }

    template<typename T>
    typename TRingBuffer<T>::iterator
    TRingBuffer<T>::end() noexcept {
        return iterator(*this, static_cast<difference_type>(size_));
    }

    template<typename T>
    typename TRingBuffer<T>::const_iterator
    TRingBuffer<T>::end() const noexcept {
        return const_iterator(*this, static_cast<difference_type>(size_));
    }

    template<typename T>
    typename TRingBuffer<T>::const_iterator
    TRingBuffer<T>::cend() const noexcept {
        return end();
    }

    template<typename T>
    typename TRingBuffer<T>::reverse_iterator
    TRingBuffer<T>::rbegin() noexcept {
        return reverse_iterator(end());
    }

    template<typename T>
    typename TRingBuffer<T>::const_reverse_iterator
    TRingBuffer<T>::rbegin() const noexcept {
        return const_reverse_iterator(end());
    }

    template<typename T>
    typename TRingBuffer<T>::const_reverse_iterator
    TRingBuffer<T>::crbegin() const noexcept {
        return const_reverse_iterator(cend());
    }

    template<typename T>
    typename TRingBuffer<T>::reverse_iterator
    TRingBuffer<T>::rend() noexcept {
        return reverse_iterator(begin());
    }

    template<typename T>
    typename TRingBuffer<T>::const_reverse_iterator
    TRingBuffer<T>::rend() const noexcept {
        return const_reverse_iterator(begin());
    }

    template<typename T>
    typename TRingBuffer<T>::const_reverse_iterator
    TRingBuffer<T>::crend() const noexcept {
        return const_reverse_iterator(cbegin());
    }

    template<typename T>
    typename TRingBuffer<T>::pointer
    TRingBuffer<T>::allocate(size_type count) {
        if (count == 0) {
            return nullptr;
        }

        return std::allocator<value_type>{}.allocate(count);
    }

    template<typename T>
    void TRingBuffer<T>::deallocate(
        pointer data,
        size_type count
    ) noexcept {
        if (data != nullptr) {
            std::allocator<value_type>{}.deallocate(data, count);
        }
    }

    template<typename T>
    void TRingBuffer<T>::reset() noexcept {
        data_ = nullptr;
        capacity_ = 0;
        size_ = 0;
        head_ = 0;
    }

    template<typename T>
    void TRingBuffer<T>::relocate_elements(pointer destination) {
        size_type constructed = 0;
        try {
            for (auto segment : segments()) {
                for (auto& element : segment) {
                    std::construct_at(
                        destination + constructed,
                        std::move_if_noexcept(element)
                    );
                    ++constructed;
                }
            }
        } catch (...) {
            std::destroy_n(destination, constructed);
            throw;
        }
    }

} // namespace NCommon::NStruct
