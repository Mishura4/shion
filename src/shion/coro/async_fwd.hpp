#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#  include <shion/common.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT template <typename Reference = void, typename Value = void>
class async;

SHION_EXPORT template <typename Reference = void, typename Value = void, typename Allocator = void>
class task;

SHION_EXPORT template <typename Value>
class promise;

SHION_EXPORT template <typename Value, typename Allocator = void>
class shared_promise;

}

SHION_EXPORT using coro::promise;
SHION_EXPORT template <typename Ref, typename Value = void> using awaitable = coro::async<Ref, Value>;

SHION_EXPORT using coro::async;
SHION_EXPORT using coro::task;

}
