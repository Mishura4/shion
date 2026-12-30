#ifndef SHION_BASIC_COROUTINE_HPP_
#define SHION_BASIC_COROUTINE_HPP_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <type_traits>
#include <bit>
#include <list>
#include <coroutine>

#include <shion/meta/macros.hpp>
#include <shion/common.hpp>
#include <shion/common/detail.hpp>
#include <shion/meta/type_traits.hpp>
#include <shion/utility/optional.hpp>
#include <shion/coro/coro_common.hpp>
#include <shion/coro/detail/_simple_promise.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise : public detail::coro::basic_coro_promise_yield<
	Controller, Ref, Value, YieldRef, YieldValue
>
{
private:
	using base = detail::coro::basic_coro_promise_yield<
		Controller, Ref, Value, YieldRef, YieldValue
	>;

public:
	using base::base;
	using base::get_promise_state;
	using typename base::value_type;
	using awaitable = coroutine<Ref, Value>;

protected:
	using base::get_awaitable;
};

template <typename Ref, typename Promise, template <typename> typename Owner>
class basic_coroutine : public basic_awaitable<Ref, Owner<Promise>>
{
private:
	using base = basic_awaitable<Ref, Owner<Promise>>;

public:
	using promise_type = Promise;
	using base::base;
	using owner = Owner<Promise>;

	constexpr bool done() const noexcept
	{
		SHION_ASSERT(this->is_valid_state());
		return this->get_coroutine_handle().done();
	}
};

}

}

#endif // SHION_BASIC_COROUTINE_HPP_
