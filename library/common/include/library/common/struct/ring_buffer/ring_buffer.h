#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <span>
#include <type_traits>
#include <utility>

namespace NCommon::NStruct {

    template <typename T>
    class TRingBuffer {
    private:
        template<bool IsConst>
        class TBasicIterator {
        private:
            using TBufferReference = std::conditional_t<
                IsConst,
                const TRingBuffer&,
                TRingBuffer&
            >;

        public:
            using iterator_category = std::random_access_iterator_tag;
            using iterator_concept = std::random_access_iterator_tag;

            using value_type = T;
            using size_type = size_t;
            using difference_type = ptrdiff_t;

            using pointer = std::conditional_t<IsConst, const T*, T*>;
            using reference = std::conditional_t<IsConst, const T&, T&>;

        public:
            TBasicIterator() noexcept = default;
            TBasicIterator(TBufferReference buffer, difference_type index) noexcept;

            TBasicIterator(const TBasicIterator&) noexcept = default;
            TBasicIterator(TBasicIterator&&) noexcept = default;

            TBasicIterator& operator=(const TBasicIterator&) noexcept = default;
            TBasicIterator& operator=(TBasicIterator&&) noexcept = default;

            template<
                bool Enabled = IsConst,
                typename = std::enable_if_t<Enabled> 
            >
            TBasicIterator(const TBasicIterator<false>& other) noexcept;

            template<
                bool Enabled = IsConst,
                typename = std::enable_if_t<Enabled> 
            >
            TBasicIterator(TBasicIterator<false>&& other) noexcept;

            reference operator*() const noexcept;
            pointer operator->() const noexcept;
            reference operator[](difference_type delta) const noexcept;

            TBasicIterator& operator++() noexcept;
            TBasicIterator operator++(int) noexcept;

            TBasicIterator& operator--() noexcept;
            TBasicIterator operator--(int) noexcept;

            TBasicIterator& operator+=(difference_type delta) noexcept;
            TBasicIterator& operator-=(difference_type delta) noexcept;

            TBasicIterator operator+(difference_type delta) const noexcept;
            TBasicIterator operator-(difference_type delta) const noexcept;

            template<bool OtherConst>
            bool operator==(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            bool operator!=(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            bool operator<(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            bool operator>(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            bool operator<=(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            bool operator>=(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            std::strong_ordering operator<=>(const TBasicIterator<OtherConst>& other) const noexcept;

            template<bool OtherConst>
            difference_type operator-(const TBasicIterator<OtherConst>& other) const noexcept;

            friend TBasicIterator operator+(difference_type delta, const TBasicIterator& it) noexcept {
                return it + delta;
            }

        private:
            void move_forward() noexcept;
            void move_backward() noexcept;

            void move(difference_type delta) noexcept;
            
        private:
            template<bool>
            friend class TBasicIterator;

            pointer data_ = nullptr;
            size_type capacity_ = 0;
            size_type head_ = 0;
            difference_type index_ = 0;
        };

    public:
        using value_type = T;
        using size_type = size_t;
        using difference_type = ptrdiff_t;

        using reference = value_type&;
        using const_reference = const value_type&;

        using pointer = value_type*;
        using const_pointer = const value_type*;

        using iterator = TBasicIterator<false>;
        using const_iterator = TBasicIterator<true>;

        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    public:
        using TSegment = std::span<value_type>;
        using TConstSegment = std::span<const value_type>;

        using TSegments = std::array<TSegment, 2>;
        using TConstSegments = std::array<TConstSegment, 2>;

    public:
        TRingBuffer() = default;

        TRingBuffer(std::initializer_list<value_type> init)
            requires std::is_copy_constructible_v<value_type>;

        TRingBuffer(const TRingBuffer& other)
            requires std::is_copy_constructible_v<value_type>;

        TRingBuffer(TRingBuffer&& other) noexcept;

        TRingBuffer& operator=(const TRingBuffer& other)
            requires std::is_copy_constructible_v<value_type>;

        TRingBuffer& operator=(TRingBuffer&& other) noexcept;

        ~TRingBuffer();

        size_type size() const noexcept;
        size_type capacity() const noexcept;
        bool empty() const noexcept;

        void resize(size_type count)
            requires std::is_default_constructible_v<value_type>;

        void resize(size_type count, const_reference value)
            requires std::is_copy_constructible_v<value_type>;

        void assign(size_type count, const_reference value)
            requires 
                std::is_copy_constructible_v<value_type> &&
                std::is_copy_assignable_v<value_type>;

        void reserve(size_type new_capacity);

        reference operator[](size_type index) noexcept;
        const_reference operator[](size_type index) const noexcept;

        reference at(size_type index);
        const_reference at(size_type index) const;

        reference front() noexcept;
        const_reference front() const noexcept;

        reference back() noexcept;
        const_reference back() const noexcept;

        void push_back(const_reference value);
        void push_back(value_type&& value);

        void push_front(const_reference value);
        void push_front(value_type&& value);

        template<typename... Args>
        reference emplace_back(Args&&... args);

        template<typename... Args>
        reference emplace_front(Args&&... args);

        void pop_back();
        void pop_front();
        void clear() noexcept;

        void swap(TRingBuffer& other) noexcept;

        TSegments segments() noexcept;
        TConstSegments segments() const noexcept;

        iterator begin() noexcept;
        const_iterator begin() const noexcept;
        const_iterator cbegin() const noexcept;

        iterator end() noexcept;
        const_iterator end() const noexcept;
        const_iterator cend() const noexcept;

        reverse_iterator rbegin() noexcept;
        const_reverse_iterator rbegin() const noexcept;
        const_reverse_iterator crbegin() const noexcept;

        reverse_iterator rend() noexcept;
        const_reverse_iterator rend() const noexcept;
        const_reverse_iterator crend() const noexcept;

    private:
        static pointer allocate(size_type count);
        static void deallocate(pointer data, size_type count) noexcept;

        void reset() noexcept;
        void relocate_elements(pointer destination);

    private:
        pointer data_ = nullptr;

        size_type capacity_ = 0;
        size_type size_ = 0;
        size_type head_ = 0;
    };

} // namespace NCommon::NStruct

#define LIBRARY_RING_BUFFER_H
#include <library/common/struct/ring_buffer/detail/ring_buffer-inl.h>
#undef LIBRARY_RING_BUFFER_H
