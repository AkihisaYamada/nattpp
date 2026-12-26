#ifndef TPALGEBRA_HPP
#define TPALGEBRA_HPP
#include"template.hpp"
#include"poly.hpp"
#include <concepts>
#include <string>
#include <type_traits>

template<typename T>
struct BTree {
	using Pair = std::pair<BTree<T>,BTree<T>>;
private:
	Sum<T,Shared<Pair>> _sum;
public:
	template<typename U>
		requires ( std::convertible_to<U, T> && (!std::same_as<std::remove_cvref_t<U>, T>) )
	BTree( U&& v ) : BTree(T(std::forward<U>(v))) {}
	BTree( T&& v ) : _sum( std::forward<T>(v) ) {}
	BTree( BTree const& l, BTree const& r ) : _sum( Shared<Pair>::make(l,r) ) {}
	BTree( BTree&& l, BTree&& r ) : _sum( Shared<Pair>::make(std::move(l),std::move(r)) ) {}
	Opt<Pair const&> gets_pair() const& {
		return _sum.template gets<Shared<Pair>>() >>= []( Shared<Pair> const& p )->Opt<Pair const&>{ return {p.ref()}; };
	}
	Opt<Pair&> gets_pair() & {
		return _sum.template gets<Shared<Pair>>() >>= []( auto& p )->Opt<Pair&>{ return {p.ref()}; };
	}
	Opt<Pair> gets_pair() && {
		return _sum.template gets<Shared<Pair>>() >>= []( auto const& p ){ return Opt{p.ref()}; };
	}
	Opt<T const&> gets_val() const& {
		return _sum.template gets<T>();
	}
	Opt<T&> gets_val() & {
		return _sum.template gets<T>();
	}
	Opt<T> gets_val() && {
		return _sum.template gets<T>();
	}
	template<typename Fl, typename Fn>
	requires ( std::is_invocable_v<Fl const&, T&> && std::is_invocable_v<Fn const&, BTree&, BTree&> )
	auto operator|( Cases<Fl,Fn> const& cs ) & -> std::invoke_result_t<Fl const&,T&> {
		using R = std::invoke_result_t<Fl const&,T&>;
		static_assert(std::same_as<R,std::invoke_result_t<Fn const&,BTree&,BTree&>>);
		return _sum | Cases{
			[&]( T& v )->R { return std::get<0>(cs.fs)(v); },
			[&]( Shared<Pair>& p )->R { auto& [l,r] = p.ref(); return std::get<1>(cs.fs)(l,r); }
		};
	}
	template<typename Fl, typename Fn>
	requires ( std::is_invocable_v<Fl const&, T const&> && std::is_invocable_v<Fn const&, BTree const&, BTree const&> )
	auto operator|( Cases<Fl,Fn> const& cs ) const -> std::invoke_result_t<Fl const&,T const&> {
		using R = std::invoke_result_t<Fl const&,T const&>;
		static_assert(std::same_as<R,std::invoke_result_t<Fn const&,BTree const&,BTree const&>>);
		return _sum | Cases{
			[&]( T const& v )->R { return std::get<0>(cs.fs)(v); },
			[&]( Shared<Pair> const& p )->R { auto const& [l,r] = p.ref(); return std::get<1>(cs.fs)(l,r); }
		};
	}
	BTree const& car() const& {
		return *this | Cases{
			[]( T const& )->BTree const& { throw Error("#tuple-algebra:car","\"not cons\""); },
			[]( BTree const& l, BTree const& r )->BTree const& { return l; }
		};
	}
	BTree const& cdr() const& {
		return *this | Cases{
			[]( T const& )->BTree const& { throw Error("#tuple-algebra:cdr","\"not cons\""); },
			[]( BTree const& l, BTree const& r )->BTree const& { return r; }
		};
	}
	T const& ref_top() const& {
		return *this | Cases{
			[]( T const& v )->T const& { return v; },
			[]( BTree const& x, BTree const& y )->T const& { return x.ref_top(); }
		};
	}
	operator Exp() const& {
		return *this | Cases{
			[]( T const& v ){ return (Exp)v; },
			[]( BTree const& x, BTree const& y ){ return Exp{"cons",x,y}; }
		};
	}
	void iter( std::function<void(T&)> const& f ) & {
		*this | Cases{
			[&]( T& v ){ f(v); },
			[&]( auto& x, auto& y ){ x.iter(f); y.iter(f); },
		};
	}
	template<typename R>
	R map_fold(
		std::function<R(T const&)> const& f,
		std::function<R(R const&,std::function<R const&()> const&)> const& cons
	) {
		return *this | Cases{
			f,
			[&]( auto const& x, auto const& y ){
				return cons( x.map(f,cons), [&]{ return y.map(f,cons); });
			}
		};
	}
	static BTree of( Exp const& e ) {
		if( e.fun() == "cons" ) {
			if( e.args().size() != 2 ) throw Error("#btree:of","\"wrong arity on tp\"",std::to_string(e.args().size()));
			return {of(e.arg(0)),of(e.arg(1))};
		}
		return {T::of(e)};
	}
	friend std::ostream& operator<<( std::ostream& os, BTree const& t ) {
		return t | Cases{
			[&]( T const& v )->auto& { return os << v; },
			[&]( auto const& l, auto const& r )->auto& {
				return os << "(cons " << l << ' ' << r << ')';
			},
		};
	}
	void memoize( Smt::Solver& solver ) & {//TODO: reconsider
		BTree<T>::iter( [&]( T& v ){ v.memoize(solver); } );
	}
};

