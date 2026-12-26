//
// Created by miuna on 3/30/2026.
//

#ifndef SHION_CONCURRENT_FLUSH_HPP_
#define SHION_CONCURRENT_FLUSH_HPP_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <type_traits>
#include <bit>
#include <list>
#include <coroutine>
#include <climits>

#include <shion/meta/macros.hpp>
#include <shion/common.hpp>
#include <shion/common/detail.hpp>
#include <shion/meta/type_traits.hpp>
#include <shion/utility/optional.hpp>
#include <shion/coro/enumerator.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

#ifdef _MSC_VER
	#pragma warning(push)
	#pragma warning(disable: 4324) // structure was padded due to alignas
#endif

SHION_EXPORT template <typename T, typename Allocator = void>
class alignas(64) concurrent_flush
{
protected:
	struct node
	{
		template <typename... Args>
		constexpr node(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args...>) :
			value(std::forward<Args>(args)...) {}

		SHION_NO_UNIQUE_ADDRESS T value;
		node*                     next = nullptr;
	};

	using head_type = std::atomic<node*>;
	using default_allocator = std::allocator<T>;
	using node_allocator = allocator_rebind<Allocator, node, default_allocator>;
	using node_alloctraits = std::allocator_traits<node_allocator>;
	
	inline static constexpr bool is_nothrow_alloc = noexcept(node_alloctraits::allocate(std::declval<node_allocator&>(), 1));

	static constexpr void _invert(node*& head) noexcept
	{
		node* next    = nullptr;
		node* current = nullptr;

		while (head != nullptr)
		{
			next   = std::exchange(head->next, current);
			current = head;
			head    = next;
		}
		head = current;
	}

public:
	class iterator
	{
	public:
		using value_type     = std::remove_reference_t<T>;
		using reference = value_type&;
		using pointer = value_type*;
		using difference_type = void;
		
		constexpr iterator() = default;

		constexpr auto operator*() const noexcept -> reference
		{
			return _current->value;
		}

		constexpr auto operator->() const noexcept -> pointer
		{
			return std::addressof(_current->value);
		}

		constexpr auto operator++(int) const noexcept -> iterator
		{
			return iterator{ _current->next };
		}

		constexpr auto operator++() noexcept -> iterator&
		{
			_current = _current->next;
			return *this;
		}

		constexpr auto operator==(std::default_sentinel_t) const noexcept -> bool
		{
			return _current == nullptr;
		}

	protected:
		friend concurrent_flush;
		
		constexpr iterator(node* n) noexcept :
			_current{ n }
		{}

		node* _current        = nullptr;
	};

	class owning_iterator : iterator
	{
	public:
		using iterator::operator==;
		using iterator::operator*;
		using iterator::operator->;
		
		constexpr owning_iterator()                       = default;
		constexpr owning_iterator(const owning_iterator&) = delete;
		constexpr owning_iterator(owning_iterator&& other) noexcept :
			iterator(std::exchange(other._current, nullptr)),
			_alloc(other._alloc)
		{
			
		}
		
		constexpr auto operator=(const owning_iterator&) -> owning_iterator& = delete;
		constexpr auto operator=(owning_iterator&& other) noexcept -> owning_iterator&
		{
			this->_current = std::exchange(other._current, nullptr);
			this->_alloc = other._alloc;
			return *this;
		}
		
		constexpr ~owning_iterator()
		{
			_destroy_all();
		}
		
		constexpr auto operator++() noexcept -> owning_iterator&
		{
			on_scope_exit cleanup = [this, prev = this->_current]() {
				_destroy_one(prev);
			};
			++*static_cast<iterator*>(this);
			return *this;
		}

		constexpr void operator++(int) const noexcept = delete;
		
	protected:
		friend concurrent_flush;

		constexpr owning_iterator(node_allocator& alloc, node* node = nullptr) noexcept :
			iterator(node),
			_alloc(&alloc)
		{}
		
		constexpr void _destroy_one(node* n) const
		{
			node_alloctraits::destroy(*_alloc, n);
			node_alloctraits::deallocate(*_alloc, n, 1);
		}
		
