#ifndef SHION_COROUTINE_H_
#define SHION_COROUTINE_H_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <shion/common.hpp>

#include "coro.hpp"
#include "awaitable.hpp"

#include <optional>
#include <type_traits>
#include <exception>
#include <utility>
#include <type_traits>
#endif

namespace SHION_NAMESPACE {

namespace detail::coro
{

SHION_EXPORT struct coroutine_dummy {
	int *handle_dummy = nullptr;
};

}

namespace coro
{

/**
 * @class coroutine coroutine.h coro/coroutine.h
 * @brief Base type for a coroutine, starts on co_await.
 *
 * @tparam R Return type of the coroutine. Can be void, or a complete object that supports move construction and move assignment.
 */

template <typename Ref, typename Value>
class coroutine : public basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>
{
private:
	using base = basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>;
	
public:
	using base::base;
	using base::operator=;
};

static_assert(std::same_as<coroutine<int>::reference, int&>);
static_assert(std::movable<coroutine<int>>);
static_assert(!std::copyable<coroutine<int>>);

}

} // namespace shion

#endif // SHION_COROUTINE_H_