template<typename T>
Smt::Exp smt_eq( BTree<T> const& l, BTree<T> const& r ) {
	return l | Cases{
		[&]( T const& v ){
			return r | Cases{
				[&]( T const& w )->Smt::Exp { return smt_eq(v,w); },
				[&]( auto const& r1, auto const& r2 )->Smt::Exp { return false; }
			};
		},
		[&]( auto const& l1, auto const& l2 ){
			return r | Cases{
				[&]( T const& w )->Smt::Exp { return false; },
				[&]( auto const& r1, auto const& r2 ){ return smt_eq(l1,r1) && [&]{ return smt_eq(l2,r2); }; }
			};
		}
	};
}

template<typename T>
Smt::Exp smt_ge( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) try {
	return l | Cases{
		[&]( T const& v ){
			auto const& w = r.gets_val() | []{ throw 0; };
			return smt_ge(solver,v,w);
		},
		[&]( auto const& l1, auto const& l2 ){
			auto const& [r1,r2] = r.gets_pair() | []{ throw 1; };
			return smt_ge(solver,l1,r1) && smt_ge(solver,l2,r2);
		},
	};
} catch( int ){
	throw Error("#tuple-algebra:smt_ge");
}

template<typename T>
Smt::Exp smt_co_ge( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) try {
	return l | Cases{
		[&]( T const& v ){
			auto const& w = r.gets_val() | []{ throw 0; };
			return smt_co_ge(solver,v,w);
		},
		[&]( auto const& l1, auto const& l2 ){
			auto const& [r1,r2] = r.gets_pair() | []{ throw 1; };
			return smt_co_ge(solver,l1,r1) || smt_co_ge(solver,l2,r2);
		},
	};
} catch( int ){
	throw Error("#tuple-algebra:co_ge","\"bad comparison\"");
}

template<typename T>
Smt::Exp smt_gt_cond( BTree<T> const& l, BTree<T> const& r, BTree<T> const& s, BTree<T> const& t ) {
	// TODO! very restricted
	return smt_gt_cond(l.ref_top(),r.ref_top(),s.ref_top(),t.ref_top());
}

