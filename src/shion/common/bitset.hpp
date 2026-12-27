#ifndef SHION_BITSET_HPP_
#define SHION_BITSET_HPP_

#include <shion/common/defines.hpp>

#ifndef SHION_BUILDING_MODULES
#	include <array>
#	include <cstddef>
#	include <climits>
#	include <bit>
#endif

namespace SHION_NAMESPACE
{

template <typename T>
struct bit_type;

template <std::integral T>
struct bit_type<T>
{
	using type = std::make_unsigned_t<T>;
};

template <typename T>
requires (std::is_enum_v<T>)
struct bit_type<T>
{
	using type = std::make_unsigned_t<std::underlying_type_t<T>>;
};

template <typename T>
using bit_type_t = typename bit_type<T>::type;

SHION_EXPORT template <auto N, typename T = bit_type<decltype(N)>::type>
class bitset
{
	static constexpr size_t CEIL_BITS = ((static_cast<size_t>(N) + CHAR_BIT - 1) / CHAR_BIT * CHAR_BIT);
	
	using _bitmask_type = T;

public:
	static constexpr size_t BITS_PER_BLOCK = sizeof(T) * CHAR_BIT;
	static constexpr size_t NUM_BLOCKS = CEIL_BITS / BITS_PER_BLOCK;

	using value_type = bool;
	using difference_type = std::ptrdiff_t;
	using key_type = std::conditional_t<std::integral<T>, difference_type, decltype(N)>;
	using block_type = _bitmask_type;
	
	class reference;
	
	class const_reference
	{
	public:
		constexpr const_reference(const const_reference& other) :
			_bitset(other._bitset),
			_bit(other._bit)
		{
		}
		
		constexpr const_reference(const reference& other);

		constexpr ~const_reference() = default;
		
		constexpr operator bool() const noexcept
		{
			SHION_ASSERT(_bitset != nullptr);
			return _bitset->_get_bit(_bit);
		}

	protected:
		friend bitset;

		constexpr const_reference() = default;
		constexpr const_reference(const bitset& self, difference_type bit) :
			_bitset(&self),
			_bit(bit)
		{}
		
		bitset const* _bitset = {};
		difference_type _bit = {};
	};
	
	class reference : public const_reference
	{
	public:
		using const_reference::const_reference;
		using const_reference::operator=;
		
		constexpr auto operator=(bool value) const noexcept -> const reference&
		{
			SHION_ASSERT(this->_bitset != nullptr);
			const_cast<bitset*>(this->_bitset)->_exchange_bit(this->_bit, value);
			return *this;
		}
		
		constexpr auto operator&=(bool value) const noexcept -> const reference&
		{
			SHION_ASSERT(this->_bitset != nullptr);
			const_cast<bitset*>(this->_bitset)->_and_bit(this->_bit, value);
			return *this;
		}
		
		constexpr auto operator|=(bool value) const noexcept -> const reference&
		{
			SHION_ASSERT(this->_bitset != nullptr);
			const_cast<bitset*>(this->_bitset)->_or_bit(this->_bit, value);
			return *this;
		}
		
		constexpr auto operator^=(bool value) const noexcept -> const reference&
		{
			SHION_ASSERT(this->_bitset != nullptr);
			const_cast<bitset*>(this->_bitset)->_xor_bit(this->_bit, value);
			return *this;
		}
		
		constexpr auto operator~() const noexcept -> bool
		{
			SHION_ASSERT(this->_bitset != nullptr);
			return !static_cast<bool>(*this);
		}
		
		constexpr friend auto swap(const reference& a, const reference& b) noexcept -> void
		{
			auto temp = static_cast<bool>(a);
			a = static_cast<bool>(b);
			b = temp;
		}
		
		constexpr friend auto swap(const reference& a, bool& b) noexcept -> void
		{
			auto temp = static_cast<bool>(a);
			a = b;
			b = temp;
		}
		
		constexpr friend auto swap(bool& a, const reference& b) noexcept -> void
		{
			auto temp = a;
			a = static_cast<bool>(b);
			b = temp;
		}
		
	private:
		friend bitset;

		constexpr reference() = default;
	};
	
	template <typename Self>
	class iterator_base
	{
	public:
		constexpr iterator_base() = default;
		
		using value_type = bitset::value_type;
		using difference_type = bitset::difference_type;
		using sentinel_t = std::default_sentinel_t;
		
		constexpr auto operator++() noexcept -> Self&
		{
			return *this += 1;
		}
		
		constexpr auto operator++(int) noexcept -> Self
		{
			return *this + 1;
		}
		
		constexpr auto operator+=(difference_type n) noexcept -> Self&
		{
			SHION_ASSERT(_bit + n >= 0, "cannot increase past the end of the bitset");
			SHION_ASSERT(_bit + n <= _bitset->distance(), "cannot increase past the end of the bitset");
			_bit += n;
			return static_cast<Self&>(*this);
		}
		
		constexpr auto operator--() noexcept -> Self&
		{
			return *this -= 1;
		}
		
		constexpr auto operator--(int) noexcept -> Self
		{
			return *this - 1;
		}
		
