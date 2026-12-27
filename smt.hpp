#ifndef _SMT_HPP
#define _SMT_HPP

#include<iostream>
#include<numeric>
#include"util.hpp"
#include"set.hpp"
#include"algebra.hpp"
#include"proc.hpp"

class Smt {
public:
	class Solver;
	struct Error : ::Error {
		using ::Error::Error;
	};
	class BaseSort {
		std::string _name;
		BaseSort( char const* name ) : _name(name) {}
		BaseSort( std::string const& name ) : _name(name) {}
	public:
		std::string name() && { return _name; }
		std::string const& name() const& { return _name; }
		static BaseSort of( ::Exp const& );
		friend Smt;
		bool operator==( Smt::BaseSort const& y ) const& = default;
	};
	class Rat {
		int64_t _numen; uint64_t _denom;
	public:
		Rat( int64_t i ) : _numen(i), _denom(1) {}
		Rat( int64_t numen, int64_t denom ) {
			int64_t gcd = std::gcd(numen,denom);
			_numen = numen/gcd;
			_denom = denom/gcd;
		}
		friend bool operator==( Rat const&, Rat const& ) = default;
		int64_t numen() const { return _numen; }
		uint64_t denom() const { return _denom; }
		friend Rat operator-( Rat const& x ) {
			return Rat(-x._numen,x._denom);
		}
		friend Rat operator+( Rat const& x, Rat const& y ) {
			uint64_t n = std::gcd(x._denom,y._denom);
			uint64_t m = y._denom/n;
			return Rat( x._numen * m + y._numen * (x._denom / n), x._denom * m );
		}
		friend Rat& operator+=( Rat& x, Rat const& y ) {
			return x = x + y;
		}
		friend Rat& operator*=( Rat& x, Rat const& y ) {
			int64_t ngcd = std::gcd(x._numen,y._denom);
			int64_t dgcd = std::gcd(x._denom,y._numen);
			x._numen = x._numen / ngcd * (y._numen / dgcd);
			x._denom = x._denom / dgcd * (y._denom / ngcd);
			return x;
		}
		friend Rat operator*( Rat const& x, Rat const& y ) {
			Rat z = x;
			return z+=y;
		}
		friend auto operator<=>(Rat const& x, Rat const& y) {
			return x._numen * y._denom <=> y._numen * x._denom;
		}
	};
	class Val {
		Sum<int64_t,Rat> _sum;
	public:
		Val( int64_t i ) : _sum(i) {}
		Val( Rat r ) : _sum(r) {}
		Opt<int64_t const&> is_int() const& { return _sum.gets<int64_t>(); }
		Opt<int64_t> is_int()&& { return _sum.gets<int64_t>(); }
		Opt<int64_t&> is_int()& { return _sum.gets<int64_t>(); }
		Opt<Rat const&> is_rat() const& { return _sum.gets<Rat>(); }
		Opt<Rat> is_rat()&& { return _sum.gets<Rat>(); }
		Opt<Rat&> is_rat()& { return _sum.gets<Rat>(); }
		friend bool operator==( Val const& x, Val const& y ) {
			if( auto const& xi = x.is_int() ) {
				if( auto const& yi = y.is_int() ) {
					return *xi == *yi;
				} else if( auto const& yr = y.is_rat() ) {
					return yr->denom() == 1 && *xi == yr->numen();
				}
			} else if( auto const& xr = x.is_rat() ) {
				if( auto const& yi = y.is_int() ) {
					return xr->denom() == 1 && xr->numen() == *yi;
				} else if( auto const& yr = y.is_rat() ) {
					return *xr == *yr;
				}
			}
			assert(false);
		}
		friend auto operator<=>( Val const& x, Val const& y ) {
			if( auto xi = x.is_int() ) {
				if( auto yi = y.is_int() ) {
					return *xi <=> *yi;
				} else if( auto yr = y.is_rat() ) {
					return *xi <=> *yr;
				}
			} else if( auto xr = x.is_rat() ) {
				if( auto yi = y.is_int() ) {
					return *xr <=> *yi;
				} else if( auto yr = y.is_rat() ) {
					return *xr <=> *yr;
				}
			}
			assert(false);
		}
		friend Val& operator+=( Val& x, Val const& y ) {
			if( auto xi = x._sum.gets<int64_t>() ) {
				if( auto yi = y._sum.gets<int64_t>() ) {
					*xi += *yi;
					return x;
				}
				if( auto yr = y._sum.gets<Rat>() ) {
					return x = *xi + *yr;
				}
			} else if( auto xr = x._sum.gets<Rat>() ) {
				if( auto yi = y._sum.gets<int64_t>() ) {
					*xr += *yi;
					return x;
				}
				if( auto yr = y._sum.gets<Rat>() ) {
					*xr += *yr;
					return x;
				}
			}
			assert(false);
		}
		friend Val operator-( Val x ) {
			return x._sum | Cases{
				[]( int64_t i ){ return Val(-i); },
				[]( Rat r ){ return Val(-r); }
			};
		}
		friend Val operator+( Val x, Val const& y ) {
			return x+=y;
		}
		friend Val& operator*=( Val& x, Val const& y ) {
			if( auto xi = x._sum.gets<int64_t>() ) {
				if( auto yi = y._sum.gets<int64_t>() ) {
					*xi *= *yi;
					return x;
				}
				if( auto yr = y._sum.gets<Rat>() ) {
					return x = *xi * *yr;
				}
			} else if( auto xr = x._sum.gets<Rat>() ) {
				if( auto yi = y._sum.gets<int64_t>() ) {
					*xr *= *yi;
					return x;
				}
				if( auto yr = y._sum.gets<Rat>() ) {
					*xr *= *yr;
					return x;
				}
			}
			assert(false);
		}
		friend Val operator*( Val x, Val const& y ) {
			return x *= y;
		}
	};
	class Sort {
		struct _Cons;
		Sum<BaseSort,Shared<_Cons>> _un;
	public:
		Sort( BaseSort const& base ) : _un(base) {}
		Sort( Sort const& x, Sort const& y );
		Opt<BaseSort const&> base() const & {
			return _un.gets<BaseSort>();
		}
		OptShared<_Cons> cons() const &;
		static Sort of( ::Exp const& x );
	};

