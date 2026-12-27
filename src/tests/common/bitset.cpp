module;

#include <shion/common/defines.hpp>

#if !SHION_IMPORT_STD
#include <cstddef>
#include <bit>
#include <string>
#include <array>
#include <tuple>
#include <span>
#include <variant>
#include <coroutine>
#include <algorithm>
#include <ranges>
#include <vector>
#include <functional>
#include <chrono>
#include <thread>
#include <future>
#include <atomic>
#endif

#include "../tests.hpp"

module shion.tests;

#if SHION_IMPORT_STD
import std;
#endif

import shion;

namespace shion
{

template <typename Range>
bool test_set(tests::test& t)
{
	if constexpr (std::ranges::input_range<Range>)
	{
		using diff_t = std::ranges::range_difference_t<Range>;
		auto r = Range{};
		TEST_ASSERT(t, std::ranges::size(r) == std::tuple_size<Range>::value);
		bool v = true;
		std::ranges::generate(r, [&v]() { return std::exchange(v, !v); });
		v = true;
		diff_t d = 0;
		for (bool b : r)
		{
			++d;
			TEST_ASSERT(t, b == v);
			v = !v;
		}
		TEST_ASSERT(t, d == std::ranges::distance(r));
		v = true;
		for (diff_t i = 0; i < d; ++i)
		{
			TEST_ASSERT(t, r[i] == v);
			r[i] = false;
			v = !v;
		}
		return true;
	}
	else
	{
		return false;
	}
}

bool tests::bitset_operations(test& t)
{
	using set = bitset<128>;
	set b;

	TEST_ASSERT(t, !static_cast<bool>(b));
	b[2] = true;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] = false;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, !b[3]);

	b[2] = ~b[2];
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] = ~b[2];
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, !b[3]);
	
	b[2] |= true;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] |= false;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	
	b[2] &= true;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] &= false;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, !b[3]);
	
	b[2] ^= false;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] ^= true;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] ^= false;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, b[2]);
	TEST_ASSERT(t, !b[3]);
	b[2] ^= true;
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, !b[3]);
	
	b[2] = true;
	using std::swap;
	swap(b[2], b[3]);
	TEST_ASSERT(t, !b[1]);
	TEST_ASSERT(t, !b[2]);
	TEST_ASSERT(t, b[3]);
	TEST_ASSERT(t, !b[4]);
	
	b = {};
	b[0] = true;
	TEST_ASSERT(t, !b[set::BITS_PER_BLOCK]);
	
	b = {};
	b[set::BITS_PER_BLOCK] = true;
	TEST_ASSERT(t, b[set::BITS_PER_BLOCK]);
	TEST_ASSERT(t, !b[0]);
	return true;
}

bool tests::bitset_range(test& t)
{
	using set = bitset<128>;
	TEST_ASSERT(t, (test_random_access_range<set, bool>(t)));
	TEST_ASSERT(t, (test_random_access_range<const set, bool>(t)));
	TEST_ASSERT(t, (test_sized_range<set>(t)));
	
	using iterator = set::iterator;
	using const_iterator = set::const_iterator;
	TEST_ASSERT(t, (test_sized_sentinel_for<std::default_sentinel_t, iterator>(t)));
	TEST_ASSERT(t, (test_sized_sentinel_for<std::default_sentinel_t, const_iterator>(t)));
	
	TEST_ASSERT(t, (test_output_range<set, bool>(t)));
	TEST_ASSERT(t, (test_output_range<set, set::reference>(t)));
	TEST_ASSERT(t, (test_output_range<set, set::const_reference>(t)));
	// TEST_ASSERT(t, test_set<set>(t));
	return true;
}

}