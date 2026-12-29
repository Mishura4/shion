#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#	include <shion/common.hpp>
#	include <shion/coro/detail/_coro_base.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT template <typename Reference = void, typename Value = void>
class coroutine;

SHION_EXPORT
struct job;

SHION_EXPORT template <typename T>
concept co_awaitable = requires (T t) { detail::coro::co_await_resolve(static_cast<T&&>(t)); };

/**
 * @brief Generic awaitable class, represents a future value that can be co_await-ed on.
 *
 * Roughly equivalent of std::future for coroutines, with the crucial distinction that the future does not own a reference to a "shared state".
 * It holds a non-owning reference to the promise, which must be kept alive for the entire lifetime of the awaitable.
 *
 * @tparam Ref Type of the returned value
 * @tparam StateHolder Container for the promise state, for example, a shared_ptr or a coroutine_handle to a promise.
 * @see promise
*/
SHION_EXPORT template <typename Ref, typename StateHolder>
class basic_awaitable;

/**
 * @brief Generic coroutine type, represents a coroutine that can be co_await-ed on.
 * 
 * In practice this is just a specialization of basic_awaitable where the state holder is a coroutine handle, for convenience.
 * 
 * @tparam Ref Type of the returned value
 * @tparam Promise Coroutine promise type.
 * @tparam Owner The owning logic for this coroutine.
 */
SHION_EXPORT template <typename Ref, typename Promise, template <typename> typename Owner = detail::coro::coroutine_handle_owner>
class basic_coroutine;

}

#ifdef SHION_CORO_TEST
/**
 * @brief Allocation count of a certain type, for testing purposes.
 *
 * @todo Remove when coro is stable
 */
template <typename T>
inline int coro_alloc_count = 0;
#endif
SHION_EXPORT using coro::coroutine;

} // namespace shion