	static BaseSort const BOOL, INT, REAL;
	class Logic {
		bool _linear;
		char const* _str;
		BaseSort const& _base_sort;
		friend Smt;
		Logic( char const* str, bool linear, BaseSort const& base_sort ) : _str(str), _linear(linear), _base_sort(base_sort) {}
	public:
		bool linear() const { return _linear; }
		BaseSort const& base_sort() const& { return _base_sort; }
		static Logic of( ::Exp const& );
	};
	static Logic const QF_LIA, QF_LRA, LIA, LRA, QF_NIA, QF_NRA, NIA, NRA;
	using Fun = Sum<std::string,Val>;
	static std::string const TRUE_F, FALSE_F, AND, OR, NOT, IMP, ITE, ADD, SUB, MUL, EQ, GE, LE, GT, LT, CONS, CAR, CDR, LIST, NTH, MAX;
	static Set<std::string> const FUNS;
	class Local {
		friend Smt;
		std::string _name;
	public:
		explicit Local( std::string_view const& name ) : _name(name) {}
		std::string name() && { return std::move(_name); }
		std::string const& name() const& { return _name; }
	};
	class LocalDecl : Local {
		friend Smt;
		BaseSort _sort;
	public:
		using Local::name;
		explicit LocalDecl( std::string_view const& name, BaseSort const& sort ) : Local(name), _sort(sort) {}
		BaseSort sort() && { return std::move(_sort); }
		BaseSort const& sort() const& { return _sort; }
	};
	class ForAll : public LocalDecl {
	public: using LocalDecl::LocalDecl;
	};
	class Exists : public LocalDecl {
	public: using LocalDecl::LocalDecl;
	};
	class Exp;
	class PreExp;
	static Exp const TRUE, FALSE;
	class Compare;
	class Exp {
		friend Smt;
		Term<Fun> _term;
		Exp( Term<Fun> const& term ) : _term(term) {}
		Exp( char const* str ) : _term(str) {}
		friend std::ostream& operator<<( std::ostream& os, Smt::Exp const& e ) {
			return os << e._term;
		}
	public:
		Exp( Exp const& ) = default;
		Exp( Exp && ) = default;
		template<class T> requires std::same_as<T,bool>// trick to disallow match after cast to bool
		Exp( T b ) : _term( b ? TRUE : FALSE ) {}
		Exp( int i ) : _term(Val(i)) {}
		Exp( long i ) : _term(Val(i)) {}
		Exp( Val v ) : _term(v) {}
		Exp( Local&& x ) : _term(x.name()) {}
		friend Smt::Exp operator&&( Smt::Exp const& x, Smt::Exp const& y );
		friend Smt::Exp operator&&( Smt::Exp const& x, std::function<Smt::Exp()> const& y ) {
			if( x == false ) return x;
			return x && y();
		}
		friend Smt::Exp operator||( Smt::Exp const& x, Smt::Exp const& y );
		friend Smt::Exp operator||( Smt::Exp const& x, std::function<Smt::Exp()> const& y ) {
			if( x == true ) return x;
			return x || y();
		}
		friend Exp operator^=( ForAll&& x, Exp const& body ) {
			return Term<Fun>("forall",Term<Fun>{"",Term<Fun>{std::move(x._name),std::move(x._sort).name()}},body);
		}
		friend Exp operator^=( Exists&& x, Exp const& body ) {
			return Term<Fun>("exists",Term<Fun>{"",Term<Fun>{std::move(x._name),std::move(x._sort).name()}},body);
		}
		operator Term<Fun> const&() const& {
			return _term;
		}
		Exp& operator=( Exp const& other ) & {
			_term = other._term;
			return *this;
		}
		Exp& operator=( Exp&& other ) & {
			_term = std::move(other._term);
			return *this;
		}
		bool operator==( Exp const& other ) const {
			return _term == other._term;
		}
		bool operator!=( Exp const& other ) const {
			return _term != other._term;
		}
		Opt<std::string> is_app() && { return std::move(_term).fun().gets<std::string>(); }
		Opt<std::string const&> is_app() const& { return _term.fun().gets<std::string>(); }
		Opt<Val> is_val() && { return std::move(_term).fun().gets<Val>(); }
		Opt<Val const&> is_val() const & { return _term.fun().gets<Val>(); }
		Opt<bool> is_bool() const & {
			if( auto str = _term.fun().gets<std::string>() ) {
				if( *str == "true" ) return {true};
				if( *str == "false" ) return {false};
			}
			return {};
		}
		bool as_bool() const & {
			return is_bool() | [&]->bool{ throw Error("#exp:expected-bool",exp()); };
		}
		bool operator==( bool b ) const {
			return is_bool() && [b]( auto const& x ){ return x == b; };
		}
		bool operator==( int n ) const {
			return is_val() && [n]( auto const& val ){ return val == n; };
		}
		Val as_val() const& {
			auto opt = is_val();
			assert(opt);
			return *opt;
		}
		Opt<std::tuple<Exp,Exp,Exp>> is_ite() const &;
		Exp operator>>=( Exp const& y ) const;
		PreExp operator>>=( PreExp const& y ) const;
		Exp eq( Exp const& y ) const;
		Exp le( Exp const& y ) const;
		Exp ge( Exp const& y ) const;
		Exp gt( Exp const& y ) const;
		Exp lt( Exp const& y ) const;
		Compare order( Exp const& y ) const {
			if( *this == y ) return { true, false };
			return {ge(y),gt(y)};
		}
		Exp operator!() const;
		Exp operator-() const;
		friend Exp operator+( Exp const& x, Exp const& y );
		Exp& mul_eq( Exp const&, bool linear ) &;
		Exp cons( Exp const& y ) const {
			return Term<Fun>(CONS,*this,y);
		}
		Exp separate( Exp const& y ) const;
		::Exp exp() const;
		static Exp disj( auto i, auto const& end, auto const& f ) {
			std::vector<Term<Fun>> ds;
			for( ; i != end; i++ ) {
				Exp const& fx = f(i);
				if( fx == true ) return true;
				if( fx != false ) ds.push_back(fx._term);
			}
			switch( ds.size() ) {
			case 0: return false;
			case 1: return ds[0];
			}
			return app(OR,std::move(ds));
		}
		static Exp disj( auto const& xs, auto const& f ) {
			return disj( xs.begin(), xs.end(), [&]( auto const& i )->Exp{ return f(*i); } );
		}
		static Exp disj( auto const& xs ) {
			return disj( xs, []( auto const& x ){ return x; } );
		}