template<typename T>
Smt::Compare smt_order( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) try {
	return l | Cases{
		[&]( T const& v )->Smt::Compare {
			auto const& w = r.gets_val() | []{ throw 0; };
			return smt_order(solver,v,w);
		},
		[&]( auto const& l1, auto const& l2 )->Smt::Compare {
			auto const& [r1,r2] = r.gets_pair() | []{ throw 1; };
			auto const& [ge1,gt1] = smt_order(solver,l1,r1);
			return { ge1 && smt_ge(solver,l2,r2), gt1 };
		},
	};
} catch( int ){
	throw Error("#tuple-algebra:smt_order");
}

template<typename T>
Smt::Compare smt_co_order( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) {
	throw Error("#tuple-algebra:smt_co_order","\"unimplemented\"");
}


template<typename T>
class TupleVal : public BTree<T> {
public:
	using BTree<T>::BTree;
	TupleVal( BTree<T> const& org ) : BTree<T>(org) {}
	TupleVal( BTree<T>&& org ) : BTree<T>(std::move(org)) {}
	using BTree<T>::operator|;
	using Pair = BTree<T>::Pair;
	Smt::PreExp gt_exp( TupleVal& y ) & {
		throw Error("#tuple-algebra:gt_exp","\"not implemented\"");
	}
	Smt::PreExp ge_exp( TupleVal& y ) & {
		throw Error("#tuple-algebra:gt_exp","\"not implemented\"");
	}
	Poly::VarSet const& vars() const& {
		throw Error("#tuple-algebra:vars","\"not implemented\"");
	}
};

template<typename S, typename T>
BTree<T> tuple_var( std::string const& name, BTree<S> const& sort, unsigned& i ) {
	return sort | Cases{
		[&]( S const& s ){
			BTree<T> ret = { typename T::Var( name + "_" + std::to_string(i), s ) };
			i++;
			return ret;
		},
		[&]( BTree<S> const& l, BTree<S> const& r ){
			auto lv = tuple_var<S,T>(name,l,i);
			auto rv = tuple_var<S,T>(name,r,i);
			return BTree<T>{lv,rv};
		}
	};
}

template<typename S, typename T>
Algebra<Template::Sym,BTree<T>> tuple_algebra( BTree<S>&& sort ) {
	return [sort=std::move(sort)]( Template::Sym const& f, std::vector<BTree<T>>&& args ){
		return f.ref() | Cases{
			[&]( std::string const& var )->BTree<T> {
				unsigned i = 0;
				return tuple_var<S,T>(var,sort,i);
			},
			[&]( Template::Fun const& fun )->BTree<T> {
				auto check_arity = [&]( uint8_t ar ){
					if( args.size() != ar ) throw Error("#tuple-algebra","\"too many arguments\"",fun.name,std::to_string(args.size()));
				};
				if( fun.name == "car" ) {
					check_arity(1);
					return args[0].car();
				}
				if( fun.name == "cdr" ) {
					check_arity(1);
					return args[0].cdr();
				}
				if( fun.name == "cdar" ) {
					check_arity(1);
					return args[0].cdr().car();
				}
				if( fun.name == "cddr" ) {
					check_arity(1);
					return args[0].cdr().cdr();
				}
				if( fun.name == "cons" ) {
					check_arity(2);
					return {std::move(args[0]),std::move(args[1])};
				}
				auto vec = std::vector<T>();
				for( auto&& arg : args ) {
					vec.push_back( std::move( arg.gets_val() | [&]{
						throw Error("#tuple-algebra","\"applying function on non-values\"",fun.name);
					} ) );
				}
				return BTree<T>(T::ALGEBRA(fun,std::move(vec)));
			},
			[&]( Smt::PreExp const& smt )->BTree<T> {
				return {T(smt)};
			}
		};
	};
}