		constexpr auto operator-=(difference_type n) noexcept -> Self&
		{
			SHION_ASSERT(_bit - n >= 0, "cannot decrease past the beginning of the bitset");
			SHION_ASSERT(_bit - n <= _bitset->distance(), "cannot decrease past the end of the bitset");
			_bit -= n;
			return static_cast<Self&>(*this);
		}
		
		friend constexpr auto operator+(const Self& lhs, difference_type n) noexcept -> Self
		{
			Self temp = lhs;
			temp += n;
			return temp;
		}
		
		friend constexpr auto operator+(difference_type n, const Self& rhs) noexcept -> Self
		{
			Self temp = rhs;
			temp += n;
			return temp;
		}
		
		friend constexpr auto operator-(const Self& lhs, difference_type n) noexcept -> Self
		{
			Self temp = lhs;
			temp -= n;
			return temp;
		}
		
		friend constexpr auto operator-(difference_type n, const Self& rhs) noexcept -> Self
		{
			Self temp = rhs;
			temp -= n;
			return temp;
		}
		
		constexpr friend auto operator<=>(const Self& a, const Self& b) noexcept -> std::strong_ordering
		{
			if (a == std::default_sentinel)
				return b == std::default_sentinel ? std::strong_ordering::equal : std::strong_ordering::greater;
			if (b == std::default_sentinel)
				return std::strong_ordering::less;
			return a._bit <=> b._bit;
		}
		
		constexpr friend auto operator==(const Self& a, const Self& b) noexcept -> bool
		{
			return a._bitset == b._bitset && (a._bitset == nullptr || a._bit == b._bit);
		}
		
		constexpr friend auto operator==(const Self& a, std::default_sentinel_t) noexcept -> bool
		{
			return a._bitset == nullptr || a._bit >= a._bitset->distance();
		}
		
		constexpr friend auto operator-(const Self& a, const Self& b) noexcept -> difference_type
		{
			SHION_ASSERT(a._bitset == b._bitset, "cannot subtract iterators from different bitsets");
			return a._bitset == nullptr ? 0 : a._bit - b._bit;
		}
		
		constexpr friend auto operator-(const Self& a, std::default_sentinel_t) noexcept -> difference_type
		{
			return a._bitset == nullptr ? 0 : a._bitset->distance() - a._bit;
		}
		
		constexpr friend auto operator-(std::default_sentinel_t, const Self& rhs) noexcept -> difference_type
		{
			return -(rhs - std::default_sentinel);
		}

	protected:
		friend bitset;
		
		constexpr iterator_base(const bitset& self, difference_type bit) :
			_bitset(&self),
			_bit(bit)
		{}
		
		bitset const* _bitset = {};
		difference_type _bit = {};
	};

	class iterator : public iterator_base<iterator>
	{
	private:
		using base = iterator_base<iterator>;

	public:
		using base::base;
		using reference = bitset::reference;

		constexpr auto operator*() const noexcept -> reference
		{
			SHION_ASSERT(*this != std::default_sentinel);
			return reference{ *this->_bitset, this->_bit };
		}

		constexpr auto operator[](difference_type n) const noexcept -> reference
		{
			return *(*this + n);
		}

	private:
		friend bitset;

		constexpr iterator(const bitset& self, difference_type bit) :
			base(self, bit)
		{}
	};

	class const_iterator : public iterator_base<const_iterator>
	{
	private:
		using base = iterator_base<const_iterator>;

	public:
		using base::base;
		using reference = bitset::const_reference;

		constexpr auto operator*() const noexcept -> reference
		{
			SHION_ASSERT(*this != std::default_sentinel);
			return reference{ *this->_bitset, this->_bit };
		}

		constexpr auto operator[](difference_type n) const noexcept -> reference
		{
			return *(*this + n);
		}

	private:
		friend bitset;
		
		constexpr const_iterator(const bitset& self, difference_type bit) :
			base(self, bit)
		{}
	};
	
	constexpr bitset() = default;
	
	constexpr auto operator[](key_type key) const noexcept -> const_reference
	{
		auto bit = static_cast<difference_type>(key);
		SHION_ASSERT(bit >= 0 && bit < distance());
		return const_reference(*this, bit);
	}
	
	constexpr auto operator[](key_type key) noexcept -> reference
	{
		auto bit = static_cast<difference_type>(key);
		SHION_ASSERT(bit >= 0 && bit < distance());
		return reference(*this, bit);
	}
	
	constexpr auto operator[](difference_type bit) const noexcept -> const_reference
		requires (!std::convertible_to<difference_type, key_type>)
	{
		SHION_ASSERT(bit >= 0 && bit < distance());
		return const_reference(*this, bit);
	}
	
	constexpr auto operator[](difference_type bit) noexcept -> reference
		requires (!std::convertible_to<difference_type, key_type>)
	{
		SHION_ASSERT(bit >= 0 && bit < distance());
		return reference(*this, bit);
	}
	
	static consteval auto size() noexcept -> size_t
	{
		return static_cast<size_t>(N);
	}
	