		static Exp conj( auto i, auto const& end, auto const& f ) {
			std::vector<Term<Fun>> cs;
			for( ; i != end; i++ ) {
				Exp const& fx = f(i);
				if( fx == false ) return false;
				if( fx != true ) cs.push_back(fx._term);
			}
			switch( cs.size() ) {
			case 0: return true;
			case 1: return cs[0];
			}
			return app(AND,std::move(cs));
		}
		static Exp conj( auto const& xs, auto const& f ) {
			return conj( xs.begin(), xs.end(), [&]( auto const& i )->Exp{ return f(*i); } );
		}
	};
	static Exp car( Exp const& arg );
	static Exp cdr( Exp const& arg );
	struct Compare {
		Exp ge, str;
	};
	class PreExp {
		friend Smt;
		class App;
		class Let;
		using Lazy = std::function<Exp(Smt::Solver&)>;
		class _PreForAll;
		class _PreExists;
		Sum<Exp,Shared<App>,Shared<_PreForAll>,Shared<_PreExists>,Shared<Let>,Lazy> _un;
		explicit PreExp( Sort const& sort, PreExp const& val, std::function<PreExp(Exp const&)> body ) :
			_un(Shared<Let>::make(val,sort,body)) {}
		explicit PreExp( std::string const& fun, std::vector<PreExp>&& args ) :
			_un(Shared<App>::make(fun,std::move(args))) {
		}
		explicit PreExp( ForAll&& x, PreExp const& body ) :
			_un(Shared<_PreForAll>::make(std::move(x),body)) {
		}
		explicit PreExp( Exists&& x, PreExp const& body ) :
			_un(Shared<_PreExists>::make(std::move(x),body)) {
		}
		friend std::ostream& operator<<( std::ostream& os, Smt::PreExp const& e );
	public:
		PreExp( Exp const& e ) : _un(e) {}
	    template<class... Args>
	        requires std::constructible_from<Exp, Args...>
	    PreExp(Args&&... args) : _un(Exp(std::forward<Args>(args)...)) {}
		template<typename T>
			requires std::is_constructible_v<Lazy,T>
		PreExp( T const& lazy ) : _un(std::in_place_type<Lazy>,lazy) {}
		PreExp operator!() const {
			return PreExp(NOT,{*this});
		}
		friend PreExp operator>>=( ForAll&& x, PreExp const& body ) {
			return PreExp(std::move(x),body);
		}
		friend PreExp operator>>=( Exists&& x, PreExp const& body ) {
			return PreExp(std::move(x),body);
		}
		Opt<Exp> is_post() && {
			return std::move(_un).gets<Exp>();
		}
		Opt<Exp const&> is_post() const& {
			return _un.gets<Exp>();
		}
		OptShared<App> is_app() && {
			return std::move(_un).gets<Shared<App>>() >>= []( auto ref )->OptShared<App>{ return ref; };
		}
		Opt<App const&> is_app() const& {
			return _un.gets<Shared<App>>() >>= []( auto ref )->Opt<App const&>{ return {ref.ref()}; };
		}
		OptShared<Let> is_let() && {
			return std::move(_un).gets<Shared<Let>>() >>= []( auto ref )->OptShared<Let>{ return ref; };
		}
		Opt<Let const&> is_let() const& {
			return _un.gets<Shared<Let>>() >>= []( auto ref )->Opt<Let const&>{ return {ref.ref()}; };
		}
		Opt<Lazy> is_lazy() && {
			return {std::move(_un).gets<Lazy>()};
		}
		Opt<Lazy const&> is_lazy() const& {
			return _un.gets<Lazy>();
		}
		OptShared<_PreForAll> is_forall() && {
			return std::move(_un).gets<Shared<_PreForAll>>() >>= []( auto ref )->OptShared<_PreForAll>{ return ref; };
		}
		Opt<_PreForAll const&> is_forall() const& {
			return _un.gets<Shared<_PreForAll>>() >>= []( auto ref )->Opt<_PreForAll const&>{ return {ref.ref()}; };
		}
		::Exp exp() const;
		Exp as_post() && {
			if( auto const& op = is_post() ) return *op;
			throw Error("#smt",exp());
		}
		Exp const& as_post() const& {
			return *ASSERTED(is_post());
		}
		friend PreExp operator&&( PreExp const& x, PreExp const& y );
		friend PreExp operator||( PreExp const& x, PreExp const& y );
		static PreExp disj( auto&& begin, auto&& end, auto&& f ) {
			return [begin=std::move(begin),end=std::move(end),f=std::move(f)]( Solver& solver ){
				auto i = std::move(begin);
				Exp ret = false;
				for( ; i != end; i++ ) {
					ret = ret || solver.expand(f(i));
					if( ret == true ) return ret;
				}
				return ret;
			};
		}
		static PreExp conj( auto&& begin, auto&& end, auto&& f ) {
			return [begin=std::move(begin),end=std::move(end),f=std::move(f)]( Solver& solver ){
				auto i = std::move(begin);
				Exp ret = true;
				for( ; i != end; i++ ) {
					ret = ret && solver.expand(f(i));
					if( ret == false ) return ret;
				}
				return ret;
			};
		}
		PreExp eq( PreExp const& y ) const& {
			return PreExp(EQ,{*this,y});
		}
		PreExp le( PreExp const& y ) const& {
			return PreExp(LE,{*this,y});
		}
		PreExp ge( PreExp const& y ) const& {
			return PreExp(GE,{*this,y});
		}
		PreExp gt( PreExp const& y ) const& {
			return PreExp(GT,{*this,y});
		}
		PreExp lt( PreExp const& y ) const& {
			return PreExp(LT,{*this,y});
		}
		PreExp operator>>=( PreExp const& y ) const& {
			return PreExp(IMP,{*this,y});
		}
		PreExp operator-() const& {
			return PreExp(SUB,{*this});
		}
		friend PreExp operator+( PreExp const& x, PreExp const& y );
		friend PreExp operator-( PreExp const& x, PreExp const& y ) {
			return PreExp(SUB,{x,y});
		}
		friend PreExp operator*( PreExp const& x, PreExp const& y ) {
			return PreExp(MUL,{x,y});
		}
		friend PreExp& operator*=( PreExp& x, PreExp const& y ) {
			return x = x * y;
		}
		PreExp cons( PreExp const& y ) const {
			return PreExp(CONS,{*this,y});
		}
		friend inline bool operator==( Smt::PreExp const& x, Smt::Exp const& y ) {
			if( auto const& o = x._un.gets<Exp>() ) {
				return *o == y;
			}
			return false;
		}
		friend inline bool operator==( Smt::Exp const& x, Smt::PreExp const& y ) {
			if( auto const& o = y._un.gets<Exp>() ) {
				return x == *o;
			}
			return false;
		}
	};
	static PreExp car( PreExp const& arg ) {
		return PreExp{CAR,{arg}};
	}
	static PreExp cdr( PreExp const& arg ) {
		return PreExp{CDR,{arg}};
	}
	static Exp ite( Exp const& i, Exp const& t, Exp const& e );
	static PreExp ite( PreExp const& i, PreExp const& t, PreExp const& e ) {
		if( t.is_post() && [&]( auto const& tp ){
			return e.is_post() && [&]( auto const& ep ){ return tp == ep; };
		} ) return t;
		return PreExp(ITE,{i,t,e});
	}
	static Exp mul( Exp x, Exp const& y, bool linear ) {
		return x.mul_eq(y,linear);
	}
private:
	struct _If2 {
		PreExp const& i;
		PreExp const& t;
		PreExp operator^( PreExp const& e ) const {
			return PreExp(ITE,{i,t,e});
		}
	};
public:
	class If {
		PreExp const& i;
	public:
		If( PreExp const& i ) : i(i) {}
		_If2 operator^( PreExp const& t ) const {
			return {i,t};
		}
	};
	class Let {
		Sort const& sort;
		PreExp const& val;
		Let( Let const& ) = delete;
	public:
		explicit Let( Sort const& sort, PreExp const& val ) : sort(sort), val(val) {}
		PreExp operator^( std::function<PreExp(Exp const&)> body ) const {
			return PreExp(sort,val,body);
		}
	};
	static Algebra<std::string,Smt::PreExp> const ALGEBRA;
	class Reader : public ::Reader {
	public:
		using ::Reader::Reader;
		Exp read_post_exp();
	};
	class Solver {
		friend Smt;
		enum { UNKNOWN, SOLVING, SAT, UNSAT } _status;
		std::unique_ptr<Proc> _proc;
		Reader _reader;
		size_t _var_count;
		Logic _logic;
		bool _use_let;
		Solver( std::unique_ptr<Proc>&& proc, Logic const& logic, bool no_let = false );
		Solver( Solver const& other ) = delete;
		Solver& operator=( Solver const& other ) = delete;
		std::string _make_fresh() &;
	public:
		Solver( Solver&& other ) = default;
		Logic const& logic() const& { return _logic; }
		Exp declare_const( std::string const& name, BaseSort const& sort ) &;
		Exp declare_fresh( BaseSort const& sort ) {
			std::string ret = _make_fresh();
			return declare_const(ret,sort);
		}
		Exp expand( PreExp const& p, bool let = true );
		Exp define_fun(
			std::string const& name,
			std::initializer_list<std::pair<std::string,std::string>> const& params,
			BaseSort const& sort,
			Exp const& body
		) &;
		template<class T>
			requires (!std::is_convertible_v<T,Exp> && std::is_convertible_v<T,PreExp>)
		Exp define_fun(
			std::string const& name,
			std::initializer_list<std::pair<std::string,std::string>> const& params,
			BaseSort const& sort,
			T const& body
		) & {
			return define_fun(name,params,sort,expand(body));
		}
		Exp let( Sort const& sort, Exp const& val ) &;
		Exp let( Exp const& val ) & {
			return let(_logic._base_sort,val);
		}
		Exp let( Sort const& sort, PreExp const& val ) & {
			return let(sort,expand(val));
		}
		Exp let( PreExp const& val ) & {
			return let(_logic._base_sort,expand(val));
		}
		Compare let( Compare const& val ) & {
			return Smt::Compare( let(Smt::BOOL,val.ge),let(Smt::BOOL,val.str));
		}
		Solver& assert_( Exp const& e ) &;
		Solver& assert_( PreExp const& p ) & {
			return assert_(expand(p));
		}
		Solver& push() &;
		Solver& pop() &;
		Solver& check_sat() &;
		Solver& result() &;
		bool is_unknown() const {
			return _status == UNKNOWN;
		}
		bool is_sat() const {
			return _status == SAT;
		}
		bool is_unsat() const {
			return _status == UNSAT;
		}
		Exp get_value( Exp const& e ) &;
		Exp get_value( PreExp const& e ) &;
		static Solver of( ::Exp const& );
	private:
		Exp _get_value( Exp const& e ) &;
		Exp _get_value_base( Exp const& e ) &;
		Exp _get_value( PreExp const& e ) &;
	};
	static Solver z3( Logic const& logic, Opt<OStream> && tee = {}, bool use_let = true ) {
		return Solver( std::make_unique<Proc>("z3",std::vector{"z3","-smt2","-in"},std::move(tee)), logic, use_let );
	}
	static Solver cvc5( Logic const& logic, Opt<OStream> && tee = {}, bool use_let = true ) {
		return Solver( std::make_unique<Proc>("cvc5",std::vector{"cvc5","--incremental","--produce-models"},std::move(tee)), logic, use_let );
	}
	static int test();
};

