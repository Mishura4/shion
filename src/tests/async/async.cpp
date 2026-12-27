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

using namespace std::chrono_literals;

namespace shion
{

bool tests::async_void(test& t)
{
	auto async = shion::async<>{[](std::invocable auto callback) -> void {
		callback();
	}};
	TEST_ASSERT(t, async.await_ready());
	return true;
}

bool tests::async_value(test &t)
{
	auto async = shion::async<int>{[](std::invocable<int> auto callback) -> void {
		callback(42);
	}};
	TEST_ASSERT(t, async.await_ready());
	TEST_ASSERT(t, async.get() == 42);
	return true;
}

bool tests::async_reference(test &t)
{
	auto var = 42;
	auto async = shion::async<int&>{[&](std::invocable<int&> auto callback) -> void {
		callback(var);
	}};
	TEST_ASSERT(t, async.await_ready());
	TEST_ASSERT(t, async.get() == 42);
	return true;
}

bool tests::async_move(test& t)
{
	auto async = shion::async<int>{[](std::invocable<int> auto callback) -> void {
		callback(42);
	}};
	auto async2 = std::move(async);
	TEST_ASSERT(t, !async.valid());
	TEST_ASSERT(t, async2.await_ready());
	TEST_ASSERT(t, async2.get() == 42);
	return true;
}

bool tests::async_callback_move(test& t)
{
	auto async = shion::async<int>{[](std::invocable<int> auto callback) -> void {
		auto cb = std::move(callback);
		cb(42);
	}};
	auto async2 = std::move(async);
	TEST_ASSERT(t, !async.valid());
	TEST_ASSERT(t, async2.await_ready());
	TEST_ASSERT(t, async2.get() == 42);
	return true;
}

bool tests::async_thread(test& t)
{
	std::jthread thread;
	auto async = shion::async<int>{[&thread](std::invocable<int> auto callback) -> void {
		thread = std::jthread([cb = std::move(callback)]() mutable {
			std::this_thread::sleep_for(100ms);
			cb(67);
		});
	}};
	TEST_ASSERT(t, !async.await_ready());
	std::this_thread::sleep_for(400ms);
	TEST_ASSERT(t, async.await_ready());
	TEST_ASSERT(t, async.get() == 67);
	return true;
}

auto tests::async_await(test& t) -> async<bool>
{
	std::thread        thread;
	auto               async = shion::async<int>{[&thread](std::invocable<int> auto callback) -> void {
		thread = std::thread([cb = std::move(callback)]() mutable {
			std::this_thread::sleep_for(200ms);
			cb(67);
		});
		thread.detach();
	}};
	TEST_CO_ASSERT(t, !async.await_ready());
	co_await async;
	TEST_CO_ASSERT(t, async.await_ready());
	TEST_CO_ASSERT(t, async.get() == 67);
	co_return true;
}

/*
template <auto>
struct incrementer
{
	alignas(64) inline static std::atomic<int> incremented = 0;
	alignas(64) inline static std::atomic<int> decremented = 0;
	bool owns = true;
		
	incrementer() { ++incremented; }
	incrementer(incrementer&& other) noexcept : owns(std::exchange(other.owns, false))
	{
	}

	auto operator=(incrementer&& other) noexcept -> incrementer&
	{
		owns = std::exchange(other.owns, false);
		return *this;
	}

	~incrementer()
	{
		if (owns)
			++decremented;
	}
};
*/

bool tests::async_dangling(test& t)
{
	/*
	using inc = incrementer<__COUNTER__>;
	std::promise<void> promise;
	std::future<void>  future = promise.get_future();
	std::jthread       thread;
	{
		auto async = shion::async<inc>{
			[&thread, p = std::move(promise)](std::invocable<inc> auto callback) mutable -> void
			{
				thread = std::jthread([cb = std::move(callback), p = std::move(p)]() mutable {
					std::this_thread::sleep_for(2s);
					cb(inc{});
					p.set_value_at_thread_exit();
				});
			}
		};
	}
	auto result = future.wait_for(4s);
	TEST_ASSERT(t, result == std::future_status::ready);
	TEST_ASSERT(t, inc::incremented == inc::decremented);
	*/
	return true;
}

bool tests::async_destruction(test& t)
{
	return true;
}

}
