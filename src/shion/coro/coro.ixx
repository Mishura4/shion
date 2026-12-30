module;

#include <shion/export.hpp>
#include <shion/common/defines.hpp>
#include <shion/meta/macros.hpp>

#if !SHION_IMPORT_STD
#include <climits>
#include <algorithm>
#include <atomic>
#include <atomic>
#include <concepts>
#include <condition_variable>
#include <coroutine>
#include <exception>
#include <format>
#include <functional>
#include <iostream>
#include <memory>
#include <memory>
#include <mutex>
#include <ranges>
#include <shared_mutex>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#endif

export module shion:coro;

#if SHION_IMPORT_STD
import std;
#endif

import :common;
import :utility;
import :meta;

using namespace SHION_NAMESPACE ::literals;

#include "detail/_coro_base.hpp"
#include "detail/_promise_state.hpp"
#include "coro_common.hpp"
#include "async_fwd.hpp"
#include "job.hpp"
#include "basic_promise.hpp"
#include "detail/_simple_promise.hpp"
#include "detail/_async_promise.hpp"
#include "detail/_coro_promise.hpp"
#include "basic_coroutine.hpp"
#include "coroutine.hpp"
#include "enumerator.hpp"
#include "concurrent_flush.hpp"