class OrdExp {
public:
	struct Ge {};
	struct Eq {};
	struct Tp;
	struct Lex;
private:
	Sum<Ge,Eq,Shared<Tp>,Shared<Lex>> _sum;
public:
	OrdExp( Ge x ) : _sum(x) {}
	OrdExp( Eq x ) : _sum(x) {}
	OrdExp( Lex&& lex ) : _sum( Shared<Lex>::make(std::move(lex)) ) {}
	OrdExp( Tp&& tp ) : _sum( Shared<Tp>::make(std::move(tp)) ) {}
	template<typename T>
	Smt::Exp weak( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const&;
	template<typename T>
	Smt::Compare order( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const&;
	static OrdExp of( Exp const& e );
};

struct OrdExp::Lex { OrdExp first, second; };
struct OrdExp::Tp { OrdExp first, second; };

inline OrdExp OrdExp::of( Exp const& e ) {
	auto const& [f,args] = e.ref();
	if( f == ">=" ) {
		if( !args.empty() ) throw Error("#ord-exp",e);
		return Ge();
	} else if( f == "=" ) {
		if( !args.empty() ) throw Error("#ord-exp",e);
		return Eq();
	} else if( f == "tp" ) {
		if( args.size() != 2 ) throw Error("#ord-exp",e);
		return Tp(of(args[0]),of(args[1]));
	} else if( f == "lex" ) {
		if( args.size() != 2 ) throw Error("#ord-exp",e);
		return Lex(of(args[0]),of(args[1]));
	} else {
		throw Error("#order-exp:of","\"malformed\"",e);
	}
}

template<typename T>
Smt::Exp OrdExp::weak( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const& {
	if( _sum.gets<OrdExp::Ge>() ) return smt_ge(solver,l,r);
	if( _sum.gets<OrdExp::Eq>() ) return smt_eq(l,r);
	auto const& [l1,l2] = l.gets_pair() | [&]{ throw Error("#ord-exp:weak"); };
	auto const& [r1,r2] = r.gets_pair() | [&]{ throw Error("#ord-exp:weak"); };
	if( auto tp = _sum.gets<Shared<OrdExp::Tp>>() ) {
		auto const& [ord1,ord2] = tp->ref();
		return ord1.weak(solver,l1,r1) && [&]{ return ord2.weak(solver,l2,r2); };
	}
	if( auto lex = _sum.gets<Shared<OrdExp::Lex>>() ) {
		auto const& [ord1,ord2] = lex->ref();
		auto const& [l1,l2] = l.gets_pair() | [&]{ throw Error("#ord-exp:weak"); };
		auto const& [r1,r2] = r.gets_pair() | [&]{ throw Error("#ord-exp:weak"); };
		auto const& [ge1,gt1] = ord1.order(solver,l1,r1);
		return ge1 && [&]{ return gt1 || ord2.weak(solver,l2,r2); };
	}
	assert(false);
}
template<typename T>
Smt::Compare OrdExp::order( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const& {
	if( _sum.gets<OrdExp::Ge>() ) return smt_order(solver,l,r);
	if( _sum.gets<OrdExp::Eq>() ) return {smt_eq(l,r),false};
	auto const& [l1,l2] = l.gets_pair() | [&]{ throw Error("#tp-order"); };
	auto const& [r1,r2] = r.gets_pair() | [&]{ throw Error("#tp-order"); };
	if( auto const& tp = _sum.gets<Shared<OrdExp::Tp>>() ) {
		auto const& [ord1,ord2] = tp->ref();
		auto const& [ge1,gt1] = ord1.order(solver,l1,r1);
		if( ge1 == false ) return {false,false};
		return { ge1 && ord2.weak(solver,l2,r2), gt1 };
	}
	if( auto const& lex = _sum.gets<Shared<OrdExp::Lex>>() ) {
		auto const& [ord1,ord2] = lex->ref();
		auto const& [ge1,gt1] = ord1.order(solver,l1,r1);
		if( ge1 == false ) return {false,false};
		auto const& [ge2,gt2] = ord2.order(solver,l2,r2);
		if( ge2 == false ) return {ge1 && gt1, true};
		auto const& gt1l = solver.let(Smt::BOOL,gt1);
		return { ge1 && (gt1l || ge2), gt1l || gt2 };
	}
	assert(false);
}


#endif