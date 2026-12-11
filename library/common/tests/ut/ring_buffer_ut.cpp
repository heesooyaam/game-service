#define NTEST_MAIN
#include <library/test_framework/test.h>

#include <library/common/struct/ring_buffer/ring_buffer.h>

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace NCommon::NStruct::NTests {

    namespace {

        struct TTracked {
            static inline int alive = 0;
            int value;

            explicit TTracked(int initial_value)
                : value(initial_value)
            {
                ++alive;
            }

            TTracked(const TTracked& other)
                : value(other.value)
            {
                ++alive;
            }

            TTracked(TTracked&& other) noexcept
                : value(other.value)
            {
                ++alive;
                other.value = -1;
            }

            TTracked& operator=(const TTracked&) = default;
            TTracked& operator=(TTracked&&) noexcept = default;

            ~TTracked() {
                --alive;
            }
        };

        struct TThrowing {
            static inline int alive = 0;
            static inline int copy_budget = -1;
            static inline int assign_budget = -1;
            static inline int default_budget = -1;
            static inline int value_budget = -1;
            static inline int moves = 0;

            int value = 0;

            static void check_budget(int& budget) {
                if (budget == 0) {
                    throw std::runtime_error("construction or assignment failed");
                }
                if (budget > 0) {
                    --budget;
                }
            }

            static void reset() {
                copy_budget = -1;
                assign_budget = -1;
                default_budget = -1;
                value_budget = -1;
                moves = 0;
            }

            TThrowing() {
                check_budget(default_budget);
                ++alive;
            }

            explicit TThrowing(int initial_value)
                : value(initial_value)
            {
                check_budget(value_budget);
                ++alive;
            }

            TThrowing(const TThrowing& other)
                : value(other.value)
            {
                check_budget(copy_budget);
                ++alive;
            }

            TThrowing(TThrowing&& other) noexcept(false)
                : value(other.value)
            {
                ++alive;
                ++moves;
                other.value = -1;
            }

            TThrowing& operator=(const TThrowing& other) {
                check_budget(assign_budget);
                value = other.value;
                return *this;
            }

            TThrowing& operator=(TThrowing&&) = default;

            ~TThrowing() {
                --alive;
            }
        };

        struct TMoveBomb {
            static inline int alive = 0;
            static inline int move_budget = -1;

            int value;

            explicit TMoveBomb(int initial_value)
                : value(initial_value)
            {
                ++alive;
            }

            TMoveBomb(const TMoveBomb&) = delete;
            TMoveBomb& operator=(const TMoveBomb&) = delete;

            TMoveBomb(TMoveBomb&& other) noexcept(false)
                : value(other.value)
            {
                if (move_budget == 0) {
                    throw std::runtime_error("move failed");
                }
                if (move_budget > 0) {
                    --move_budget;
                }
                ++alive;
                other.value = -1;
            }

            TMoveBomb& operator=(TMoveBomb&&) = default;

            ~TMoveBomb() {
                --alive;
            }
        };

        struct alignas(64) TAlignedValue {
            int value;

            explicit TAlignedValue(int initial_value)
                : value(initial_value)
            {}
        };

        struct TForwarded {
            std::string first;
            std::unique_ptr<int> second;

            TForwarded(const std::string& first_value, std::unique_ptr<int>&& second_value)
                : first(first_value)
                , second(std::move(second_value))
            {}
        };

        using TIntBuffer = TRingBuffer<int>;

        static_assert(std::random_access_iterator<TIntBuffer::iterator>);
        static_assert(std::random_access_iterator<TIntBuffer::const_iterator>);
        static_assert(std::random_access_iterator<TIntBuffer::reverse_iterator>);
        static_assert(std::random_access_iterator<TIntBuffer::const_reverse_iterator>);
        static_assert(!std::contiguous_iterator<TIntBuffer::iterator>);
        static_assert(!std::contiguous_iterator<TIntBuffer::const_iterator>);
        static_assert(std::is_convertible_v<TIntBuffer::iterator, TIntBuffer::const_iterator>);
        static_assert(!std::is_convertible_v<TIntBuffer::const_iterator, TIntBuffer::iterator>);
        static_assert(std::is_same_v<decltype(*std::declval<TIntBuffer::iterator>()), int&>);
        static_assert(std::is_same_v<decltype(*std::declval<TIntBuffer::const_iterator>()), const int&>);
        static_assert(std::is_nothrow_move_constructible_v<TIntBuffer>);
        static_assert(std::is_nothrow_move_assignable_v<TIntBuffer>);
        static_assert(!std::is_copy_constructible_v<TRingBuffer<std::unique_ptr<int>>>);
        static_assert(!std::is_copy_assignable_v<TRingBuffer<std::unique_ptr<int>>>);

        void check_sequence(const TIntBuffer& buffer, std::initializer_list<int> expected) {
            CHECK_EQ(buffer.size(), expected.size());
            CHECK(std::equal(buffer.cbegin(), buffer.cend(), expected.begin(), expected.end()));
        }

        TIntBuffer make_wrapped_buffer() {
            TIntBuffer buffer{1, 2, 3, 4, 5, 6, 7, 8};
            for (size_t i = 0; i < 5; ++i) {
                buffer.pop_front();
            }
            buffer.push_back(9);
            buffer.push_back(10);
            buffer.push_back(11);
            return buffer;
        }

        TRingBuffer<TThrowing> make_throwing_buffer() {
            TRingBuffer<TThrowing> buffer;
            buffer.reserve(3);
            buffer.emplace_back(1);
            buffer.emplace_back(2);
            buffer.emplace_back(3);
            return buffer;
        }

        void check_original_values(const TRingBuffer<TThrowing>& buffer) {
            CHECK_EQ(buffer.size(), size_t{3});
            CHECK_EQ(buffer[0].value, 1);
            CHECK_EQ(buffer[1].value, 2);
            CHECK_EQ(buffer[2].value, 3);
        }

    } // namespace

    TEST_CASE(test_default_and_empty_initializer_list) {
        TIntBuffer buffer;
        CHECK(buffer.empty());
        CHECK_EQ(buffer.size(), size_t{0});
        CHECK_EQ(buffer.capacity(), size_t{0});
        CHECK(buffer.begin() == buffer.end());
        CHECK(buffer.cbegin() == buffer.cend());
        CHECK(buffer.rbegin() == buffer.rend());
        CHECK(buffer.crbegin() == buffer.crend());
        CHECK_EQ(buffer.end() - buffer.begin(), ptrdiff_t{0});
        CHECK(buffer.segments()[0].empty());
        CHECK(buffer.segments()[1].empty());

        const TIntBuffer empty_list(std::initializer_list<int>{});
        CHECK(empty_list.empty());
        CHECK(empty_list.begin() == empty_list.end());
        CHECK(empty_list.segments()[0].empty());
        CHECK(empty_list.segments()[1].empty());
        buffer.clear();
        buffer.reserve(0);
    }

    TEST_CASE(test_initializer_list_and_element_access) {
        TIntBuffer buffer{10, 20, 30};
        check_sequence(buffer, {10, 20, 30});
        CHECK(!buffer.empty());
        CHECK(buffer.capacity() >= buffer.size());
        CHECK_EQ(buffer.front(), 10);
        CHECK_EQ(buffer.back(), 30);
        CHECK_EQ(buffer.at(1), 20);
        buffer[0] = 11;
        buffer.front() = 12;
        buffer.at(1) = 21;
        buffer.back() = 31;
        const auto& const_buffer = buffer;
        CHECK_EQ(const_buffer.front(), 12);
        CHECK_EQ(const_buffer.back(), 31);
        CHECK_EQ(const_buffer[1], 21);
        CHECK_EQ(const_buffer.at(1), 21);
        CHECK_THROWS_AS(buffer.at(3), std::out_of_range);
        CHECK_THROWS_AS(const_buffer.at(100), std::out_of_range);
        TIntBuffer empty_buffer;
        CHECK_THROWS_AS(empty_buffer.at(0), std::out_of_range);
    }

    TEST_CASE(test_push_and_pop_both_ends) {
        TIntBuffer buffer;
        int value = 2;
        buffer.push_back(value);
        buffer.push_front(1);
        buffer.push_back(3);
        value = 0;
        buffer.push_front(value);
        check_sequence(buffer, {0, 1, 2, 3});
        buffer.pop_front();
        buffer.pop_back();
        check_sequence(buffer, {1, 2});
        buffer.pop_back();
        buffer.pop_front();
        CHECK(buffer.empty());
        buffer.push_front(42);
        CHECK_EQ(buffer.back(), 42);
        buffer.pop_back();
        buffer.push_back(43);
        check_sequence(buffer, {43});
    }

    TEST_CASE(test_emplace_and_perfect_forwarding) {
        TRingBuffer<TForwarded> buffer;
        buffer.reserve(3);
        std::string text = "hello";
        auto number = std::make_unique<int>(7);
        auto& first = buffer.emplace_back(text, std::move(number));
        CHECK(!number);
        CHECK(first.first == text);
        CHECK_EQ(*first.second, 7);
        CHECK(std::addressof(first) == std::addressof(buffer.back()));

        auto& second = buffer.emplace_front(text, std::make_unique<int>(8));
        CHECK(second.first == text);
        CHECK_EQ(*second.second, 8);
        CHECK(std::addressof(second) == std::addressof(buffer.front()));
        CHECK_EQ(*buffer[1].second, 7);
    }

    TEST_CASE(test_wraparound_and_segments) {
        auto buffer = make_wrapped_buffer();
        check_sequence(buffer, {6, 7, 8, 9, 10, 11});
        const auto [first, second] = buffer.segments();
        CHECK_EQ(first.size(), size_t{3});
        CHECK_EQ(second.size(), size_t{3});
        CHECK_EQ(first[0], 6);
        CHECK_EQ(first[2], 8);
        CHECK_EQ(second[0], 9);
        CHECK_EQ(second[2], 11);
        first[1] = 70;
        second[1] = 100;
        const auto& const_buffer = buffer;
        auto [const_first, const_second] = const_buffer.segments();
        static_assert(std::is_same_v<decltype(const_first[0]), const int&>);
        CHECK_EQ(const_first[1], 70);
        CHECK_EQ(const_second[1], 100);
        check_sequence(buffer, {6, 70, 8, 9, 100, 11});
    }

    TEST_CASE(test_full_wrapped_buffer_and_growth) {
        auto buffer = make_wrapped_buffer();
        buffer.push_back(12);
        buffer.push_back(13);
        CHECK_EQ(buffer.size(), buffer.capacity());
        auto [first, second] = buffer.segments();
        CHECK_EQ(first.size(), size_t{3});
        CHECK_EQ(second.size(), size_t{5});
        check_sequence(buffer, {6, 7, 8, 9, 10, 11, 12, 13});
        const auto old_capacity = buffer.capacity();
        buffer.push_back(14);
        CHECK(buffer.capacity() > old_capacity);
        CHECK(buffer.segments()[1].empty());
        check_sequence(buffer, {6, 7, 8, 9, 10, 11, 12, 13, 14});
    }

    TEST_CASE(test_front_growth_from_wrapped_buffer) {
        auto buffer = make_wrapped_buffer();
        buffer.push_front(5);
        buffer.push_front(4);
        CHECK_EQ(buffer.size(), buffer.capacity());
        buffer.emplace_front(3);
        check_sequence(buffer, {3, 4, 5, 6, 7, 8, 9, 10, 11});
        CHECK(buffer.segments()[1].empty());
    }

    TEST_CASE(test_reserve_noop_and_reallocation) {
        auto buffer = make_wrapped_buffer();
        const auto old_capacity = buffer.capacity();
        auto old_iterator = buffer.begin();
        auto* old_address = std::addressof(buffer.front());
        buffer.reserve(old_capacity - 1);
        buffer.reserve(old_capacity);
        CHECK_EQ(buffer.capacity(), old_capacity);
        CHECK(old_iterator == buffer.begin());
        CHECK(old_address == std::addressof(buffer.front()));
        buffer.reserve(32);
        CHECK(buffer.capacity() >= size_t{32});
        check_sequence(buffer, {6, 7, 8, 9, 10, 11});
        CHECK(buffer.segments()[1].empty());
    }

    TEST_CASE(test_clear_preserves_capacity_and_destroys_elements) {
        CHECK_EQ(TTracked::alive, 0);
        {
            TRingBuffer<TTracked> buffer;
            buffer.reserve(4);
            for (int i = 0; i < 4; ++i) {
                buffer.emplace_back(i);
            }
            buffer.pop_front();
            buffer.pop_front();
            CHECK_EQ(TTracked::alive, 2);
            buffer.emplace_back(4);
            buffer.emplace_back(5);
            CHECK(!buffer.segments()[1].empty());
            CHECK_EQ(TTracked::alive, 4);
            const auto capacity = buffer.capacity();
            buffer.clear();
            CHECK_EQ(TTracked::alive, 0);
            CHECK(buffer.empty());
            CHECK_EQ(buffer.capacity(), capacity);
            CHECK(buffer.segments()[0].empty());
            CHECK(buffer.segments()[1].empty());
            buffer.emplace_front(6);
            buffer.emplace_back(7);
            CHECK_EQ(TTracked::alive, 2);
            buffer.pop_back();
            CHECK_EQ(TTracked::alive, 1);
        }
        CHECK_EQ(TTracked::alive, 0);
    }

    TEST_CASE(test_resize_default) {
        auto buffer = make_wrapped_buffer();
        const auto capacity = buffer.capacity();
        buffer.resize(3);
        check_sequence(buffer, {6, 7, 8});
        CHECK_EQ(buffer.capacity(), capacity);
        buffer.resize(3);
        buffer.resize(7);
        check_sequence(buffer, {6, 7, 8, 0, 0, 0, 0});
        buffer.resize(10);
        check_sequence(buffer, {6, 7, 8, 0, 0, 0, 0, 0, 0, 0});
        const auto new_capacity = buffer.capacity();
        buffer.resize(0);
        CHECK(buffer.empty());
        CHECK_EQ(buffer.capacity(), new_capacity);
    }

    TEST_CASE(test_resize_with_value_and_aliasing) {
        auto buffer = make_wrapped_buffer();
        buffer.resize(7, buffer.front());
        check_sequence(buffer, {6, 7, 8, 9, 10, 11, 6});
        buffer.resize(10, buffer[1]);
        check_sequence(buffer, {6, 7, 8, 9, 10, 11, 6, 7, 7, 7});
        buffer.resize(2, 99);
        check_sequence(buffer, {6, 7});
    }

    TEST_CASE(test_assign_all_branches_and_aliasing) {
        auto buffer = make_wrapped_buffer();
        const auto capacity = buffer.capacity();
        buffer.assign(2, buffer.back());
        check_sequence(buffer, {11, 11});
        CHECK_EQ(buffer.capacity(), capacity);
        buffer[0] = 42;
        buffer.assign(6, buffer.front());
        check_sequence(buffer, {42, 42, 42, 42, 42, 42});
        CHECK_EQ(buffer.capacity(), capacity);
        buffer.assign(12, buffer[3]);
        check_sequence(buffer, {42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42});
        CHECK(buffer.capacity() >= size_t{12});
        const auto new_capacity = buffer.capacity();
        buffer.assign(0, buffer.front());
        CHECK(buffer.empty());
        CHECK_EQ(buffer.capacity(), new_capacity);
    }

    TEST_CASE(test_emplace_and_push_aliasing_on_reallocation) {
        const std::string first(100, 'a');
        const std::string second(100, 'b');
        {
            TRingBuffer<std::string> buffer{first, second};
            buffer.push_back(buffer.front());
            CHECK(buffer[0] == first);
            CHECK(buffer[1] == second);
            CHECK(buffer[2] == first);
        }
        {
            TRingBuffer<std::string> buffer{first, second};
            buffer.push_front(buffer.back());
            CHECK(buffer[0] == second);
            CHECK(buffer[1] == first);
            CHECK(buffer[2] == second);
        }
        {
            TRingBuffer<std::string> buffer{first, second};
            buffer.emplace_back(buffer.front());
            CHECK(buffer.back() == first);
        }
        {
            TRingBuffer<std::string> buffer{first, second};
            buffer.emplace_front(buffer.back());
            CHECK(buffer.front() == second);
        }
    }

    TEST_CASE(test_copy_constructor_and_assignment) {
        auto source = make_wrapped_buffer();
        TIntBuffer copy(source);
        check_sequence(copy, {6, 7, 8, 9, 10, 11});
        CHECK(copy.segments()[1].empty());
        CHECK(std::addressof(copy.front()) != std::addressof(source.front()));
        copy[1] = 99;
        CHECK_EQ(source[1], 7);
        TIntBuffer destination{1, 2};
        auto& copy_result = (destination = source);
        CHECK(std::addressof(copy_result) == std::addressof(destination));
        check_sequence(destination, {6, 7, 8, 9, 10, 11});
        const TIntBuffer& self = source;
        source = self;
        check_sequence(source, {6, 7, 8, 9, 10, 11});
        const TIntBuffer empty_source;
        destination = empty_source;
        CHECK(destination.empty());
        TIntBuffer empty_copy(empty_source);
        CHECK(empty_copy.empty());
    }

    TEST_CASE(test_move_constructor_preserves_iterators) {
        auto source = make_wrapped_buffer();
        auto it = source.begin() + 4;
        auto const_it = source.cbegin() + 4;
        auto* address = std::addressof(*it);
        TIntBuffer destination(std::move(source));
        CHECK(source.empty());
        CHECK_EQ(source.capacity(), size_t{0});
        check_sequence(destination, {6, 7, 8, 9, 10, 11});
        CHECK(it == destination.begin() + 4);
        CHECK(const_it == destination.cbegin() + 4);
        CHECK_EQ(*it, 10);
        CHECK(address == std::addressof(destination[4]));
        source.push_back(17);
        check_sequence(source, {17});
    }

    TEST_CASE(test_move_assignment_preserves_source_iterators) {
        auto source = make_wrapped_buffer();
        auto it = source.begin() + 2;
        auto* address = std::addressof(*it);
        TIntBuffer destination{100, 200};
        auto& move_result = (destination = std::move(source));
        CHECK(std::addressof(move_result) == std::addressof(destination));
        CHECK(source.empty());
        CHECK_EQ(source.capacity(), size_t{0});
        CHECK(it == destination.begin() + 2);
        CHECK(address == std::addressof(destination[2]));
        check_sequence(destination, {6, 7, 8, 9, 10, 11});
        // Use an alias to avoid a compiler diagnostic for direct self-move.
        auto* self = std::addressof(destination);
        destination = std::move(*self);
        check_sequence(destination, {6, 7, 8, 9, 10, 11});
        source.emplace_front(18);
        CHECK_EQ(source.front(), 18);
    }

    TEST_CASE(test_swap_preserves_iterators_and_references) {
        auto first = make_wrapped_buffer();
        TIntBuffer second{100, 200, 300};
        auto first_it = first.begin() + 3;
        auto first_const_it = first.cbegin() + 3;
        auto second_it = second.begin() + 1;
        auto& reference = first[3];
        auto* address = std::addressof(reference);
        const auto first_capacity = first.capacity();
        const auto second_capacity = second.capacity();
        first.swap(second);
        check_sequence(first, {100, 200, 300});
        check_sequence(second, {6, 7, 8, 9, 10, 11});
        CHECK_EQ(first.capacity(), second_capacity);
        CHECK_EQ(second.capacity(), first_capacity);
        CHECK(first_it == second.begin() + 3);
        CHECK(first_const_it == second.cbegin() + 3);
        CHECK(second_it == first.begin() + 1);
        CHECK_EQ(*first_it, 9);
        CHECK_EQ(*second_it, 200);
        CHECK(address == std::addressof(second[3]));
        reference = 99;
        CHECK_EQ(second[3], 99);
        second.swap(second);
        CHECK(first_it == second.begin() + 3);
        CHECK_EQ(*first_it, 99);
    }

    TEST_CASE(test_swap_with_empty_buffer) {
        auto source = make_wrapped_buffer();
        auto it = source.begin() + 1;
        TIntBuffer empty_buffer;
        source.swap(empty_buffer);
        CHECK(source.empty());
        CHECK_EQ(source.capacity(), size_t{0});
        CHECK(it == empty_buffer.begin() + 1);
        check_sequence(empty_buffer, {6, 7, 8, 9, 10, 11});
        source.push_front(42);
        CHECK_EQ(source.front(), 42);
    }

    TEST_CASE(test_iterators_wrapped_arithmetic_and_comparison) {
        auto buffer = make_wrapped_buffer();
        auto begin = buffer.begin();
        auto end = buffer.end();
        CHECK_EQ(end - begin, ptrdiff_t{6});
        CHECK_EQ(begin - end, ptrdiff_t{-6});
        CHECK_EQ(*begin, 6);
        CHECK_EQ(begin[3], 9);
        CHECK_EQ(*(begin + 3), 9);
        CHECK_EQ(*(3 + begin), 9);
        CHECK_EQ(*(end - 1), 11);
        CHECK(begin < end);
        CHECK(end > begin);
        CHECK(begin <= begin);
        CHECK(end >= begin);
        CHECK(begin != end);
        CHECK((begin <=> end) == std::strong_ordering::less);
        CHECK((end <=> begin) == std::strong_ordering::greater);
        CHECK((begin <=> begin) == std::strong_ordering::equal);
        auto it = begin + 2;
        auto previous = it++;
        CHECK_EQ(*previous, 8);
        CHECK_EQ(*it, 9);
        --it;
        CHECK_EQ(*it, 8);
        previous = it--;
        CHECK_EQ(*previous, 8);
        CHECK_EQ(*it, 7);
        ++it;
        CHECK_EQ(*it, 8);
        it += 2;
        CHECK_EQ(*it, 10);
        it -= 3;
        CHECK_EQ(*it, 7);
        it += -1;
        CHECK_EQ(*it, 6);
        it -= -2;
        CHECK_EQ(*it, 8);
        CHECK_EQ(it[-1], 7);
        *it = 80;
        CHECK_EQ(buffer[2], 80);
        CHECK(it.operator->() == std::addressof(buffer[2]));
    }

    TEST_CASE(test_const_iterator_conversions) {
        auto buffer = make_wrapped_buffer();
        auto it = buffer.begin() + 3;
        TIntBuffer::const_iterator from_lvalue(it);
        TIntBuffer::const_iterator from_rvalue(buffer.begin() + 3);
        TIntBuffer::const_iterator assigned;
        assigned = it;
        const auto& const_buffer = buffer;
        CHECK(from_lvalue == from_rvalue);
        CHECK(assigned == from_lvalue);
        CHECK(from_lvalue == it);
        CHECK(it == from_lvalue);
        CHECK_EQ(*from_lvalue, 9);
        CHECK_EQ(from_lvalue - buffer.begin(), ptrdiff_t{3});
        CHECK_EQ(buffer.end() - from_lvalue, ptrdiff_t{3});
        CHECK(const_buffer.begin() == buffer.cbegin());
        CHECK(const_buffer.end() == buffer.cend());
        CHECK(it >= const_buffer.begin());
        CHECK(const_buffer.end() > it);
        TIntBuffer::iterator default_iterator;
        CHECK(default_iterator == TIntBuffer::iterator{});
        CHECK(default_iterator == TIntBuffer::const_iterator{});
    }

    TEST_CASE(test_reverse_iterators_and_algorithms) {
        auto buffer = make_wrapped_buffer();
        CHECK_EQ(*buffer.rbegin(), 11);
        CHECK_EQ(buffer.rend() - buffer.rbegin(), ptrdiff_t{6});
        CHECK_EQ(buffer.rbegin()[3], 8);
        CHECK_EQ(*(buffer.rend() - 1), 6);
        const auto& const_buffer = buffer;
        CHECK_EQ(*const_buffer.rbegin(), 11);
        CHECK_EQ(*const_buffer.crbegin(), 11);
        CHECK(const_buffer.rbegin() == const_buffer.crbegin());
        CHECK(const_buffer.rend() == const_buffer.crend());
        int expected = 11;
        for (auto it = const_buffer.crbegin(); it != const_buffer.crend(); ++it) {
            CHECK_EQ(*it, expected);
            --expected;
        }
        CHECK_EQ(expected, 5);
        for (auto& element : buffer) {
            element *= -1;
        }
        std::sort(buffer.begin(), buffer.end());
        check_sequence(buffer, {-11, -10, -9, -8, -7, -6});
        std::reverse(buffer.begin(), buffer.end());
        check_sequence(buffer, {-6, -7, -8, -9, -10, -11});
    }

    TEST_CASE(test_iterators_survive_back_insertion_without_reallocation) {
        auto buffer = make_wrapped_buffer();
        auto it = buffer.begin() + 3;
        auto* address = std::addressof(*it);
        buffer.emplace_back(12);
        CHECK(it == buffer.begin() + 3);
        CHECK_EQ(*it, 9);
        CHECK(address == std::addressof(buffer[3]));
        buffer.pop_back();
        CHECK(it == buffer.begin() + 3);
        CHECK_EQ(*it, 9);
    }

    TEST_CASE(test_move_only_type_and_overaligned_type) {
        TRingBuffer<std::unique_ptr<int>> buffer;
        buffer.push_back(std::make_unique<int>(2));
        buffer.push_front(std::make_unique<int>(1));
        buffer.emplace_back(std::make_unique<int>(3));
        buffer.reserve(16);
        CHECK_EQ(*buffer[0], 1);
        CHECK_EQ(*buffer[1], 2);
        CHECK_EQ(*buffer[2], 3);
        buffer.pop_front();
        auto moved = std::move(buffer);
        CHECK(buffer.empty());
        CHECK_EQ(*moved.front(), 2);
        CHECK_EQ(*moved.back(), 3);

        TRingBuffer<TAlignedValue> aligned;
        for (int i = 0; i < 20; ++i) {
            aligned.emplace_front(i);
        }
        for (size_t i = 0; i < aligned.size(); ++i) {
            const auto address = reinterpret_cast<uintptr_t>(std::addressof(aligned[i]));
            CHECK_EQ(address % alignof(TAlignedValue), uintptr_t{0});
        }
        CHECK_EQ(aligned.front().value, 19);
        CHECK_EQ(aligned.back().value, 0);
    }

    TEST_CASE(test_byte_buffer_segments) {
        TRingBuffer<std::byte> buffer;
        buffer.reserve(4);
        buffer.push_back(std::byte{1});
        buffer.push_back(std::byte{2});
        buffer.push_back(std::byte{3});
        buffer.pop_front();
        buffer.pop_front();
        buffer.push_back(std::byte{4});
        buffer.push_back(std::byte{5});
        auto [first, second] = buffer.segments();
        CHECK_EQ(first.size(), size_t{2});
        CHECK_EQ(second.size(), size_t{1});
        CHECK_EQ(std::to_integer<int>(first[0]), 3);
        CHECK_EQ(std::to_integer<int>(second[0]), 5);
    }

    TEST_CASE(test_initializer_list_exception_safety) {
        TThrowing::reset();
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::copy_budget = 1;
        CHECK_THROWS_AS((TRingBuffer<TThrowing>{TThrowing(1), TThrowing(2), TThrowing(3)}), std::runtime_error);
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_copy_constructor_exception_safety) {
        TThrowing::reset();
        {
            auto source = make_throwing_buffer();
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS((TRingBuffer<TThrowing>(source)), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(source);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_copy_assignment_exception_safety) {
        TThrowing::reset();
        {
            auto source = make_throwing_buffer();
            TRingBuffer<TThrowing> destination;
            destination.emplace_back(99);
            const auto capacity = destination.capacity();
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(destination = source, std::runtime_error);
            CHECK_EQ(TThrowing::alive, 4);
            CHECK_EQ(destination.size(), size_t{1});
            CHECK_EQ(destination.capacity(), capacity);
            CHECK_EQ(destination[0].value, 99);
            check_original_values(source);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_reserve_exception_safety_and_move_if_noexcept) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            const auto capacity = buffer.capacity();
            auto* address = std::addressof(buffer.front());
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.reserve(10), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(TThrowing::moves, 0);
            CHECK_EQ(buffer.capacity(), capacity);
            CHECK(address == std::addressof(buffer.front()));
            check_original_values(buffer);
            TThrowing::copy_budget = -1;
            buffer.reserve(10);
            CHECK_EQ(TThrowing::moves, 0);
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(buffer);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_relocation_failure_with_move_only_type) {
        TMoveBomb::move_budget = -1;
        CHECK_EQ(TMoveBomb::alive, 0);
        {
            TRingBuffer<TMoveBomb> buffer;
            buffer.reserve(3);
            buffer.emplace_back(1);
            buffer.emplace_back(2);
            buffer.emplace_back(3);
            const auto capacity = buffer.capacity();
            TMoveBomb::move_budget = 1;
            CHECK_THROWS_AS(buffer.reserve(10), std::runtime_error);
            CHECK_EQ(buffer.capacity(), capacity);
            CHECK_EQ(buffer.size(), size_t{3});
            CHECK_EQ(TMoveBomb::alive, 3);
            // The first element may be moved-from. Only structure/lifetime is guaranteed.
            TMoveBomb::move_budget = -1;
            buffer.clear();
            CHECK_EQ(TMoveBomb::alive, 0);
            buffer.emplace_back(99);
            CHECK_EQ(buffer.front().value, 99);
        }
        CHECK_EQ(TMoveBomb::alive, 0);
        TMoveBomb::move_budget = -1;
    }

    TEST_CASE(test_emplace_exception_safety_without_reallocation) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            buffer.reserve(8);
            buffer.pop_front();
            const auto capacity = buffer.capacity();
            auto* address = std::addressof(buffer.front());
            TThrowing::value_budget = 0;
            CHECK_THROWS_AS(buffer.emplace_front(99), std::runtime_error);
            CHECK_THROWS_AS(buffer.emplace_back(99), std::runtime_error);
            CHECK_EQ(buffer.size(), size_t{2});
            CHECK_EQ(buffer.capacity(), capacity);
            CHECK_EQ(TThrowing::alive, 2);
            CHECK_EQ(buffer.front().value, 2);
            CHECK_EQ(buffer.back().value, 3);
            CHECK(address == std::addressof(buffer.front()));
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_emplace_exception_safety_with_reallocation) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            const auto capacity = buffer.capacity();
            TThrowing::value_budget = 0;
            CHECK_THROWS_AS(buffer.emplace_back(99), std::runtime_error);
            CHECK_THROWS_AS(buffer.emplace_front(99), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(buffer.capacity(), capacity);
            check_original_values(buffer);

            TThrowing::value_budget = -1;
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.emplace_back(99), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(buffer.capacity(), capacity);
            check_original_values(buffer);
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.emplace_front(99), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(buffer.capacity(), capacity);
            check_original_values(buffer);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_resize_default_exception_safety) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            buffer.reserve(5);
            TThrowing::default_budget = 1;
            CHECK_THROWS_AS(buffer.resize(5), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(buffer);
            TThrowing::default_budget = 1;
            CHECK_THROWS_AS(buffer.resize(7), std::runtime_error);
            CHECK_EQ(buffer.capacity(), size_t{5});
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(buffer);

            TThrowing::default_budget = -1;
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.resize(7), std::runtime_error);
            CHECK_EQ(buffer.capacity(), size_t{5});
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(buffer);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_resize_fill_exception_safety) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            buffer.reserve(5);
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.resize(5, buffer.front()), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            check_original_values(buffer);
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.resize(7, buffer.front()), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(buffer.capacity(), size_t{5});
            check_original_values(buffer);
            // Four copies for the added elements, then one successful relocation copy.
            TThrowing::copy_budget = 5;
            CHECK_THROWS_AS(buffer.resize(7, buffer.front()), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 3);
            CHECK_EQ(buffer.capacity(), size_t{5});
            check_original_values(buffer);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_assign_exception_safety_reallocation_and_construction) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            buffer.reserve(5);
            const TThrowing value(9);
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.assign(5, value), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 4);
            check_original_values(buffer);
            TThrowing::copy_budget = 1;
            CHECK_THROWS_AS(buffer.assign(8, value), std::runtime_error);
            CHECK_EQ(TThrowing::alive, 4);
            CHECK_EQ(buffer.capacity(), size_t{5});
            check_original_values(buffer);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_assign_basic_exception_guarantee) {
        TThrowing::reset();
        {
            auto buffer = make_throwing_buffer();
            buffer.reserve(5);
            const TThrowing value(9);
            TThrowing::assign_budget = 1;
            CHECK_THROWS_AS(buffer.assign(5, value), std::runtime_error);
            CHECK_EQ(buffer.size(), size_t{3});
            CHECK_EQ(buffer.capacity(), size_t{5});
            CHECK_EQ(TThrowing::alive, 4);
            CHECK_EQ(buffer[0].value, 9);
            CHECK_EQ(buffer[1].value, 2);
            CHECK_EQ(buffer[2].value, 3);
            TThrowing::assign_budget = 1;
            CHECK_THROWS_AS(buffer.assign(2, value), std::runtime_error);
            CHECK_EQ(buffer.size(), size_t{3});
            CHECK_EQ(TThrowing::alive, 4);
            TThrowing::assign_budget = -1;
            buffer.assign(2, value);
            CHECK_EQ(buffer.size(), size_t{2});
            CHECK_EQ(TThrowing::alive, 3);
        }
        CHECK_EQ(TThrowing::alive, 0);
        TThrowing::reset();
    }

    TEST_CASE(test_random_operations_against_std_deque) {
        TIntBuffer buffer;
        std::deque<int> expected;
        std::mt19937 generator(1337);

        for (size_t i = 0; i < 20000; ++i) {
            const auto operation = generator() % 13;
            const int value = static_cast<int>(generator() % 1000);
            const size_t count = static_cast<size_t>(generator() % 64);

            switch (operation) {
                case 0:
                    buffer.push_back(value);
                    expected.push_back(value);
                    break;
                case 1:
                    buffer.push_front(value);
                    expected.push_front(value);
                    break;
                case 2:
                    if (!expected.empty()) {
                        buffer.pop_back();
                        expected.pop_back();
                    }
                    break;
                case 3:
                    if (!expected.empty()) {
                        buffer.pop_front();
                        expected.pop_front();
                    }
                    break;
                case 4:
                    buffer.resize(count);
                    expected.resize(count);
                    break;
                case 5:
                    buffer.resize(count, value);
                    expected.resize(count, value);
                    break;
                case 6:
                    buffer.assign(count, value);
                    expected.assign(count, value);
                    break;
                case 7:
                    buffer.reserve(count);
                    break;
                case 8:
                    buffer.clear();
                    expected.clear();
                    break;
                case 9:
                    if (!expected.empty()) {
                        buffer.push_back(buffer.front());
                        expected.push_back(expected.front());
                    }
                    break;
                case 10:
                    if (!expected.empty()) {
                        buffer.push_front(buffer.back());
                        expected.push_front(expected.back());
                    }
                    break;
                case 11: {
                    TIntBuffer copy(buffer);
                    buffer = copy;
                    break;
                }
                case 12: {
                    TIntBuffer moved(std::move(buffer));
                    buffer = std::move(moved);
                    break;
                }
            }

            CHECK_EQ(buffer.size(), expected.size());
            CHECK(buffer.capacity() >= buffer.size());
            CHECK(buffer.empty() == expected.empty());
            CHECK(std::equal(buffer.cbegin(), buffer.cend(), expected.cbegin(), expected.cend()));
            const auto [first, second] = std::as_const(buffer).segments();
            CHECK_EQ(first.size() + second.size(), expected.size());
            size_t index = 0;
            for (auto segment : {first, second}) {
                for (int element : segment) {
                    CHECK_EQ(element, expected[index]);
                    ++index;
                }
            }
            if (!expected.empty()) {
                CHECK_EQ(buffer.front(), expected.front());
                CHECK_EQ(buffer.back(), expected.back());
            }
        }
    }

} // namespace NCommon::NStruct::NTests
