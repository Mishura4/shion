//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_PROMISE_HPP_
#define SHION_PROMISE_HPP_

#if !SHION_BUILDING_MODULES
#include <climits>

#include <shion/coro/detail/_simple_promise.hpp>
#include <shion/coro/detail/_async_promise.hpp>
#include <shion/coro/detail/_shared_promise.hpp>

#include <type_traits>
#include <concepts>
#include <print>
#include <syncstream>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT template <typename Value, template <typename> typename StateHolder>
class async_promise : public basic_promise<detail::coro::atomic_continuation_controller, Value, void, StateHolder>
{
};

SHION_EXPORT template <typename Value, typename Allocator, template <typename> typename StateHolder>
class shared_promise : public basic_promise<detail::coro::shared_continuation_controller<Allocator>, Value, void, StateHolder>
{
};

}

}

#endif