		constexpr void _destroy_all()
		{
			while (*this != std::default_sentinel)
			{
				++(*this);
			}
		}
		
		node_allocator* _alloc = nullptr;
	};
	
	template <typename... Args>
	inline static constexpr bool is_nothrow_push = is_nothrow_alloc && std::is_nothrow_constructible_v<T, Args...>;
	
protected:
	struct destroyer : public owning_iterator
	{
		using owning_iterator::owning_iterator;

		constexpr void operator()(node* node) const noexcept
		{
			this->_destroy_one(node);
		}
		
		constexpr void operator()() noexcept
		{
			this->_destroy_all();
		}
	};

	using node_unique_ptr = std::unique_ptr<node, destroyer>;
	
public:
	using allocator_type = std::conditional_t<std::is_void_v<Allocator>, default_allocator, Allocator>;
	using value_type = iterator::value_type;
	using reference = iterator::reference;
	using difference_type = iterator::difference_type;
	
	constexpr concurrent_flush() noexcept(noexcept(node_allocator())) = default;
	constexpr concurrent_flush(const concurrent_flush& other) = delete;
	constexpr concurrent_flush(concurrent_flush&& other) noexcept :
		_allocator(std::move(other._allocator)),
		_head(other._head.exchange(other._head.load(std::memory_order_relaxed)))
	{
	}
	
	explicit SHION_CONSTEXPR_ATOMIC concurrent_flush(std::initializer_list<T> list, const allocator_type& alloc)
		requires(std::copy_constructible<T> && !std::is_same_v<Allocator, void>) :
		_allocator(alloc)
	{
		this->_push_range(&_connect, std::move(list));
	}
	
	explicit SHION_CONSTEXPR_ATOMIC concurrent_flush(std::initializer_list<T> list)
		requires(std::copy_constructible<T> && std::is_default_constructible_v<allocator_type>)
	{
		this->_push_range(&_connect, std::move(list));
	}

	SHION_CONSTEXPR_ATOMIC ~concurrent_flush()
	{
		node* next = _head.load(std::memory_order_relaxed);
		destroyer{ _allocator, next }();
	}

	SHION_CONSTEXPR_ATOMIC auto operator=(const concurrent_flush& other) -> concurrent_flush& = delete;
	SHION_CONSTEXPR_ATOMIC auto operator=(concurrent_flush&& other) noexcept -> concurrent_flush&
	{
		if (this == &other)
			return *this;

		auto do_move = [&, this]() {
			auto other_chain = other._head.exchange(nullptr);
			auto my_prev = _head.exchange(other_chain);
			destroyer{ _allocator, my_prev }();
			_allocator = std::move(other._allocator);
		};
		if constexpr (node_alloctraits::propagate_on_container_move_assignment::value)
		{
			do_move();
		}
		else
		{
			if (_allocator == other._allocator)
			{
				do_move();
			}
			// else, we cannot move the chain, but we also don't have to destroy it since it's still owned by the other allocator
		}
		return *this;
	}
	
	SHION_CONSTEXPR_ATOMIC bool empty(std::memory_order order = std::memory_order::relaxed) const noexcept
	{
		return _head.load(order) == nullptr;
	}

	SHION_CONSTEXPR_ATOMIC void push(T&& value) noexcept(is_nothrow_push<T&&>)
		requires(std::move_constructible<T>)
	{
		this->_push(&_connect, std::move(value));
	}

	SHION_CONSTEXPR_ATOMIC void push(const T& value) noexcept(is_nothrow_push<const T&>)
		requires(std::copy_constructible<T>)
	{
		this->_push(&_connect, value);
	}

	template <std::ranges::range Range>
		requires (std::convertible_to<std::ranges::range_reference_t<Range>, T>)
	SHION_CONSTEXPR_ATOMIC auto push_range(Range&& range) noexcept(is_nothrow_push<std::ranges::range_reference_t<Range>>) -> void
	{
		return this->_push_range(std::forward<Range>(range));
	}

