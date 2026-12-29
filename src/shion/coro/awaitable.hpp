#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#  include <iostream>
#  include <mutex>
#  include <utility>
#  include <type_traits>
#  include <functional>
#  include <atomic>
#  include <cstddef>
#  include <variant>
#  include <optional>
#  include <exception>
#  include <condition_variable>

#  include <shion/coro/coro.hpp>
#  include <shion/coro/promise.hpp>
#  include <shion/common.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace detail::coro
{

template <typename Controller, typename Value, typename Reference>
class cancellable_promise : public basic_promise<Controller, Value, Reference, coroutine_handle_owner>
{
	using base = basic_promise<Controller, Value, Reference, coroutine_handle_owner>;

public:
	explicit constexpr cancellable_promise(empty) noexcept
	{}

	constexpr cancellable_promise() : base(std::make_shared<typename base::promise_state_type>())
	{
	}

	constexpr cancellable_promise(cancellable_promise&&) noexcept = default;
	constexpr cancellable_promise(cancellable_promise const&) = delete;

	constexpr ~cancellable_promise()
	{
		if (!this->is_valid_state())
			return;

		if (!this->_abandon())
			this->cancel();
	}

	constexpr cancellable_promise &operator=(cancellable_promise&& other) noexcept
	{
		if (this->is_valid_state())
		{
			if (!this->_abandon())
				this->cancel();
		}

		static_cast<base&>(*this) = std::move(other);
		return *this;
	}
	constexpr cancellable_promise &operator=(cancellable_promise const&) = delete;

	void cancel()
	{
		this->emplace_exception(std::make_exception_ptr(task_cancelled_exception("The promise was cancelled")));
		*this = cancellable_promise{empty{}};
	}
};

}

namespace coro
{

template <typename Ref, typename Value>
class awaitable : public basic_awaitable<
		Ref, typename async_promise<detail::coro::promise_value_t<Ref, Value>>::owner
>
{
private:
	using base = basic_awaitable<
		Ref, typename async_promise<detail::coro::promise_value_t<Ref, Value>>::owner
	>;

public:
	using base::base;
	using base::operator=;

	auto share() -> shared_task<Ref, Value>
	{
		return shared_task<Ref, Value>(from_awaitable{}, std::move(*this));
	}
};

static_assert(std::movable<awaitable<int>>);
static_assert(!std::copyable<awaitable<int>>);
static_assert(std::same_as<awaitable<int>::reference, int&>);

}

}