struct Smt::Sort::_Cons {
	Sort first, second;
};
inline Smt::Sort::Sort( Sort const& x, Sort const& y ) : _un(Shared<_Cons>::make(x,y)) {}
inline OptShared<Smt::Sort::_Cons> Smt::Sort::cons() const & {
	return _un.gets<Shared<_Cons>>() >>= [](auto ref)->OptShared<_Cons>{ return {ref}; };
}

/** Generic template for SMT comparision */
template<typename T>
Smt::Exp smt_eq( T const& x, T const& y ) = delete;
/** Generic template for SMT comparision */
template<typename T>
Smt::Exp smt_ge( T const& x, T const& y ) = delete;
/** Generic template for SMT comparision */
template<typename T>
Smt::Exp smt_gt( T const& x, T const& y ) = delete;
/** Generic template for SMT comparision */
template<typename T>
Smt::Exp smt_co_ge( T const& x, T const& y ) = delete;
/** Generic template for SMT comparision */
template<typename T>
Smt::Exp smt_gt_cond( T const& x, T const& y, T const& s, T const& t ) = delete;
/** Generic template for SMT comparision */
template<typename T>
Smt::Compare smt_order( T const& x, T const& y ) = delete;
/** Generic template for SMT comparison */
template<typename T>
Smt::Compare smt_co_order( T const& x, T const& y ) = delete;