	template <typename... Args>
	SHION_CONSTEXPR_ATOMIC void emplace(Args&&... args) noexcept(is_nothrow_push<Args&&...>)
		requires (std::constructible_from<T, Args...>)
	{
		this->_push(&_connect, std::forward<Args>(args)...);
	}

	constexpr auto get_allocator() const noexcept -> allocator_type
	{
		return static_cast<allocator_type>(_allocator);
	}
	
	template <std::invocable<T&&> F>
	SHION_CONSTEXPR_ATOMIC auto flush(F&& fun) noexcept(std::is_nothrow_invocable_v<F, T&&>) -> int
	{
		return _flush(std::forward<F>(fun), nullptr);
	}
	
	template <std::invocable<T&&> F, typename... Args>
	SHION_CONSTEXPR_ATOMIC auto flush_exchange(F&& fun, Args&&... args) noexcept(std::is_nothrow_invocable_v<F, T&&> && is_nothrow_push<Args...>) -> int
	{
		return _flush(std::forward<F>(fun), this->_new(std::forward<Args>(args)...));
	}
	
	template <std::invocable<T&&> F, typename Range>
		requires (std::convertible_to<std::ranges::range_reference_t<Range>, T>)
	SHION_CONSTEXPR_ATOMIC auto flush_exchange_range(F&& fun, Range&& range) noexcept(std::is_nothrow_invocable_v<F, T&&>&& is_nothrow_push<std::ranges::range_reference_t<Range>>) -> int
	{
		return _flush(std::forward<F>(fun), this->_new_range(std::forward<Range>(range)));
	}

	auto pop() -> enumerable<T&&>
	{
		return _exchange(nullptr);
	}
	
	template <typename... Args>
	auto exchange(Args&&... args) -> enumerable<T&&>
	{
		return _exchange(this->_new(std::forward<Args>(args)...).release());
	}

	template <std::ranges::range Range>
		requires (std::convertible_to<std::ranges::range_reference_t<Range>, T>)
	auto exchange_range(Range&& range) noexcept(is_nothrow_push<std::ranges::range_reference_t<Range>>) -> enumerable<T&&>
	{
		return _exchange(this->_new_range(std::forward<Range>(range)));
	}

	SHION_CONSTEXPR_ATOMIC void clear() noexcept
	{
		flush(noop);
	}
	
	SHION_CONSTEXPR_ATOMIC auto begin() noexcept -> owning_iterator
	{
		return _pop_iterator(nullptr);
	}
	
	template <typename... Args>
	requires (std::constructible_from<T, Args...>)
	SHION_CONSTEXPR_ATOMIC auto begin_exchange(Args&&... args) noexcept(is_nothrow_push<Args&&...>) -> owning_iterator
	{
		return this->_pop_iterator(this->_new(std::forward<Args>(args)...).release());
	}
	
	template <std::ranges::range Range>
		requires (std::convertible_to<std::ranges::range_reference_t<Range>, T>)
	SHION_CONSTEXPR_ATOMIC auto begin_exchange_range(Range&& range) noexcept(is_nothrow_push<std::ranges::range_reference_t<Range>>) -> owning_iterator
	{
		return this->_pop_iterator(this->_new_range(std::forward<Range>(range)).release());
	}
	
	template <size_t N>
	SHION_CONSTEXPR_ATOMIC auto begin_exchange_range(std::array<T, N> array) noexcept(is_nothrow_push<T&&>)
	{
		return this->_pop_iterator(array | std::views::as_rvalue);
	}
	
	static constexpr auto end() noexcept -> std::default_sentinel_t
	{
		return {};
	}

protected:
	explicit concurrent_flush(node* init, allocator_type alloc = {}) noexcept :
		_allocator(std::move(alloc)),
		_head(init)
	{
	}

	struct deallocator
	{
		constexpr void operator()(node* node) noexcept
		{
			node_alloctraits::deallocate(*alloc, node);
		}
		
		node_allocator* alloc;
	};
	
