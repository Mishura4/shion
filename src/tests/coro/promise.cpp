//
// Created by miuna on 12/27/2026.
//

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
#include <thread>
#include <chrono>
#include <future>
#endif

#include "../tests.hpp"

module shion.tests;

#if SHION_IMPORT_STD
import std;
#endif

import shion;

using namespace std::chrono_literals;

namespace shion
{

bool tests::promise_value(test& t)
{
	debug_print("promise_value");
	promise<int> p;
	auto a = p.get_awaitable();
	p.emplace_value(42);
	TEST_ASSERT(t, a.await_ready());
	TEST_ASSERT(t, a.get() == 42);
	return true;
}

bool tests::promise_await(test& t)
{
	bool success = false;
	promise<int> p;
	auto a = p.get_awaitable();
	[](awaitable<int> a, bool& flag) -> coro::job {
		if (co_await a == 42)
			flag = true;
	}(std::move(a), success);
	p.emplace_value(42);
	TEST_ASSERT(t, success);
	return true;
}

bool tests::promise_lifetime(test& t)
{
	int counter = 0;
	promise<raii_tracker> p;
	p.emplace_value(counter);
	TEST_ASSERT(t, counter == 1);
	p = promise<raii_tracker>{empty{}};
	TEST_ASSERT(t, counter == 0);
	return true;
}

auto tests::promise_cancel(test& t) -> async<bool>
{
	bool success = false;
	bool failure = false;
	promise<int> p;
	auto a = p.get_awaitable();
	[](awaitable<int> a, bool& s_flag, bool& f_flag) -> coro::job {
		try
		{
			if (co_await a == 42)
				f_flag = true;
		}
		catch (const task_cancelled_exception&)
		{
			s_flag = true;
		}
	}(std::move(a), success, failure);
	p = {};
	TEST_CO_ASSERT(t, success == true);
	TEST_CO_ASSERT(t, failure == false);
	co_return true;
}

}
