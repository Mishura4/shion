module;

#include <filesystem>
#include <source_location>
#include <string>
#include <utility>
#include <type_traits>
#include <functional>
#include <optional>
#include <vector>
#include <chrono>

#include "tests.hpp"

export module shion.tests:suite;

import shion;

export namespace shion::tests {

inline const auto failure_str = "[\u001b[31mFAILURE\u001b[0m]";
inline const auto timeout_str = "[\u001b[31mTIMEOUT\u001b[0m]";
inline const auto not_executed_str = "[\u001b[31mNOT EXECUTED\u001b[0m]";
inline const auto starting_str = "[\u001b[94mSTARTING\u001b[0m]";
inline const auto skipped_str = "[\u001b[33mSKIPPED\u001b[0m]";
inline const auto success_str = "[\u001b[32mSUCCESS\u001b[0m]";

struct raii_tracker
{
	int* c;

	raii_tracker();
	raii_tracker(raii_tracker&& t) noexcept : c(std::exchange(t.c, nullptr)) {}
	raii_tracker(int& counter) : c(&counter) { ++(*c); }
	~raii_tracker()
	{
		if (c)
			--*c;
	}

	raii_tracker &operator=(raii_tracker&& t) noexcept {
		c = std::exchange(t.c, nullptr);
		return *this;
	}
};

class test {
public:
	enum class status {
		not_executed,
		skipped,
		started,
		success,
		failure,
		timeout
	};

	test() = default;
	
	test(std::string n, std::function<bool(test&)> fun);
	test(std::string n, std::function<async<bool>(test&)> fun);

	test(const test &) = delete;
	test(test&&) = default;

	test& operator=(const test&) = delete;
	test& operator=(test&&) = default;
	~test() = default;

	void fail(std::string reason = {}, const std::source_location &where = std::source_location::current());
	void success();
	void skip(std::string reason = {}, const std::source_location &where = std::source_location::current());
	auto run() -> async<>;

	status get_status() const noexcept;
	auto get_duration() const noexcept -> std::chrono::duration<double, std::milli>;
	const std::string& get_name() const noexcept;

private:
	app_time start_time;
	app_time end_time;
	std::string name = {};
	std::function<async<bool>(test&)> fun = {};
	status state = status::not_executed;
};

struct test_suite {
	std::string name;
	std::vector<test> tests;

