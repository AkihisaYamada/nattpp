#ifndef _POLY_HPP
#define _POLY_HPP
#include"util.hpp"
#include"smt.hpp"
#include"template.hpp"

struct Poly;
struct MPoly;

std::ostream& operator<<( std::ostream& os, Poly const& p );
std::ostream& operator<<( std::ostream& os, MPoly const& p );

struct Range {
	enum Value { NONE, POS, NEG, FULL };
	Value val;
	constexpr Range( Value val ) : val(val) {}
	constexpr operator Value() const { return val; }
	static Range of( std::string const& );
	static Range of( Exp const& );
	Range operator*( Range r2 ) const {
		switch(val) {
		case Range::NONE:
			return r2;
		case Range::POS:
			switch(r2) {
			case Range::NONE: case Range::POS: return Range::POS;
			case Range::NEG: return Range::NEG;
			default: return Range::FULL;
			}
		case Range::NEG:
			switch(r2) {
			case Range::NONE: case Range::POS: return Range::NEG;
			case Range::NEG: return Range::POS;
			default: return Range::FULL;
			}
		default:
			return Range::FULL;
		}
	}
};

struct Poly {
	struct Error : ::Error {
		using ::Error::Error;
	};
	struct Add {};
	static Add constexpr ADD = {};
	struct Mul {};
	static Mul constexpr MUL = {};
	struct Cond { Smt::PreExp exp; };
	struct Var : std::string {
		Range range;
		Var( std::string_view const& str, Range range ) : std::string(str), range(range) {}
		Var( Var const& other ) = default;
	};
	using Sig = Sum<Add,Mul,Cond,Smt::PreExp,Var>;
	struct VarSet : Map<std::string,Range> {
		using Map::Map;
		Smt::PreExp quantify( Smt::BaseSort sort, Smt::PreExp const& body ) const {
			auto ret = body;
			for( auto const& [var,range] : *this ) {
				ret = Smt::ForAll(var,sort) >>= [&]{
					switch(range){
						case Range::POS: return Smt::Exp(Smt::Local(var)).ge(0);
						case Range::NEG: return Smt::Exp(Smt::Local(var)).le(0);
						default: return Smt::Exp(true);
					}
				}() >>= ret;
			}
			return ret;
		}
	};
	struct VarProd {
		std::multiset<Var> _vars;
		Range _range;
		VarProd( std::multiset<Var>&& org, Range range ) : _vars(std::move(org)), _range(range) {}
	public:
		VarProd() : _range(Range::NONE) {}
		VarProd( Var const& v ) : _vars{v}, _range(v.range) {}
		Range range() const {
			return _range;
		}
		std::multiset<Var> const& vars() const {
			return _vars;
		}
		VarProd operator*( VarProd const& vs2 ) const {
			std::multiset<Var> vs = _vars;
			vs.insert(vs2.vars().begin(),vs2.vars().end());
			return VarProd( std::move(vs), _range * vs2._range );
		}
		auto operator==( VarProd const& vs2 ) const {
			return _vars == vs2._vars;
		}
		auto operator<=>( VarProd const& vs2 ) const {
			return _vars <=> vs2._vars;
		}
		Smt::PreExp as_smt() const;
		friend Poly;
	};
private:
	OrdMap<VarProd,Smt::PreExp> _monoms;
	VarSet _vars;
	Opt<Smt::PreExp> _as_smt;
public:
	Poly() {}
	template<typename T> requires std::is_constructible_v<Smt::PreExp,T>
	Poly( T&& c ) : _monoms{{{},Smt::PreExp(std::forward<T>(c))}} {}
	Poly( Var const& v ) : _monoms{{v,1}}, _vars{{v,v.range}} {}
	OrdMap<VarProd,Smt::PreExp>& monoms()& {
		return _monoms;
	}
	OrdMap<VarProd,Smt::PreExp> const& monoms() const& {
		return _monoms;
	}
	Smt::PreExp operator[]( VarProd const& vars ) const& {
		if( auto const& c = _monoms.gets(vars) ) {
			return *c;
		}
		return Smt::PreExp(0);
	}
	void set_coeff( VarProd const& vars, Smt::PreExp const& coeff ) {
		if( _monoms.emplace(vars,coeff).second ) {
			for( auto const& var : vars._vars ) {
				_vars.emplace(var,var.range);
			}
		}
	}
	void memoize( Smt::Solver& solver )& {
		for( auto& [vs,coeff] : _monoms ) {
			coeff = solver.let(coeff);
		}
	}
	VarSet vars()&& { return std::move(_vars); }
	VarSet const& vars() const& { return _vars; }
	bool is_const() const {
		return _vars.empty();
	}
	Smt::Exp bounded_below() const;
	Smt::Exp bounded_above() const;
	Poly monom_mult( Smt::PreExp const& c, VarProd const& vs ) const {
		Poly ret;
		for( auto& [vs1,c1] : _monoms ) {
			ret.set_coeff( vs1 * vs, c * c1 );
		}
		return ret;
	}
	Smt::PreExp as_smt()&;
	Smt::PreExp ge_exp( Poly& y )& {
		return as_smt().ge(y.as_smt());
	}
	Smt::PreExp gt_exp( Poly& y )& {
		return as_smt().gt(y.as_smt());
	}
	friend Poly ite( Poly const& c, Poly const& p1, Poly const& p2 );
	static Algebra<Template::Sym,Poly> algebra_of_range( Range ran );
	static Algebra<Template::Sym,Poly> const ALGEBRA;
	static Algebra<Template::Sym,Poly> const POS_ALGEBRA;
	static int test();
};