	static consteval auto distance() noexcept -> difference_type
	{
		return static_cast<difference_type>(size());
	}
	
	static consteval auto capacity() noexcept -> size_t
	{
		return static_cast<size_t>(N);
	}
	
	constexpr auto popcount() const noexcept -> ssize_t
	{
		return std::ranges::fold_left(_data, ssize_t{}, [](ssize_t acc, const _bitmask_type& block) {
			return acc + static_cast<ssize_t>(std::popcount(block));
		});
	}
	
	constexpr auto begin() noexcept -> iterator
	{
		return iterator(*this, 0);
	}
	
	constexpr auto end() noexcept -> iterator
	{
		return iterator(*this, static_cast<difference_type>(N));
	}
	
	constexpr auto begin() const noexcept -> const_iterator
	{
		return const_iterator(*this, 0);
	}
	
	constexpr auto end() const noexcept -> const_iterator
	{
		return const_iterator(*this, static_cast<difference_type>(N));
	}
	
	friend constexpr auto operator<=>(const bitset&, const bitset&) = default;
	
	constexpr explicit operator bool() const noexcept
	{
		for (const _bitmask_type& block : _data)
		{
			if (static_cast<bool>(block))
				return true;
		}
		return false;
	}

private:
	static constexpr auto BLOCK_SHIFT = static_cast<_bitmask_type>(std::bit_width(BITS_PER_BLOCK - 1));
	static constexpr auto BLOCK_MASK = (~_bitmask_type{}) >> (sizeof(_bitmask_type) * CHAR_BIT - BLOCK_SHIFT);
	using _array_type = _bitmask_type[NUM_BLOCKS];

	static constexpr auto _get_block_index(difference_type idx) noexcept -> difference_type
	{
		return idx >> BLOCK_SHIFT;
	}
	
	static constexpr auto _get_bit_index(difference_type idx) noexcept -> difference_type
	{
		constexpr auto mask_shift = (sizeof(_bitmask_type) * CHAR_BIT - BLOCK_SHIFT);
		constexpr auto mask = (~_bitmask_type{}) >> mask_shift;
		return idx & mask;
	}

	constexpr auto _get_block(difference_type bit) noexcept -> T&
	{
		return _data[_get_block_index(bit)];
	}

	constexpr auto _get_block(difference_type bit) const noexcept -> T const&
	{
		return _data[_get_block_index(bit)];
	}
	
	constexpr bool _apply_bit(difference_type bit, std::invocable<_bitmask_type&, _bitmask_type> auto&& op) noexcept
	{
		auto block_idx = _get_block_index(bit);
		auto bit_idx = _get_bit_index(bit);
		auto bit_value = _bitmask_type{ 1 } << bit_idx;
		auto& block = _data[block_idx];
		auto prev = block;
		op(block, bit_value);
		return (prev & bit_value) == bit_value;
	}

	constexpr bool _exchange_bit(difference_type bit, bool value) noexcept
	{
		return this->_apply_bit(bit, [value](_bitmask_type& block, _bitmask_type bit_value) {
			if (value)
				block |= bit_value;
			else
				block &= ~bit_value;
			}
		);
	}

	constexpr bool _xor_bit(difference_type bit, bool value) noexcept
	{
		return this->_apply_bit(bit, [value](_bitmask_type& block, _bitmask_type bit_value) {
			block ^= (bit_value * static_cast<_bitmask_type>(value));
		});
	}

	constexpr bool _and_bit(difference_type bit, bool value) noexcept
	{
		return this->_apply_bit(bit, [value](_bitmask_type& block, _bitmask_type bit_value) {
			block &= (bit_value * static_cast<_bitmask_type>(value));
		});
	}

	constexpr bool _or_bit(difference_type bit, bool value) noexcept
	{
		return this->_apply_bit(bit, [value](_bitmask_type& block, _bitmask_type bit_value) {
			block |= (bit_value * static_cast<_bitmask_type>(value));
		});
	}
	
	constexpr bool _get_bit(difference_type bit) const noexcept
	{
		auto block_idx = _get_block_index(bit);
		auto bit_idx = _get_bit_index(bit);
		auto bit_value = _bitmask_type{ 1 } << bit_idx;
		auto& block = _data[block_idx];
		return (block & bit_value) == bit_value;
	}

	_array_type _data{};
};

template <auto N, typename T>
constexpr bitset<N, T>::const_reference::const_reference(const reference& other) :
	const_reference(static_cast<const_reference const&>(other))
{
}

}

template <auto N, typename T>
struct std::tuple_size<SHION_NAMESPACE ::bitset<N, T>> : std::integral_constant<std::size_t, SHION_NAMESPACE ::bitset<N, T>::size()>
{
};

template <std::size_t I, auto N, typename T>
struct std::tuple_element<I, SHION_NAMESPACE::bitset<N, T>>
{
	using type = typename SHION_NAMESPACE::bitset<N, T>::reference;
};

template <std::size_t I, auto N, typename T>
struct std::tuple_element<I, const SHION_NAMESPACE::bitset<N, T>>
{
	using type = typename SHION_NAMESPACE::bitset<N, T>::const_reference;
};

#endif