template<>
inline Smt::Exp smt_eq( Smt::Exp const& x, Smt::Exp const& y ) {
	return x.eq(y);
}
template<>
inline Smt::Exp smt_ge( Smt::Exp const& x, Smt::Exp const& y ) {
	return x.ge(y);
}
template<>
inline Smt::Exp smt_gt( Smt::Exp const& x, Smt::Exp const& y ) {
	return x.gt(y);
}
template<>
inline Smt::Exp smt_co_ge( Smt::Exp const& x, Smt::Exp const& y ) {
	return !x.ge(y);
}
template<>
inline Smt::Compare smt_order( Smt::Exp const& x, Smt::Exp const& y ) {
	if( x == y ) return { true, false };
	return {x.ge(y),x.gt(y)};
}
/** Generic template for solver-aware SMT comparision */
template<typename T>
Smt::Exp smt_ge( Smt::Solver& solver, T const& x, T const& y ) {
	return smt_ge(x,y);
}
/** Generic template for solver-aware SMT comparision */
template<typename T>
Smt::Exp smt_co_ge( Smt::Solver& solver, T const& x, T const& y ) {
	return smt_co_ge(x,y);
}
/** Generic template for solver-aware SMT comparision */
template<typename T>
Smt::Compare smt_order( Smt::Solver& solver, T const& x, T const& y ) {
	return smt_order(x,y);
}
/** Generic template for solver-aware SMT comparision */
template<typename T>
Smt::Compare smt_co_order( Smt::Solver& solver, T const& x, T const& y ) {
	return smt_co_order(x,y);
}

