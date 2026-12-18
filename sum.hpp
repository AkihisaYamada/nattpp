#ifndef _SUM_HPP
#define _SUM_HPP

#include<variant>
#include "opt.hpp"

#define ASSERTED(p) ([&](auto&& x)->decltype(auto){ assert(x); return static_cast<decltype(x)>(x); }(p))

/**
 * @brief Wrapper for std::variant.
 * 
 * @tparam Ts 
 */
template<typename... Ts>
class Sum {
//	static_assert( (std::is_nothrow_move_constructible_v<Ts> && ...) );// "valueless" state is impossible
	std::variant<Ts...> _un;
public:
	Sum() {}
	template<typename T>
		requires std::is_constructible_v<std::variant<Ts...>,T>
	constexpr Sum( T && v ) : _un(std::forward<T>(v)) {}
	template<class T, class... Args>
	constexpr explicit Sum(std::in_place_type_t<T> x, Args&&... args) :
		_un(x,std::forward<Args>(args)...)
		{}
	template<std::size_t n>
	Opt<std::variant_alternative_t<n,std::variant<Ts...>> const&> gets() const& {
		if( auto p = std::get_if<n>(&_un) ) {
			return {*p};
		}
		return {};
	}
	template<std::size_t n>
	Opt<std::variant_alternative_t<n,std::variant<Ts...>>&> gets() & {
		if( auto p = std::get_if<n>(&_un) ) {
			return {*p};
		}
		return {};
	}
	template<std::size_t n>
	Opt<std::variant_alternative_t<n,std::variant<Ts...>>> gets() && {
		if( auto p = std::get_if<n>(&_un) ) {
			return {std::move(*p)};
		}
		return {};
	}
	/**
	 * @brief Optional reference access
	 * 
	 * @tparam T 
	 * @return Opt<T const&> 
	 */
	template<typename T>
	Opt<T const&> gets() const & {
		if( auto p = std::get_if<T>(&_un) ) {
			return {*p};
		}
		return {};
	}
	template<typename T>
	Opt<T&> gets() & {
		if( auto p = std::get_if<T>(&_un) ) {
			return {*p};
		}
		return {};
	}
	template<typename T>
	Opt<T> gets() && {
		if( auto p = std::get_if<T>(&_un) ) {
			return {*p};
		}
		return {};
	}
	/** @brief required access */
	template<std::size_t n>
	std::variant_alternative_t<n,std::variant<Ts...>> const& get() const& {
		return *ASSERTED(gets<n>());
	}
	template<std::size_t n>
	std::variant_alternative_t<n,std::variant<Ts...>>& get() & {
		return *ASSERTED(gets<n>());
	}
	template<std::size_t n>
	std::variant_alternative_t<n,std::variant<Ts...>> get() && {
		return *ASSERTED(gets<n>());
	}
	template<typename T>
	T const& get() const & {
		return *ASSERTED(gets<T>());
	}
	template<typename T>
	T& get() & {
		return *ASSERTED(gets<T>());
	}
	template<typename T>
	T get() && {
		return *ASSERTED(gets<T>());
	}
	friend bool operator==( Sum const& x, Sum const& y ) {
		return x._un == y._un;
	}
	friend bool operator<( Sum const& x, Sum const& y ) {
		return x._un < y._un;
	}
	template<typename... Fs>
	requires ( sizeof...(Fs) == sizeof...(Ts) && ( std::is_invocable_v<Fs const&, Ts const&> && ... ) )
	constexpr auto operator|( Cases<Fs...> const& cs ) const
		-> std::common_reference_t< std::invoke_result_t<Fs const&, Ts const&>... >
	{	using R  = std::common_reference_t< std::invoke_result_t< Fs const&, Ts const& >... >;
		using C  = Cases<Fs...>;
		using Fn = R (*)( std::variant<Ts...> const&, C const& );
		return [&]<std::size_t... Is>( std::index_sequence<Is...> ) -> R {
			constexpr Fn table[] = {
				+[]( std::variant<Ts...> const& u, C const& c ) -> R {
					return std::invoke( std::get<Is>( c.fs ), std::get<Is>( u ) );
				}...
			};
			return table[ _un.index() ]( _un, cs );
		}( std::index_sequence_for<Fs...>{} );
	}
	template<typename... Fs>
	requires ( sizeof...(Fs) == sizeof...(Ts) && ( std::is_invocable_v<Fs const&, Ts&> && ... ) )
	constexpr auto operator|( Cases<Fs...> const& cs ) &
		-> std::common_reference_t< std::invoke_result_t<Fs const&, Ts&>... >
	{	using R  = std::common_reference_t< std::invoke_result_t< Fs const&, Ts& >... >;
		using C  = Cases<Fs...>;
		using Fn = R (*)( std::variant<Ts...>&, C const& );
		return [&]<std::size_t... Is>( std::index_sequence<Is...> ) -> R {
			constexpr Fn table[] = {
				+[]( std::variant<Ts...>& u, C const& c ) -> R {
					return std::invoke( std::get<Is>( c.fs ), std::get<Is>( u ) );
				}...
			};
			return table[ _un.index() ]( _un, cs );
		}( std::index_sequence_for<Fs...>{} );
	}
};

#endif