extern Poly operator+( Poly const& p1, Poly const& p2 );
extern Poly& operator+=( Poly& p1, Poly const& p2 );
extern Poly operator-( Poly const& p1, Poly const& p2 );
inline Poly operator-( Poly const& p ) {
	return p.monom_mult(-1,{});
}
inline Poly operator*( Poly const& p1, Poly const& p2 ) {
	Poly ret;
	for( auto const& [vs2,c2] : p2.monoms() ) {
		ret += p1.monom_mult(c2,vs2);
	}
	return ret;
}
inline Poly& operator*=( Poly& p1, Poly const& p2 ) {
	return p1 = p1 * p2;
}
template<>
Smt::Exp smt_eq( Poly const& x, Poly const& y );
template<>
Smt::Exp smt_ge( Poly const& x, Poly const& y );
template<>
Smt::Exp smt_gt( Poly const& x, Poly const& y );
template<>
inline Smt::Exp smt_co_ge( Poly const& x, Poly const& y ) {
	return smt_gt(y,x);
}
template<>
Smt::Compare smt_order( Poly const& x, Poly const& y );
template<>
Smt::Compare smt_order( Poly const& x, Poly const& y );
template<>
inline Smt::Compare smt_co_order( Poly const& x, Poly const& y ) {
	return smt_order(x,y);
}
/** Establishes x > y, assuming x >= y and s >= t.
 * Meaningful only if y and t are constant, otherwise false.
 */
Smt::Exp smt_gt_cond( Poly const& x, Poly const& y, Poly const& s, Poly const& t );

template<>
Smt::Compare smt_order( Smt::Solver& solver, MPoly const& x, MPoly const& y );

struct MPoly {
private:
	std::vector<Poly> _cands;
public:
	using Var = Poly::Var;
	/** -∞ */
	MPoly() {}
	template<typename T> requires std::is_constructible_v<Poly,T>
	MPoly( T&& arg ) { _cands.emplace_back( std::forward<T>(arg) ); }
	std::vector<Poly> const& cands() const& { return _cands; }
	std::vector<Poly>& cands()& { return _cands; }
	static Algebra<Template::Sym,MPoly> algebra_of_range( Range ran );
	static Algebra<Template::Sym,MPoly> const ALGEBRA, POS_ALGEBRA;
	void memoize( Smt::Solver& solver )& {
		for( auto& p : _cands ) {
			p.memoize(solver);
		}
	}
	Smt::PreExp ge_exp( MPoly& y )&;
	Smt::PreExp gt_exp( MPoly& y )&;
	Poly::VarSet const& vars() const& {// TODO
		return _cands[0].vars();
	}
};
inline MPoly operator+( MPoly const& x, MPoly const& y ) {
	MPoly ret;
	for( auto const& xp : x.cands() ) {
		for( auto const& yp : y.cands() ) {
			ret.cands().emplace_back( xp + yp );
		}
	}
	return ret;
}
inline MPoly operator-( MPoly const& x ) {
	MPoly ret;
	for( auto const& xp : x.cands() ) {
		ret.cands().emplace_back(-xp);
	}
	return ret;
}
inline MPoly operator*( MPoly const& x, MPoly const& y ) {
	MPoly ret;
	for( auto const& xp : x.cands() ) {
		for( auto const& yp : y.cands() ) {
			ret.cands().emplace_back( xp * yp );
		}
	}
	return ret;
}
inline MPoly& operator+=( MPoly& x, MPoly const& y ) {
	return x = x + y;
}
inline MPoly& operator*=( MPoly& x, MPoly const& y ) {
	return x = x * y;
}
inline MPoly& max_eq( MPoly& x, MPoly const& y ) {
	for( auto const& yc : y.cands() ) {
		x.cands().emplace_back(yc);
	}
	return x;
}
inline MPoly ite( MPoly const& cm, MPoly const& tm, MPoly const& em ) {
	assert( cm.cands().size() == 1 );
	auto const& cp = cm.cands()[0];
	MPoly ret;
	for( auto const& tp : tm.cands() ) {
		for( auto const& ep : em.cands() ) {
			ret.cands().emplace_back(ite(cp,tp,ep));
		}
	}
	return ret;
}
template<>
inline Smt::Exp smt_eq( MPoly const& x, MPoly const& y ) {
	if( x.cands().size() == 1 && y.cands().size() == 1 ) {
		return smt_eq( x.cands()[0], y.cands()[0] );
	}
	throw Error("#max-poly:smt_eq","not implemented");
}
template<>
Smt::Exp smt_ge( MPoly const& x, MPoly const& y );
template<>
Smt::Exp smt_co_ge( MPoly const& x, MPoly const& y );
template<>
Smt::Compare smt_order( Smt::Solver& solver, MPoly const& x, MPoly const& y );
template<>
inline Smt::Compare smt_co_order( Smt::Solver& solver, MPoly const& x, MPoly const& y ) {
	return smt_order(solver,y,x);
}
template<>
Smt::Exp smt_gt_cond( MPoly const& x, MPoly const& y, MPoly const& s, MPoly const& t );


std::ostream& operator<<( std::ostream& os, Poly::Sig const& f );

std::ostream& operator<<( std::ostream& os, Range const& r );

std::ostream& operator<<( std::ostream& os, Poly::Var const& v );

std::ostream& operator<<( std::ostream& os, Poly::VarProd const& vs );

#endif