	template <typename Fun>
	requires (std::is_invocable_r_v<void, Fun, test&>)
	test &make_test(std::string n, Fun fun) {
		return (tests.emplace_back(std::move(n), std::forward<Fun>(fun)));
	}
};

std::vector<test_suite> init();

inline std::optional<logger> g_logger;

test_suite &make_test_suite(std::string name);

struct test_failure_exception : shion::internal_exception {
	using internal_exception::internal_exception;
};

template <typename It>
constexpr bool test_weakly_incrementable(test& t)
{
	TEST_ASSERT(t, std::movable<It>);
	TEST_ASSERT(t, (requires { typename std::iter_difference_t<It>; }));
	TEST_ASSERT(t, (requires { requires integer_like<std::iter_difference_t<It>>; }));
	TEST_ASSERT(t, (requires (It i) { { ++i } -> std::same_as<It&>; }));
	TEST_ASSERT(t, (requires (It i) { ++i; }));
	// can fail below in the rare care that std::iter_difference_t satisfies integer_like
	// but not is-integer-like (https://cppreference.com/cpp/iterator/is-integer-like)
	TEST_ASSERT(t, std::weakly_incrementable<It>);
	return true;
}

template <typename It>
constexpr bool test_incrementable(test& t)
{
	TEST_ASSERT(t, std::regular<It>);
	TEST_ASSERT(t, test_weakly_incrementable<It>(t));
	TEST_ASSERT(t, (requires (It i) { { i++ } -> std::same_as<It>; }));
	return true;
}

template <typename It>
constexpr bool test_input_or_output_iterator(test& t)
{
	TEST_ASSERT(t, test_weakly_incrementable<It>(t));
	TEST_ASSERT(t, requires (It i) { { *i } -> shion::referenceable; });
	TEST_ASSERT(t, std::input_or_output_iterator<It>); // fails before, never here
	return true;
}

template <typename It>
constexpr bool test_indirectly_readable(test& t)
{
	TEST_ASSERT(t, requires (const It it) { typename std::iter_value_t<It>; });
	TEST_ASSERT(t, requires (const It it) { typename std::iter_reference_t<It>; });
	TEST_ASSERT(t, requires (const It it) { typename std::iter_rvalue_reference_t<It>; });
	TEST_ASSERT(t, requires (const It it) { { *it } -> std::same_as<std::iter_reference_t<It>>; });
	TEST_ASSERT(t, requires (const It it) { { std::ranges::iter_move(it) } -> std::same_as<std::iter_rvalue_reference_t<It>>; });
	TEST_ASSERT(t, (std::common_reference_with<std::iter_reference_t<It>&&, std::iter_value_t<It>&>));
	TEST_ASSERT(t, (std::common_reference_with<std::iter_reference_t<It>&&, std::iter_rvalue_reference_t<It>>));
	TEST_ASSERT(t, (std::common_reference_with<std::iter_rvalue_reference_t<It>&&, const std::iter_value_t<It>&>));
	TEST_ASSERT(t, std::indirectly_readable<It>); // fails before, never here
	return true;
}

template <typename It, typename V>
constexpr bool test_indirectly_writable(test& t)
{
	TEST_ASSERT(t, requires (It&& i, V&& v) { *i = std::forward<V>(v); });
	TEST_ASSERT(t, requires (It&& i, V&& v) { *std::forward<It>(i) = std::forward<V>(v); });
	TEST_ASSERT(t, requires (It&& i, V&& v) { const_cast<const std::iter_reference_t<It>&&>(*i) = std::forward<V>(v); });
	TEST_ASSERT(t, requires (It&& i, V&& v) { const_cast<const std::iter_reference_t<It>&&>(*std::forward<It>(i)) = std::forward<V>(v); });
	TEST_ASSERT(t, (std::indirectly_writable<It, V>));
	return true;
}

template <typename It, typename Value = void>
constexpr bool test_input_iterator(test& t)
{
	TEST_ASSERT(t, test_input_or_output_iterator<It>(t));
	TEST_ASSERT(t, test_indirectly_readable<It>(t));
	if constexpr (std::indirectly_readable<It> && !std::is_void_v<Value>)
	{
		TEST_ASSERT(t, requires (It it) { { *it } -> std::convertible_to<Value>; });
	}
	// can fail below due to ITER_CONCEPT requirement. https://cppreference.com/cpp/iterator/input_iterator
	TEST_ASSERT(t, std::input_iterator<It>);
	return true;
}

template <typename It, typename Value>
constexpr bool test_output_iterator(test& t)
{
	TEST_ASSERT(t, test_input_or_output_iterator<It>(t));
	TEST_ASSERT(t, (test_indirectly_writable<It, Value>(t)));
	TEST_ASSERT(t, requires (It i, Value&& v) { *i++ = std::forward<Value>(v); });
	TEST_ASSERT(t, (std::output_iterator<It, Value>)); // fails before, never here
	return true;
}

template <typename Se, typename It>
constexpr bool test_sentinel_for(test& t)
{
	TEST_ASSERT(t, std::semiregular<Se>);
	TEST_ASSERT(t, test_input_or_output_iterator<It>(t));
	TEST_ASSERT(t, (weakly_equality_comparable_with<Se, It>));
	TEST_ASSERT(t, (std::sentinel_for<Se, It>)); // fails before, never here
	return true;
}

template <typename Se, typename It>
constexpr bool test_sized_sentinel_for(test& t)
{
	using sentinel = std::remove_cv_t<Se>;
	using iterator = std::remove_cv_t<It>;
	TEST_ASSERT(t, (test_sentinel_for<Se, It>(t)));
	TEST_ASSERT(t, !(std::disable_sized_sentinel_for<sentinel, iterator>));
	TEST_ASSERT(t, requires (const It& i, const Se& s) { { s - i } -> std::same_as<std::iter_difference_t<It>>; });
	TEST_ASSERT(t, requires (const It& i, const Se& s) { { i - s } -> std::same_as<std::iter_difference_t<It>>; });
	TEST_ASSERT(t, (std::sized_sentinel_for<Se, It>)); // fails before, never here
	return true;
}

template <typename It, typename Value = void>
constexpr bool test_forward_iterator(test& t)
{
	TEST_ASSERT(t, (test_input_iterator<It, Value>(t)));
	TEST_ASSERT(t, test_incrementable<It>(t));
	TEST_ASSERT(t, (std::sentinel_for<It, It>));
	// can fail below due to ITER_CONCEPT requirement. https://cppreference.com/cpp/iterator/forward_iterator
	TEST_ASSERT(t, std::forward_iterator<It>);
	return true;
}

template <typename It, typename Value = void>
constexpr bool test_bidirectional_iterator(test& t)
{
	TEST_ASSERT(t, (test_forward_iterator<It, Value>(t)));
	TEST_ASSERT(t, (requires (It i) { { --i } -> std::same_as<It&>; }));
	TEST_ASSERT(t, (requires (It i) { { i-- } -> std::same_as<It>; }));
	// can fail below due to ITER_CONCEPT requirement. https://cppreference.com/cpp/iterator/bidirectional_iterator
	TEST_ASSERT(t, std::bidirectional_iterator<It>);
	return true;
}

template <typename It, typename Value = void>
constexpr bool test_random_access_iterator(test& t)
{
	TEST_ASSERT(t, (test_bidirectional_iterator<It, Value>(t)));
	TEST_ASSERT(t, std::totally_ordered<It>);
	TEST_ASSERT(t, (test_sized_sentinel_for<It, It>(t)));
	TEST_ASSERT(t, (requires (It i, std::iter_difference_t<It> n) { { i += n } -> std::same_as<It&>; }));
	TEST_ASSERT(t, (requires (const It i, std::iter_difference_t<It> n) { { i + n } -> std::same_as<It>; }));
	TEST_ASSERT(t, (requires (const It i, std::iter_difference_t<It> n) { { n + i } -> std::same_as<It>; }));
	TEST_ASSERT(t, (requires (It i, std::iter_difference_t<It> n) { { i -= n } -> std::same_as<It&>; }));
	TEST_ASSERT(t, (requires (const It i, std::iter_difference_t<It> n) { { i - n } -> std::same_as<It>; }));
	TEST_ASSERT(t, (requires (const It i, const It j) { { i - j } -> std::same_as<std::iter_difference_t<It>>; }));
	TEST_ASSERT(t, (requires (const It i, std::iter_difference_t<It> n) { { i[n] } -> std::same_as<std::iter_reference_t<It>>; }));
	// can fail below due to ITER_CONCEPT requirement. https://cppreference.com/cpp/iterator/random_access_iterator
	TEST_ASSERT(t, std::random_access_iterator<It>);
	return true;
}

template <typename Range>
constexpr bool test_range(test& t)
{
	if constexpr (requires { requires std::forward_iterator<std::ranges::iterator_t<Range>>; })
	{
		TEST_ASSERT(t, requires (const Range& r) { { std::ranges::begin(r) } -> weakly_equality_preserving; } );
	}
	else
	{
		TEST_ASSERT(t, requires (Range& r) { std::ranges::begin(r); });
	}
	TEST_ASSERT(t, requires (Range& r) { std::ranges::end(r); });
	TEST_ASSERT(t, std::ranges::range<Range>);
	return true;
}

template <typename Range, typename Value = void>
constexpr bool test_input_range(test& t)
{
	TEST_ASSERT(t, test_range<Range>(t));
	if constexpr (std::ranges::range<Range>)
	{
		TEST_ASSERT(t, test_input_iterator<std::ranges::iterator_t<Range>>(t));
		if constexpr (!std::is_void_v<Value>)
		{
			TEST_ASSERT(t, requires (std::ranges::iterator_t<Range> it) { { *it } -> std::convertible_to<Value>; });
		}
	}
	TEST_ASSERT(t, std::ranges::input_range<Range>);
	return true;
}

template <typename Range, typename Value>
constexpr bool test_output_range(test& t)
{
	TEST_ASSERT(t, test_range<Range>(t));
	if constexpr (std::ranges::range<Range>)
	{
		TEST_ASSERT(t, (test_output_iterator<std::ranges::iterator_t<Range>, Value>(t)));
	}
	TEST_ASSERT(t, (std::ranges::output_range<Range, Value>));
	return true;
}

template <typename Range, typename Value = void>
constexpr bool test_forward_range(test& t)
{
	TEST_ASSERT(t, test_range<Range>(t));
	if constexpr (std::ranges::range<Range>)
	{
		TEST_ASSERT(t, (test_forward_iterator<std::ranges::iterator_t<Range>, Value>(t)));
	}
	TEST_ASSERT(t, std::ranges::forward_range<Range>);
	return true;
}

template <typename Range, typename Value = void>
constexpr bool test_bidirectional_range(test& t)
{
	TEST_ASSERT(t, (test_forward_range<Range, Value>(t)));
	if constexpr (std::ranges::range<Range>)
	{
		TEST_ASSERT(t, (test_bidirectional_iterator<std::ranges::iterator_t<Range>, Value>(t)));
	}
	TEST_ASSERT(t, std::ranges::bidirectional_range<Range>);
	return true;
}

template <typename Range, typename Value = void>
constexpr bool test_random_access_range(test& t)
{
	TEST_ASSERT(t, (test_bidirectional_range<Range, Value>(t)));
	if constexpr (std::ranges::range<Range>)
	{
		TEST_ASSERT(t, (test_random_access_iterator<std::ranges::iterator_t<Range>, Value>(t)));
	}
	TEST_ASSERT(t, std::ranges::random_access_range<Range>);
	return true;
}

template <typename Range>
constexpr bool test_sized_range(test& t)
{
	TEST_ASSERT(t, (test_range<Range>(t)));
	TEST_ASSERT(t, requires (Range& range) { { std::ranges::size(range) } -> std::same_as<std::ranges::range_size_t<Range>>; });
	TEST_ASSERT(t, std::ranges::sized_range<Range>);
	return true;
}

} // namespace shion::tests
