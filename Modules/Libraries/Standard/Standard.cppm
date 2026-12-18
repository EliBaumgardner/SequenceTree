module;

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <latch>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

export module SequenceTree.Standard;

/*
    SequenceTree.Standard exports the C++ standard library names SequenceTree's code names,
    so a unit imports this module instead of including their headers. A name declared in an
    imported module's global module fragment is never visible to the importer, so without it
    every unit would repeat its own standard includes. Macros never cross an import: a unit
    that uses assert or a locale category still includes <cassert> or <clocale>.

    cmake/GenerateLibraryModules.py writes this file from the std:: names in Modules/ and
    Tests/, checked against the C++ library headers the build uses. It exports only those
    names, because every standard library declares the names the code compiles against but
    each one declares different extras. Run it again after code names a standard name it did
    not use before, and add the name's header to STANDARD_HEADERS if it is new, rather than
    editing the names here.
*/

export
{
using ::operator new;
using ::operator delete;
using ::operator new[];
using ::operator delete[];
}

export namespace std
{
using std::abs;
using std::align_val_t;
using std::any_of;
using std::array;
using std::atomic;
using std::back_inserter;
using std::bit_ceil;
using std::byte;
using std::ceil;
using std::chars_format;
using std::clamp;
using std::copy;
using std::copy_n;
using std::countr_zero;
using std::deque;
using std::distance;
using std::erase;
using std::erase_if;
using std::errc;
using std::exception;
using std::fabs;
using std::fill_n;
using std::find;
using std::find_if;
using std::floor;
using std::free;
using std::from_chars;
using std::function;
using std::get;
using std::getenv;
using std::getline;
using std::initializer_list;
using std::int16_t;
using std::int64_t;
using std::intmax_t;
using std::intptr_t;
using std::invocable;
using std::is_scoped_enum_v;
using std::isfinite;
using std::isnan;
using std::istringstream;
using std::latch;
using std::make_shared;
using std::make_unique;
using std::map;
using std::max;
using std::memory_order_acquire;
using std::memory_order_relaxed;
using std::memory_order_release;
using std::memory_order_seq_cst;
using std::min;
using std::move;
using std::next;
using std::nullopt;
using std::numeric_limits;
using std::operator!=;
using std::operator+;
using std::operator-;
using std::operator<;
using std::operator<=;
using std::operator<=>;
using std::operator==;
using std::operator>;
using std::operator>=;
using std::optional;
using std::pair;
using std::partial_ordering;
using std::pow;
using std::printf;
using std::ptrdiff_t;
using std::reference_wrapper;
using std::remove_pointer_t;
using std::round;
using std::set;
using std::setlocale;
using std::shared_ptr;
using std::signbit;
using std::sin;
using std::size_t;
using std::snprintf;
using std::span;
using std::sqrt;
using std::stable_sort;
using std::string;
using std::string_view;
using std::strlen;
using std::strong_ordering;
using std::swap;
using std::thread;
using std::to_array;
using std::to_chars;
using std::to_chars_result;
using std::to_string;
using std::to_underlying;
using std::tuple_element;
using std::tuple_size;
using std::type_info;
using std::uint32_t;
using std::uint64_t;
using std::uintmax_t;
using std::uintptr_t;
using std::unique_ptr;
using std::unordered_map;
using std::unordered_set;
using std::vector;
using std::weak_ordering;
using std::weak_ptr;
namespace views = ranges::views;
}

export namespace std::chrono
{
using std::chrono::milliseconds;
using std::chrono::seconds;
using std::chrono::steady_clock;
}

export namespace std::ranges
{
using std::ranges::adjacent_find;
using std::ranges::all_of;
using std::ranges::any_of;
using std::ranges::binary_search;
using std::ranges::copy;
using std::ranges::count;
using std::ranges::count_if;
using std::ranges::distance;
using std::ranges::fill;
using std::ranges::find;
using std::ranges::find_if;
using std::ranges::greater;
using std::ranges::is_sorted;
using std::ranges::lower_bound;
using std::ranges::move;
using std::ranges::none_of;
using std::ranges::pop_heap;
using std::ranges::push_heap;
using std::ranges::reverse;
using std::ranges::set_union;
using std::ranges::sort;
using std::ranges::stable_sort;
using std::ranges::unique;
}

export namespace std::ranges::views
{
using std::ranges::views::filter;
using std::ranges::views::take;
using std::ranges::views::transform;
}

export namespace std::this_thread
{
using std::this_thread::sleep_for;
}

#if defined(__GLIBCXX__)
export namespace __gnu_cxx
{
using __gnu_cxx::operator==;
using __gnu_cxx::operator<=>;
using __gnu_cxx::operator+;
using __gnu_cxx::operator-;
}
#endif

#if defined(_LIBCPP_VERSION)
export namespace std::ranges
{
using std::ranges::operator|;
}
#endif
