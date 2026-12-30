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
#include <filesystem>
#endif

export module shion:async;

#if SHION_IMPORT_STD
import std;
#endif

import :common;
import :utility;
import :meta;
import :coro;

using namespace SHION_NAMESPACE ::literals;

#include "async_fwd.hpp"
#include "detail/_async_promise.hpp"
#include "detail/_shared_promise.hpp"
#include "detail/_basic_async.hpp"
#include "task.hpp"
#include "promise.hpp"
#include "async.hpp"
