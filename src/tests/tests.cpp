module;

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
#include <filesystem>
#include <source_location>
#include <sstream>
#include <chrono>
#include <functional>
#include <coroutine>
#endif

#include "tests.hpp"

module shion.tests;

#if SHION_IMPORT_STD
import std;
#endif

import shion;

#define SHION_MAKE_TEST(suite, fun) suite.make_test(#fun, &fun);

namespace shion::tests
{

std::vector<test_suite> init() {
	std::vector<test_suite> ret;

	auto& common = ret.emplace_back("Common");
	common.make_test("bitset operations", &bitset_operations);
	common.make_test("bitset range", &bitset_range);

	auto& containers = ret.emplace_back("Containers");
	containers.make_test("hive with trivial type", &hive_test_trivial);
	containers.make_test("hive with non-trivial type", &hive_test_nontrivial);

	containers.make_test("concurrent flush simple", &concurrent_flush_simple);
	containers.make_test("concurrent flush order", &concurrent_flush_order);
	containers.make_test("concurrent flush state machine", &concurrent_flush_state_machine);

	auto& coro = ret.emplace_back("Coro");
	
	coro.make_test("enumerator finite", &enumerator_finite);
	coro.make_test("enumerator infinite", &enumerator_infinite);
	coro.make_test("enumerator references", &enumerator_references);
	coro.make_test("enumerator destructions", &enumerator_destructions);
	coro.make_test("enumerator exceptions", &enumerator_exceptions);

	/*
	coro.make_test("state_machine simple generator", &state_machine_generator);
	coro.make_test("state_machine awaitable", &state_machine_coroutine);
	coro.make_test("state_machine continuation", &state_machine_continuation);
	*/

	coro.make_test("event_hook_simple", &event_hook_simple);
	coro.make_test("event_hook_order", &event_hook_order);
	coro.make_test("event_hook_stress_push", &event_hook_stress_push);
	
	auto& async = ret.emplace_back("Async");
	SHION_MAKE_TEST(async, async_void);
	SHION_MAKE_TEST(async, async_value);
	SHION_MAKE_TEST(async, async_reference);
	SHION_MAKE_TEST(async, async_move);
	SHION_MAKE_TEST(async, async_callback_move);
	SHION_MAKE_TEST(async, async_destruction);
	SHION_MAKE_TEST(async, async_dangling);
	SHION_MAKE_TEST(async, async_thread);
	SHION_MAKE_TEST(async, async_await);
	
	async.make_test("promise value", &promise_value);
	async.make_test("promise await", &promise_await);
	async.make_test("promise lifetime", &promise_lifetime);
	async.make_test("promise cancel", &promise_cancel);
	
	async.make_test("task completed", &task_completed);
	async.make_test("task single await", &task_await);
	async.make_test("task is eager", &task_is_eager);
	async.make_test("task reawait", &task_reawait);
	async.make_test("task lifetime", &task_lifetime);
	async.make_test("task await queue", &task_awaitqueue);
	async.make_test("task race", &task_race);
	async.make_test("task abandon", &task_abandon);
	async.make_test("shared_task copy", &shared_task_copy);
	async.make_test("shared_task refcount", &shared_task_refcount);

	auto& io = ret.emplace_back("I/O");
	io.make_test("serializer_helper with fundamental types", &serializer_helper_fundamental);
	io.make_test("serializer_helper with tuples", &serializer_helper_tuples);
	io.make_test("serializer_helper with contiguous ranges", &serializer_helper_contiguous_ranges);
	io.make_test("serializer_helper with list ranges", &serializer_helper_list_ranges);

	return ret;
}

test::test(std::string n, std::function<async<bool>(test&)> f) :
	name(std::move(n)), fun(std::move(f))
{
}

test::test(std::string n, std::function<bool(test&)> fun) :
	test(std::move(n), [fun = std::move(fun)](test& t) -> async<bool> {
		co_return fun(t);
	})
{
	
}

void test::fail(std::string reason, const std::source_location &where) {
	std::filesystem::path filepath{where.file_name()};

	if (reason.empty()) {
		g_logger->info("{} {} ({}/{}:{})", failure_str, name, filepath.parent_path().stem().string(), filepath.filename().string(), where.line());
	}
	else {
		g_logger->info("{} {} ({}/{}:{}): {}", failure_str, name, filepath.parent_path().stem().string(), filepath.filename().string(), where.line(), reason);
	}
	state = status::failure;
}

void test::skip(std::string reason, const std::source_location &where){
	std::filesystem::path filepath{where.file_name()};

	if (state == status::not_executed || state == status::started) {
		if (reason.empty()) {
			g_logger->info("{} {} ({}/{}:{})", skipped_str, name, filepath.parent_path().stem().string(), filepath.filename().string(), where.line());
		}
		else {
			g_logger->info("{} {} ({}/{}:{}): {}", skipped_str, name, filepath.parent_path().stem().string(), filepath.filename().string(), where.line(), reason);
		}
		state = status::skipped;
	}
}

void test::success() {
	if (state != status::failure) {
		state = status::success;
		end_time = app_clock::now();
		g_logger->info("{} {} ({:%Q%q})", success_str, name, get_duration());
	}
}

auto test::get_duration() const noexcept -> std::chrono::duration<double, std::milli> {
	return std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(end_time - start_time);
}

auto test::run() -> async<> {
	if (state == status::skipped)
		co_return;
	g_logger->info("{} {}", starting_str, name);
	state = status::started;
	start_time = app_clock::now();
	try {
		if (co_await fun(*this))
			success();
	} catch (const test_failure_exception &e) {
		end_time = app_clock::now();
		g_logger->info("{} {}: {}", failure_str, name, e.format());
	} catch (const std::exception &e) {
		end_time = app_clock::now();
		g_logger->info("{} {}: exception `{}`", failure_str, name, e.what());
	} catch (...) {
		end_time = app_clock::now();
		g_logger->info("{} {}: exception (unknown)", failure_str, name);
	}
	co_return;
}

auto test::get_name() const noexcept -> const std::string& {
	return (name);
}

auto test::get_status() const noexcept -> status {
	return (state);
}

}
