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

auto tests::task_completed(test &t) -> async<bool>
{
	auto task_ = []() -> task<int> {
		co_return 42;
	}();
	TEST_CO_ASSERT(t, co_await task_ == 42);
	co_return true;
}

auto tests::task_reawait(test &t) -> async<bool>
{
	auto task_ = []() -> task<int> {
		co_return 42;
	}();
	for (int i = 0; i < 42; ++i)
	{
		TEST_CO_ASSERT(t, co_await task_ == 42);
	}
	co_return true;
}

auto tests::task_await(test &t) -> async<bool>
{
	std::thread th;
	auto foo = async<int>([&th](std::invocable<int> auto callback) -> void {
		th = std::thread([cb = std::move(callback)]() mutable {
			std::this_thread::sleep_for(100ms);
			cb(42);
		});
		th.detach();
	});
	auto task_ = [](async<int>& a) -> task<int> {
		int value = co_await a;
		co_return value;
	}(foo);
	TEST_CO_ASSERT(t, !task_.await_ready());
	TEST_CO_ASSERT(t, co_await task_ == 42);
	co_return true;
}

auto tests::task_is_eager(test &t) -> async<bool>
{
	auto task_ = []() -> task<int> {
		co_return 42;
	}();
	TEST_CO_ASSERT(t, task_.await_ready());
	TEST_CO_ASSERT(t, *task_ == 42);
	co_return true;
}

auto tests::task_awaitqueue(test& t) -> async<bool>
{
	constexpr int num_awaiters = 1 << 8;
	std::promise<void> ready;
	coro::async<int> awaiters[num_awaiters]{};
	int half_size = std::ranges::size(awaiters);
	auto half_values = std::views::chunk(awaiters, half_size);
	std::jthread thread;
	
	task<int> task_to_await = [](std::future<void> barrier, std::jthread& th) -> task<int> {
		auto result = co_await async<int>([&th, &barrier](std::invocable<int> auto callback) -> void {
			th = std::jthread([cb = std::move(callback), &barrier]() mutable {
				barrier.wait();
				cb(42);
			});
			th.detach();
		});
		co_return result;
	}(ready.get_future(), thread);

	int counter = 0;
	auto generator = [](task<int>& t, int& c) -> async<int> {
		auto value = co_await t;
		++c;
		co_return value * c;
	};

	// Generate and send the first batch before activating the task
	std::ranges::generate(half_values[0], std::bind_front(generator, std::ref(task_to_await), std::ref(counter)));
	TEST_CO_ASSERT(t, counter == 0);

	// Activate the task, check the first batch
	ready.set_value();
	for (auto [i, value] : std::views::enumerate(half_values[0]))
	{
		TEST_CO_ASSERT(t, co_await value == 42 * (i + 1));
	}

	TEST_CO_ASSERT(t, counter == half_size);

	// Generate and send the second batch after activating the task
	std::ranges::generate(half_values[1], std::bind_front(generator, std::ref(task_to_await), std::ref(counter)));
	for (auto [i, value] : std::views::enumerate(half_values[1]))
	{
		TEST_CO_ASSERT(t, co_await value == 42 * ((half_size + i) + 1));
	}

	TEST_CO_ASSERT(t, counter == num_awaiters);
	co_return true;
}

}
