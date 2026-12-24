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
		if( e.fun() == "tp" ) {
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
};

template<typename T>
class TupleVal : public BTree<T> {
public:
	using BTree<T>::BTree;
	TupleVal( BTree<T> const& org ) : BTree<T>(org) {}
	TupleVal( BTree<T>&& org ) : BTree<T>(std::move(org)) {}
	using BTree<T>::operator|;
	using Pair = BTree<T>::Pair;
	void memoize( Smt::Solver& solver ) & {
		BTree<T>::iter( [&]( T& v ){ v.memoize(solver); } );
	}
	Smt::Exp ge( TupleVal const& r, Smt::Solver& solver ) const try {
		return *this | Cases{
			[&]( T const& v ){
				auto const& w = r.gets_val() | []{ throw 0; };
				return v.ge(w);
			},
			[&]( auto const& l1, auto const& l2 ){
				auto const& [r1,r2] = r.gets_pair() | []{ throw 1; };
				return TupleVal(l1).ge(r1,solver) && TupleVal(l2).ge(r2,solver);
			},
		};
	} catch( int ){
		throw Error("#tuple-algebra:ge");
	}
	Smt::Exp eq( TupleVal const& r ) const {
		return *this | Cases{
			[&]( T const& v ){
				return r | Cases{
					[&]( T const& w ){ return v.eq(w); },
					[&]( auto const& r1, auto const& r2 ){ return false; }
				};
			},
			[&]( auto const& l1, auto const& l2 ){
				return r | Cases{
					[&]( T const& w ){ return false; },
					[&]( auto const& r1, auto const& r2 ){ return l1.eq(r1) && [&]{ return l2.eq(r2); }; }
				};
			}
		};
	}
	Smt::Compare order( TupleVal const& r, Smt::Solver& solver ) const try {
		return *this | Cases{
			[&]( T const& v ){
				auto const& w = r.gets_val() | []{ throw 0; };
				return v.order(w,solver);
			},
			[&]( auto const& l1, auto const& l2 ){
				auto const& [r1,r2] = r.gets_pair() | []{ throw 1; };
				auto const& ord0 = TupleVal(l1).order(r1,solver);
				auto ge2 = TupleVal(l2).ge(r2,solver);
				return Smt::Compare{ ord0.ge && ge2, ord0.str };
			},
		};
	} catch( int ){
		throw Error("#tuple-algebra:order");
	}
	Smt::Compare co_order( TupleVal const& r, Smt::Solver& solver ) const {
		throw Error("#tuple-algebra:co_order","\"unimplemented\"");
	}
	Smt::Exp co_ge( TupleVal const& r ) const try {
		return *this | Cases{
			[&]( T const& v ){
				auto const& w = r.gets_val() | []{ throw 0; };
				return v.co_ge(w);
			},
			[&]( auto const& l, auto const& r ){
				auto const& tp2 = r.gets_pair() | []{ throw 1; };
				return TupleVal(l).co_ge(tp2.first) || TupleVal(r).co_ge(tp2.second);
			},
		};
	} catch( int ){
		throw Error("#tuple-algebra:co_ge","\"bad comparison\"");
	}
	Smt::Exp gt_cond( TupleVal const& r, TupleVal const& s, TupleVal const& t ) const {
		// TODO! very restricted
		return BTree<T>::ref_top().gt_cond(r.ref_top(),s.ref_top(),t.ref_top());
	}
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
TupleVal<T> tuple_var( std::string const& name, BTree<S> const& sort, unsigned& i ) {
	return sort | Cases{
		[&]( S const& s ){
			TupleVal<T> ret = { typename T::Var( name + "_" + std::to_string(i), s ) };
			i++;
			return ret;
		},
		[&]( BTree<S> const& l, BTree<S> const& r ){
			auto lv = tuple_var<S,T>(name,l,i);
			auto rv = tuple_var<S,T>(name,r,i);
			return TupleVal<T>{lv,rv};
		}
	};
}

template<typename S, typename T>
Algebra<Template::Sym,TupleVal<T>> tuple_algebra( BTree<S>&& sort ) {
	return [sort=std::move(sort)]( Template::Sym const& f, std::vector<TupleVal<T>>&& args ){
		return f.ref() | Cases{
			[&]( std::string const& var )->TupleVal<T> {
				unsigned i = 0;
				return tuple_var<S,T>(var,sort,i);
			},
			[&]( Template::Fun const& fun )->TupleVal<T> {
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
				return TupleVal<T>(T::ALGEBRA(fun,std::move(vec)));
			},
			[&]( Smt::PreExp const& smt )->TupleVal<T> {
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
	Smt::Compare compare( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const&;
};

struct OrdExp::Lex { OrdExp first, second; };
struct OrdExp::Tp { OrdExp first, second; };

template<typename T>
Smt::Exp OrdExp::weak( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const& {
	if( _sum.gets<OrdExp::Ge>() ) return l.ge(r);
	if( _sum.gets<OrdExp::Eq>() ) return l.eq(r);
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
		auto const& [ge1,gt1] = ord1.compare(solver,l1,r1);
		return ge1 && [&]{ return gt1 || ord2.weak(solver,l2,r2); };
	}
	assert(false);
}
template<typename T>
Smt::Compare OrdExp::compare( Smt::Solver& solver, BTree<T> const& l, BTree<T> const& r ) const& {
	if( _sum.gets<OrdExp::Ge>() ) return l.order(r,solver);
	if( _sum.gets<OrdExp::Eq>() ) return {l.eq(r),false};
	auto const& [l1,l2] = l.gets_pair() | [&]{ throw Error("#tp-order"); };
	auto const& [r1,r2] = r.gets_pair() | [&]{ throw Error("#tp-order"); };
	if( auto const& tp = _sum.gets<Shared<OrdExp::Tp>>() ) {
		auto const& [ord1,ord2] = tp->ref();
		auto const& [ge1,gt1] = ord1.compare(solver,l1,r1);
		if( ge1 == false ) return {false,false};
		return { ge1 && ord2.weak(solver,l2,r2), gt1 };
	}
	if( auto const& lex = _sum.gets<Shared<OrdExp::Lex>>() ) {
		auto const& [ord1,ord2] = lex->ref();
		auto const& [ge1,gt1] = ord1.compare(solver,l1,r1);
		if( ge1 == false ) return {false,false};
		auto const& [ge2,gt2] = ord2.compare(solver,l2,r2);
		if( ge2 == false ) return {ge1 && gt1, true};
		auto const& gt1l = solver.let(Smt::BOOL,gt1);
		return { ge1 && (gt1l || ge2), gt1l || gt2 };
	}
	assert(false);
}


#endif