	SHION_CONSTEXPR_ATOMIC auto _pop_iterator(node* new_head) noexcept -> owning_iterator
	{
		auto head = _head.exchange(new_head, std::memory_order_seq_cst);
		concurrent_flush::_invert(head);
		return owning_iterator{ _allocator, head };
	}
	
	template <std::invocable<T&&> F>
	SHION_CONSTEXPR_ATOMIC int _flush(F&& fun, node* new_head) noexcept(std::is_nothrow_invocable_v<F, T&&>)
	{
		int       count   = 0;
		
		for (auto it = this->_pop_iterator(new_head); it != std::default_sentinel; ++it)
		{
			++count;
			std::invoke(fun, std::move(*it));
		}
		return count;
	}
	
	auto _exchange(node* new_head) -> enumerable<T&&>
	{
		for (auto it = this->_pop_iterator(new_head); it != std::default_sentinel; ++it)
		{
			co_yield std::move(*it);
		}
	}
	
	template <std::invocable<head_type&, node_unique_ptr&> Connector, typename Range>
	SHION_CONSTEXPR_ATOMIC auto _push_range(Connector&& connector, Range&& range) noexcept(is_nothrow_push<std::ranges::range_reference_t<Range>>) -> node*
	{
		auto node_handle = _new_range(std::forward<Range>(range));
		if (node_handle != nullptr)
		{
			return std::forward<Connector>(connector)(this->_head, node_handle);
		}
		return nullptr;
	}
	
	template <std::invocable<head_type&, node_unique_ptr&> Connector, typename... Args>
	SHION_CONSTEXPR_ATOMIC auto _push(Connector&& connector, Args&&... args) noexcept(is_nothrow_push<Args&&...>) -> node*
	{
		auto node_handle = this->_new(std::forward<Args>(args)...); // may throw
		return std::forward<Connector>(connector)(this->_head, node_handle);
	}
	
	template <typename Range>
	constexpr auto _new_range(Range&& range) noexcept(is_nothrow_push<std::ranges::range_reference_t<Range>>) -> node_unique_ptr
	{
		node* prev = nullptr;
		node* ptr = nullptr;
		for (auto&& elem : std::forward<Range>(range))
		{
			prev = ptr;
			ptr = this->_new(std::forward<decltype(elem)>(elem));
			ptr->next = prev;
		}
		return node_unique_ptr(ptr, destroyer{ _allocator });
	}

	template <typename... Args>
	constexpr auto _new(Args&&... args) noexcept(is_nothrow_push<Args&&...>) -> node_unique_ptr
	{
		node* ptr = node_alloctraits::allocate(_allocator, 1); // may throw ; propagate
		if constexpr (!std::is_nothrow_constructible_v<T, Args...>)
		{
			try
			{
				node_alloctraits::construct(_allocator, ptr, std::forward<Args>(args)...);
			}
			catch (...)
			{
				node_alloctraits::deallocate(_allocator, ptr);
				throw;
			}
		}
		else
		{
			node_alloctraits::construct(_allocator, ptr, std::forward<Args>(args)...);
		}
		return node_unique_ptr(ptr, destroyer{ _allocator });
	}

	static SHION_CONSTEXPR_ATOMIC auto _connect(head_type& head, node_unique_ptr& handle) noexcept -> node*
	{
		auto ptr = handle.get();
		while (!head.compare_exchange_weak(ptr->next, ptr, std::memory_order_release, std::memory_order_relaxed))
		{
		}
		return handle.release();
	}
	
	constexpr auto _get_allocator() noexcept -> node_allocator&
	{
		return _allocator;
	}
	
	constexpr auto _get_allocator() const noexcept -> node_allocator&
	{
		return _allocator;
	}
	
	constexpr auto _get_head() const noexcept -> std::atomic<node*> const&
	{
		return _head;
	}
	
private:
	SHION_NO_UNIQUE_ADDRESS node_allocator _allocator;
	std::atomic<node*>                     _head;
};

#ifdef _MSC_VER
	#pragma warning(pop)
#endif

}

SHION_EXPORT using coro::concurrent_flush;

}

#endif //SHION_CONCURRENT_FLUSH_HPP_
