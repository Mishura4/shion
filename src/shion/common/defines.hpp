#ifndef SHION_BASE_H_
#define SHION_BASE_H_




// ------------- Config -------------
#ifndef SHION_BUILDING_MODULES
#	define SHION_BUILDING_MODULES 0
#endif /* SHION_BUILDING_MODULES */

#ifndef SHION_BUILDING_LIBRARY
#	define SHION_BUILDING_LIBRARY 0
#endif /* SHION_BUILDING_LIBRARY */

#ifndef SHION_NAMESPACE
#	define SHION_NAMESPACE shion
#endif /* SHION_NAMESPACE */

#ifndef SHION_MODULES
#	define SHION_MODULES 0
#endif /* SHION_MODULES */

#ifndef SHION_SHARED
#	define SHION_SHARED 0
#endif

#ifndef SHION_MODULE_LIBRARY
#	define SHION_MODULE_LIBRARY 0
#endif

#ifndef SHION_IMPORT_STD
#	define SHION_IMPORT_STD 0
#endif

// ------------- Internals -------------
#if SHION_SHARED
#	if defined(_WIN32)
#		if SHION_BUILD
#			define SHION_API __declspec(dllexport)
#			if SHION_BUILDING_MODULES
#				define SHION_PRIVATE_API __declspec(dllexport)
#			endif
#		else
#			define SHION_API __declspec(dllimport)
#			if SHION_BUILDING_MODULES
#				define SHION_PRIVATE_API __declspec(dllimport)
#			endif
#			define SHION_EXPORT_API SHION_API
#		endif /* SHION_BUILDING_LIBRARY */
#	endif /* _WIN32 */
#endif /* SHION_SHARED */

#if SHION_BUILDING_LIBRARY
#	ifndef SHION_IMPORT_STD
#		define SHION_IMPORT_STD 0
#	endif
#endif /* SHION_BUILDING_LIBRARY */

#ifndef SHION_API
#	define SHION_API
#endif /* SHION_API */

#ifndef SHION_PRIVATE_API
#	define SHION_PRIVATE_API
#endif /* SHION_PRIVATE_API */

#ifndef SHION_EXPORT_API
#define SHION_EXPORT_API inline
#endif

#ifndef SHION_EXPORT
#	define SHION_EXPORT
#	define SHION_EXPORT_START
#	define SHION_EXPORT_END
#	define SHION_EXPORT_MODULE
#endif /* SHION_EXPORT */

#ifndef SHION_DEBUG
#	ifdef NDEBUG
#		define SHION_DEBUG 0
#	else
#		define SHION_DEBUG 1
#	endif
#endif

#ifndef SHION_RELEASE
#	ifdef NDEBUG
#		define SHION_RELEASE 1
#	else
#		define SHION_RELEASE 0
#	endif
#endif

#ifdef __clang__
#	define SHION_STD_ATTR clang

#	define SHION_LIFETIMEBOUND [[ SHION_STD_ATTR ::lifetimebound ]]
#	define SHION_COROLIFETIMEBOUND [[ SHION_STD_ATTR ::coro_lifetimebound ]]
#	define SHION_CORORETURN [[ SHION_STD_ATTR ::coro_wrapper ]]
#elifdef _MSC_VER
#	define SHION_STD_ATTR msvc

#	define SHION_LIFETIMEBOUND [[ SHION_STD_ATTR ::lifetimebound ]]
#elif defined(__GNUC__)
#	define SHION_STD_ATTR gnu
#else
#	define SHION_STR_ATTR
#endif

#ifdef _MSC_VER
#	define SHION_MSVC 1
#elifdef __gnu__
#	define SHION_GNU 1
#	if _WIN32
#		define SHION_MINGW 1
#	endif
#endif

#ifndef SHION_MSVC
#	define SHION_MSVC 0
#endif

#ifndef SHION_GNU
#	define SHION_GNU 0
#endif

#ifndef SHION_GNU
#	define SHION_MINGW 0
#endif

#ifndef SHION_COROLIFETIMEBOUND
#	define SHION_COROLIFETIMEBOUND
#endif
#ifndef SHION_LIFETIMEBOUND
#	define SHION_LIFETIMEBOUND
#endif
#ifndef SHION_CORORETURN
#	define SHION_CORORETURN
#endif

#ifndef SHION_EXTERN_MODULES
#	define SHION_EXTERN_MODULES 0
#endif

#if defined(__INTELLISENSE__) and __INTELLISENSE__
#	define SHION_INTELLISENSE 1
#elif (defined(__RESHARPER__) and __RESHARPER__) or (defined(__RSCPP_VERSION) and __RSCPP_VERSION)
#	define SHION_INTELLISENSE 1
#endif

#ifndef SHION_INTELLISENSE
#	define SHION_INTELLISENSE 0
#endif

#if SHION_INTELLISENSE && SHION_IMPORT_STD
#	undef SHION_IMPORT_STD
#	define SHION_IMPORT_STD 0
#endif

#if defined(_MSC_VER) && _MSC_VER
#	define SHION_CPPVER _MSVC_LANG
#else
#	define SHION_CPPVER __cplusplus
#endif /* _MSC_VER */

#if defined(__has_builtin)
#	define SHION_HAS_BUILTIN(a) __has_builtin(a)
#else
	// MSVC, for some reason
#	define SHION_HAS_BUILTIN(a) 0
#endif

#ifndef SHION_HAS_PFR
#	define SHION_HAS_PFR 0
#endif

#	define SHION_SRCLOC std::source_location::current()

#ifndef NDEBUG
#	ifdef __cpp_lib_debugging
#		define SHION_ASSERT(cond, ...) \
		[&]() { \
			if (cond) {} else { \
				std::breakpoint_if_debugging(); \
				SHION_NAMESPACE::assert_failure_handler()(#cond __VA_OPT__(,) __VA_ARGS__); \
			} \
		}()
#	else
#		define SHION_ASSERT(cond, ...) \
		[&]() { \
			if (cond) {} else { \
				SHION_NAMESPACE::assert_failure_handler()(#cond __VA_OPT__(,) __VA_ARGS__); \
			} \
		}()
#	endif
#else
#	define SHION_ASSERT(a, ...) if (a) {} else { SHION_NAMESPACE ::unreachable(); } static_assert(true)
#endif

#define SHION_ASSUME(cond) SHION_ASSERT(cond)

#include <version>

#endif /* SHION_BASE_H_ */
