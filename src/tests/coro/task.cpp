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

auto tests::task_lifetime(test &t) -> async<bool>
{
	int counter = 0;

	// Task finishes before being abandoned
	auto task_ = [](raii_tracker) -> task<> {
		co_return;
	}(counter);
	TEST_CO_ASSERT(t, counter == 1);
	task_ = {};
	TEST_CO_ASSERT(t, counter == 0);

	// Task is moved
	task_ = [](raii_tracker) -> task<> {
		co_return;
	}(counter);
	TEST_CO_ASSERT(t, counter == 1);
	auto task_2 = std::move(task_);
	task_ = {};
	TEST_CO_ASSERT(t, counter == 1);
	task_2 = {};
	TEST_CO_ASSERT(t, counter == 0);

	// Task finishes after being abandoned
	co_barrier ready;
	task_ = [](raii_tracker, co_barrier &barrier) -> task<> {
		co_await barrier;
		co_return;
	}(counter, ready);
	TEST_CO_ASSERT(t, counter == 1);
	task_ = {};
	TEST_CO_ASSERT(t, counter == 1);
	ready();
	std::this_thread::sleep_for(20ms);
	TEST_CO_ASSERT(t, counter == 0);
	co_return true;
}

auto tests::task_awaitqueue(test& t) -> async<bool>
{
	constexpr int num_awaiters = 1 << 8;
	std::promise<void> ready;
	coro::async<int> awaiters[num_awaiters]{};
	int half_size = std::ranges::size(awaiters);
	auto half_values = std::to_array({
		std::ranges::subrange(awaiters, awaiters + half_size),
		std::ranges::subrange(awaiters + half_size, awaiters + num_awaiters)
	});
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
	for (auto [i, value] : std::views::zip(std::views::iota(0, half_size), half_values[0]))
	{
		TEST_CO_ASSERT(t, co_await value == 42 * (i + 1));
	}

	TEST_CO_ASSERT(t, counter == half_size);

	// Generate and send the second batch after activating the task
	std::ranges::generate(half_values[1], std::bind_front(generator, std::ref(task_to_await), std::ref(counter)));
	for (auto [i, value] : std::views::zip(std::views::iota(half_size, num_awaiters), half_values[1]))
	{
		TEST_CO_ASSERT(t, co_await value == 42 * ((half_size + i) + 1));
	}

	TEST_CO_ASSERT(t, counter == num_awaiters);
	co_return true;
}

auto tests::task_race(test& t) -> async<bool>
{
	static constexpr int num_threads = 32;
	static constexpr int num_runs = 32;
	std::atomic<int>     counter;

	for (int i = 0; i < num_runs; ++i)
	{
		std::promise<void> ready;
		std::thread task_thread;
		std::thread threads[num_threads];
		int         thread_results[num_threads]{};
	
		task<int> task_to_await = [](std::future<void> barrier, std::thread& th) -> task<int> {
			auto result = co_await async<int>([&th, &barrier](std::invocable<int> auto callback) -> void {
				th = std::thread([cb = std::move(callback), &barrier]() mutable {
					barrier.wait();
					cb(42);
				});
			});
			co_return result;
		}(ready.get_future(), task_thread);

		for (int j = 0; j < num_threads; ++j)
		{
			threads[j] = std::thread([&task_to_await, &counter, &thread_results, j]() {
				std::promise<void> done;
				auto future = done.get_future();
				[](std::promise<void> done, std::atomic<int>& c, task<int>& t, int& res) -> coro::job {
					res = co_await t;
					++c;
					done.set_value();
				}(std::move(done), counter, task_to_await, thread_results[j]);
				future.wait();
			});
		}
		ready.set_value();
		for (int j = 0; j < num_threads; ++j)
		{
			threads[j].join();
			TEST_CO_ASSERT(t, thread_results[j] == 42);
		}
		task_thread.join();
	}
	TEST_CO_ASSERT(t, counter == num_threads * num_runs);
	counter = 0;
	co_return true;
}

auto tests::task_abandon(test& t) -> async<bool>
{
	co_barrier ready;
	std::atomic<bool>  result  = false;
	task<>             my_task = [](co_barrier& ready, std::atomic<bool>& flag) -> task<> {
		co_await ready;
		flag = true;
	}(ready, result);
	my_task = {};
	ready();
	std::this_thread::sleep_for(100ms);
	TEST_CO_ASSERT(t, result == true);
	co_return true;
}

auto tests::shared_task_copy(test& t) -> async<bool>
{
	auto foo = []() -> async<int> {
		co_return 42;
	}();
	coro::shared_task<int> shared_1 = share(std::move(foo));
	auto shared_2 = shared_1;
	TEST_CO_ASSERT(t, co_await shared_1 == 42);
	TEST_CO_ASSERT(t, co_await shared_2 == 42);
	(co_await shared_1) = 43;
	TEST_CO_ASSERT(t, co_await shared_2 == 43);
	co_return true;
}

auto tests::shared_task_refcount(test& t) -> async<bool>
{
	int counter = 0;
	auto foo = [](raii_tracker) -> coro::shared_task<int> {
		co_return 42;
	}(raii_tracker(counter));
	debug_print("foo created: {:p}", (void*)(&foo));
	TEST_CO_ASSERT(t, counter == 1);
	coro::shared_task<int> shared_1 = std::move(foo);
	debug_print("shared_1 created: {:p}", (void*)(&shared_1));
	TEST_CO_ASSERT(t, counter == 1);
	/*
	auto shared_2 = shared_1;
	debug_print("shared_2 created: {:p}", (void*)(&shared_2));
	TEST_CO_ASSERT(t, counter == 1);
	shared_1 = {};
	debug_print("shared_1 destroyed: {:p}", (void*)(&shared_1));
	TEST_CO_ASSERT(t, counter == 1);
	shared_2 = {};
	debug_print("shared_2 destroyed: {:p}", (void*)(&shared_2));
	TEST_CO_ASSERT(t, counter == 0);
	*/
	co_return true;
}

}