struct Smt::PreExp::App {
	std::string fun;
	std::vector<PreExp> args;
};
struct Smt::PreExp::Let {
	PreExp val;
	Sort sort;
	std::function<PreExp(Exp const&)> body;
};
struct Smt::PreExp::_PreForAll {
	ForAll var;
	PreExp body;
};
struct Smt::PreExp::_PreExists {
	Exists var;
	PreExp body;
};

inline Smt::Sort operator,( Smt::Sort const& x, Smt::Sort const& y ) {
	return Smt::Sort(x,y);
}
inline Smt::Exp& operator+=( Smt::Exp& x, Smt::Exp const& y ) {
	return x = x + y;
}
inline Smt::Exp operator,( Smt::Exp const& x, Smt::Exp const& y ) {
	return x.cons(y);
}

inline Smt::PreExp operator&&( Smt::PreExp const& x, Smt::PreExp const& y ) {
	return Smt::PreExp(Smt::AND,{x,y});
}
inline Smt::PreExp operator||( Smt::PreExp const& x, Smt::PreExp const& y ) {
	return Smt::PreExp(Smt::OR,{x,y});
}
inline Smt::PreExp& operator+=( Smt::PreExp& x, Smt::PreExp const& y ) {
	return x = x+y;
}
inline Smt::PreExp operator*( Smt::Exp const& x, Smt::PreExp const& y ) {
	return Smt::PreExp(x) * y;
}
inline Smt::PreExp operator,( Smt::PreExp const& x, Smt::PreExp const& y ) {
	return x.cons(y);
}
inline Smt::PreExp Smt::Exp::operator>>=( Smt::PreExp const& y ) const {
	return PreExp(*this) >>= y;
}

inline std::ostream& operator<<( std::ostream& os, Smt::BaseSort const& x ) {
	return os << x.name();
}
std::ostream& operator<<( std::ostream& os, Smt::Sort const& e );
std::ostream& operator<<( std::ostream& os, Smt::Rat const& r );
std::ostream& operator<<( std::ostream& os, Smt::Val const& v );
std::ostream& operator<<( std::ostream& os, Smt::Fun const& f );
inline std::ostream& operator<<( std::ostream& os, Smt::Compare const& c ) {
	return os << '{' << c.ge << ", " << c.str << '}';
}

inline std::ostream& operator<<( std::ostream& os, Sum<std::string,Smt::Exp> const& sum ){
	if( auto const& o = sum.gets<std::string>() ) {
		return os << *o;
	}
	return os << *sum.gets<Smt::Exp>();
}

#endif
