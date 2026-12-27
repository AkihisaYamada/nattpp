#include<iostream>
#include<cassert>
#include"smt.hpp"
#include"util.hpp"

using namespace std;

Smt::BaseSort const Smt::BOOL = "Bool";
Smt::BaseSort const Smt::INT = "Int";
Smt::BaseSort const Smt::REAL = "Real";

Smt::Logic const Smt::QF_LIA = {"QF_LIA",true,Smt::INT};
Smt::Logic const Smt::QF_LRA = {"QF_LRA",true,Smt::REAL};
Smt::Logic const Smt::LIA = {"LIA",true,Smt::INT};
Smt::Logic const Smt::LRA = {"LRA",true,Smt::REAL};
Smt::Logic const Smt::QF_NIA = {"QF_NIA",false,Smt::INT};
Smt::Logic const Smt::QF_NRA = {"QF_NRA",false,Smt::REAL};
Smt::Logic const Smt::NIA = {"NIA",false,Smt::INT};
Smt::Logic const Smt::NRA = {"NRA",false,Smt::REAL};

std::string const
	Smt::TRUE_F = "true",
	Smt::FALSE_F = "false",
	Smt::AND = "and",
	Smt::OR = "or",
	Smt::IMP = "=>",
	Smt::NOT = "not",
	Smt::ITE = "ite",
	Smt::ADD = "+",
	Smt::SUB = "-",
	Smt::MUL = "*",
	Smt::EQ = "=",
	Smt::GE = ">=",
	Smt::LE = "<=",
	Smt::GT = ">",
	Smt::LT = "<",
	Smt::CONS = "cons",
	Smt::CAR = "car",
	Smt::CDR = "cdr",
	Smt::LIST = "list",
	Smt::NTH = "nth",
	Smt::MAX = "max";

Set<std::string> const Smt::FUNS = {
	TRUE_F, FALSE_F, AND, OR, NOT, IMP, ITE, ADD, MUL, EQ, GE, LE, GT, CONS, CAR, CDR, LIST, NTH
};

Smt::Exp const Smt::TRUE = Exp(Term<Fun>(TRUE_F));
Smt::Exp const Smt::FALSE = Exp(Term<Fun>(FALSE_F));

ostream& operator<<( ostream& os, Smt::Rat const& r ) {
	if( r.denom() == 1 ) {
		return os << r.numen();
	}
	return os << "(/ " << r.numen() << ' ' << r.denom() << ')';
}
ostream& operator<<( ostream& os, Smt::Val const& v ) {
	if( auto const& i = v.is_int() ) {
		return os << *i;
	} else if( auto const& r = v.is_rat() ) {
		return os << *r;
	}
	assert(false);
}
ostream& operator<<( ostream& os, Smt::Sort const& e ) {
	if( auto base = e.base() ) {
		return os << *base;
	}
	if( auto cons = e.cons() ) {
		auto const& [e1,e2] = cons.get();
		return os << "(cons " << e1 << ' ' << e2 << ')';
	}
	assert(false);
}
std::ostream& operator<<( std::ostream& os, Smt::Fun const& f ) {
	if( auto str = f.gets<string>() ) {
		return os << *str;
	}
	if( auto i = f.gets<Smt::Val>() ) {
		return os << *i;
	}
	assert(false);
}

ostream& operator<<( ostream& os, Smt::PreExp const& e ) {
	if( auto post = e.is_post() ) {
		return os << *post;
	}
	if( auto app = e.is_app() ) {
		auto const& [fun,args] = *app;
		if( args.empty() ) {
			return os << fun;
		}
		os << '(' << fun;
		for( auto const& arg : args ) {
			os << ' ' << arg;
		}
		return os << ')';
	}
	if( auto let = e.is_let() ) {
		auto const& [val,sort,body] = *let;
		return os << "(let " << val << ' ' << sort << " ...)";
	}
	if( auto lazy = e.is_lazy() ) {
		return os << "...";
	}
	if( auto forall = e.is_forall() ) {
		return os << "(forall ((" << forall->var.name() << ' ' << forall->var.sort() << ")) " << forall->body << ')';
	}
	assert(false);
}

string to_string( Smt::Val const& val ) {
	if( auto i = val.is_int() ) return to_string(*i);
	if( auto r = val.is_rat() ) {
		return to_string(r->numen())+"/"+to_string(r->denom());
	}
	assert(false);
}
string to_string( Smt::Fun const& fun ) {
	if( auto v = fun.gets<Smt::Val>() ) {
		return to_string(*v);
	}
	if( auto s = fun.gets<string>() ) {
		return *s;
	}
	assert(false);
}

Exp Smt::Exp::exp() const {
	return _term.map( []( Smt::Fun const& fun ){ return to_string(fun); } );
}

Exp Smt::PreExp::exp() const {
	if( auto const& post = is_post() ) return post->exp();
	if( auto const& opt = is_app() ) {
		std::vector<Term<std::string>> args;
		for( auto const& arg : opt->args ) {
			args.emplace_back(arg.exp());
		}
		return app( "'" + opt->fun, std::move(args) );
	}
	if( auto const& opt = is_lazy() ) {
		return "'lazy";
	}
	if( auto const& opt = is_let() ) {
		return "'let";
	}
	assert(false);
}

Smt::Exp operator&&( Smt::Exp const& x, Smt::Exp const& y ) {
	if( x == true || y == false ) return y;
	if( x == false || y == true ) return x;
	std::vector<Term<Smt::Fun>> cs;
	if( x.is_app().contains(Smt::AND) ) {
		for( auto const& c : x._term.args() ) {
			cs.push_back(c);
		}
	} else {
		cs.push_back(x._term);
	}
	if( y.is_app().contains(Smt::AND) ) {
		for( auto const& c : y._term.args() ) {
			cs.push_back(c);
		}
	} else {
		cs.push_back(y._term);
	}
	return app(Smt::AND,std::move(cs));
}

Smt::Exp operator||( Smt::Exp const& x, Smt::Exp const& y ) {
	if( x == true || y == false ) return x;
	if( x == false || y == true ) return y;
	std::vector<Term<Smt::Fun>> ds;
	if( x.is_app().contains(Smt::OR) ) {
		for( auto const& d : x._term.args() ) {
			ds.push_back(d);
		}
	} else {
		ds.push_back(x);
	}
	if( y.is_app().contains(Smt::OR) ) {
		for( auto const& d : y._term.args() ) {
			ds.push_back(d);
		}
	} else {
		ds.push_back(y._term);
	}
	return app(Smt::OR,std::move(ds));
}

Smt::Exp Smt::Exp::operator>>=( Smt::Exp const& y ) const {
	if( *this == false ) return true;
	if( *this == true ) return y;
	if( y == true ) return true;
	if( y == false ) return !*this;
	if( is_app().contains(NOT) ) {
		assert( _term.args().size() == 1 );
		return _term.arg(0) || y;
	}
	if( y.is_app().contains(OR) ) {
		auto yargs = y._term.args();
		yargs.push_back(!*this);
		return app(OR,std::move(yargs));
	}
	return Term<Fun>(IMP,_term,y._term);
}

Smt::Exp Smt::Exp::eq( Exp const& y ) const {
	if( _term.args().empty() ) {
		if( auto xi = is_val() ) {
			if( auto yi = y.is_val() ) {
				return *xi == *yi;
			}
		}
		if( _term == y._term ) {
			return true;
		}
		if( auto iteo = y.is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,eq(t),eq(e));
		}
	} else if( y._term.args().empty() ) {
		if( auto const& iteo = is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,t.eq(y),e.eq(y));
		}
	}
	return Term<Fun>(EQ,_term,y._term);
}

Smt::Exp Smt::Exp::ge( Exp const& y ) const {
	if( _term.args().empty() ) {
		if( auto xi = is_val() ) {
			if( auto yi = y.is_val() ) {
				return *xi >= *yi;
			}
		}
		if( _term == y._term ) {
			return true;
		}
		if( auto iteo = y.is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,ge(t),ge(e));
		}
	} else if( y._term.args().empty() ) {
		if( auto const& iteo = is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,t.ge(y),e.ge(y));
		}
	}
	return Term<Fun>(GE,_term,y._term);
}

Smt::Exp Smt::Exp::le( Exp const& y ) const {
	if( _term.args().empty() ) {
		if( auto xi = is_val() ) {
			if( auto yi = y.is_val() ) {
				return *xi <= *yi;
			}
		}
		if( _term == y._term ) {
			return true;
		}
		if( auto iteo = y.is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,le(t),le(e));
		}
	} else if( y._term.args().empty() ) {
		if( auto const& iteo = is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,t.le(y),e.le(y));
		}
	}
	return Term<Fun>(LE,_term,y._term);
}

Smt::Exp Smt::Exp::gt( Exp const& y ) const {
	if( _term.args().empty() ) {
		if( auto xi = is_val() ) {
			if( auto yi = y.is_val() ) {
				return *xi > *yi;
			}
		}
		if( _term == y._term ) {
			return false;
		}
		if( auto iteo = y.is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,gt(t),gt(e));
		}
	} else if( y._term.args().empty() ) {
		if( auto const& iteo = is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,t.gt(y),e.gt(y));
		}
	}
	return Term<Fun>(GT,_term,y._term);
}

Smt::Exp Smt::Exp::lt( Exp const& y ) const {
	if( _term.args().empty() ) {
		if( auto xi = is_val() ) {
			if( auto yi = y.is_val() ) {
				return *xi < *yi;
			}
		}
		if( _term == y._term ) {
			return false;
		}
		if( auto iteo = y.is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,lt(t),lt(e));
		}
	} else if( y._term.args().empty() ) {
		if( auto const& iteo = is_ite() ) {
			auto const& [i,t,e] = *iteo;
			return ite(i,t.lt(y),e.lt(y));
		}
	}
	return Term<Fun>(LT,_term,y._term);
}

Smt::Exp Smt::ite( Exp const& i, Exp const& t, Exp const& e ) {
	if( i == TRUE ) {
		return t;
	}
	if( i == FALSE ) {
		return e;
	}
	if( t == true ) {
		return i || e;
	}
	if( t == false ) {
		return !i && e;
	}
	if( e == true ) {
		return i >>= t;
	}
	if( e == false ) {
		return i && t;
	}
	if( auto tv = t.is_val() ) {
		if( t == e ) return t;
	}
	if( auto ev = e.is_val() ) {
		if( auto to = t.is_ite() ) {
			auto const& [ti,tt,te] = *to;
			if( te == *ev ) {
				return Term<Fun>(ITE,i&&ti,tt,te);
			}
		}
	}
	return Term<Fun>(ITE,i,t,e);
}
Opt<std::tuple<Smt::Exp,Smt::Exp,Smt::Exp>> Smt::Exp::is_ite() const & {
	if( is_app().contains(ITE) && this->_term.args().size() == 3 ) {
		return {{this->_term.args()[0],this->_term.args()[1],this->_term.args()[2]}};
	}
	return {};
}

Smt::PreExp operator+( Smt::PreExp const& x, Smt::PreExp const& y ) {
	auto yapp = y.is_app();
	auto yp = y.is_post();
	if( auto xp = x._un.gets<Smt::Exp>() ) {
		if( *xp == 0 ) {
			return y;
		}
		if( yp ) {
			return *xp + *yp;
		}
	} else if( auto xapp = x._un.gets<Shared<Smt::PreExp::App>>() ) {
		if( xapp->ref().fun == Smt::ADD ) {
			auto args = xapp->ref().args;
			if( yapp && yapp->fun == Smt::ADD ) {
				for( auto const& yarg : yapp->args ) {
					args.emplace_back(yarg);
				}
			} else if( yp && *yp == 0 ) {
			} else {
				args.emplace_back(y);
			}
			return Smt::PreExp(Smt::ADD,std::move(args));
		}
	}
	auto args = std::vector<Smt::PreExp>{x};
	if( yapp && yapp->fun == Smt::ADD ) {
		for( auto const& yarg : yapp->args ) {
			args.emplace_back(yarg);
		}
	} else if( yp && *yp == 0 ) {
	} else {
		args.emplace_back(y);
	}
	return Smt::PreExp(Smt::ADD,std::move(args));
}

Smt::BaseSort Smt::BaseSort::of( ::Exp const& exp ) {
	if( exp == "Int" ) {
		return Smt::INT;
	}
	if( exp == "Bool" ) {
		return Smt::BOOL;
	}
	if( exp == "Real" ) {
		return Smt::REAL;
	}
	throw Error("#unknown-base-sort",exp);
}

Algebra<string,Smt::PreExp> const Smt::ALGEBRA = []( string const& fun, vector<Smt::PreExp>&& args ){
	return Smt::PreExp(fun,std::move(args));
};

Smt::Solver::Solver( unique_ptr<Proc>&& proc, Logic const& logic, bool use_let ) :
	_status(UNKNOWN), _proc(std::move(proc)), _reader(_proc->from), _var_count(0), _logic(logic), _use_let(use_let)
{
	_proc->to << "(set-logic " << logic._str << ')' << endl;
}

Smt::Solver& Smt::Solver::assert_( Exp const& e ) & {
	if( _status != UNSAT ) {
		_proc->to << "(assert " << e << ')' << endl;
		_status = UNKNOWN;
	}
	return *this;
}

Smt::Solver& Smt::Solver::push() & {
	_proc->to << "(push)" << endl;
	_status = UNKNOWN;
	return *this;
}

Smt::Solver& Smt::Solver::pop() & {
	_proc->to << "(pop)" << endl;
	_status = UNKNOWN;
	return *this;
}

Smt::Solver& Smt::Solver::check_sat() & {
	if( _status == UNKNOWN ) {
		_proc->to << "(check-sat)" << endl;
		_status = SOLVING;
	}
	return *this;
}
Smt::Solver& Smt::Solver::result() & {
	assert( _status == SOLVING );
	auto ans = _reader.reads_exp();
	if( !ans ) {
		throw Error("#smt:no-response");
	}
	if( *ans == "sat" ) {
		_status = SAT;
		return *this;
	}
	if( *ans == "unsat" ) {
		_status = UNSAT;
		return *this;
	}
	throw Error{"#smt:invalid-response",*ans};
}

Smt::Exp Smt::Solver::declare_const( string const& name, BaseSort const& sort ) & {
	_proc->to << "(declare-const " << name << ' ' << sort._name << ')' << endl;
	return Term<Fun>(Fun(in_place_type<string>,name));
}

Smt::Exp Smt::Solver::define_fun(
	std::string const& name,
	std::initializer_list<std::pair<std::string,std::string>> const& params,
	BaseSort const& sort,
	Exp const& body
) & {
	_proc->to << "(define-fun " << name << " (";
	for( auto [var,psort] : params ) {
		_proc->to << '(' << var << ' ' << psort << ") ";
	}
	_proc->to << ") " << sort._name << ' ' << body << ')' << endl;
	return Term<Fun>(Fun(in_place_type<string>,name));
}

Smt::Exp Smt::Reader::read_post_exp() {
	if( auto sym = reads_sym() ) {
		if( auto num = is_nat(*sym) ) {
			return Smt::Exp((long)*num);
		}
		return Smt::Exp(*sym);
	}
	if( opens() ) {
		auto fun = read_sym();
		vector<Term<Fun>> args;
		while( !closes() ) {
			args.push_back(read_post_exp());
		}
		// process minus
		if( fun == "-" && args.size() == 1 ) {
			if( auto const& v = args[0].is_unapplied() & [&]( auto const& sym ){
				return sym.template gets<Smt::Val>();
			} ) {
				return -*v;
			}
		} else if( fun == "/" && args.size() == 2 ) {// process rational values
			if( auto const& n = args[0].is_unapplied() & [&]( auto const& sym ){
				return sym.template gets<Smt::Val>() & [&]( auto const& val ){
					return val.is_int();
				};
			} )
			if( auto const& d = args[1].is_unapplied() & [&]( auto const& sym ){
				return sym.template gets<Smt::Val>() & [&]( auto const& val ){
					return val.is_int();
				};
			} ) {
				return Val(Rat(*n,*d));
			}
		}
		return Term<Fun>(in_place,std::move(fun),std::move(args));
	}
	throw Error("#smt:read");
}
Smt::Exp Smt::Solver::get_value( Exp const& e ) & {
	if( _status != SAT ) {
		throw Error("#smt:get_value","\"status is not SAT\"");
	}
	return _get_value(e);
}
Smt::Exp Smt::Solver::get_value( PreExp const& e ) & {
	if( _status != SAT ) {
		throw Error("#smt:get_value","\"status is not SAT\"");
	}
	return _get_value(e);
}
Smt::Exp Smt::Solver::_get_value( Exp const& e ) & {
	if( e.is_app().contains(CONS) ) {
		auto vargs = std::vector<Term<Fun>>();
		for( auto const& arg : e._term.args() ) {
			vargs.emplace_back(_get_value(arg));
		}
		return app(CONS,std::move(vargs));
	}
	return _get_value_base(e);
}
Smt::Exp Smt::Solver::_get_value( PreExp const& e ) & {
	if( auto const& post = e.is_post() ) {
		return _get_value(*post);
	}
	if( auto const& app = e.is_app() ) {
		auto const& [fun,args] = *app;
		if( fun == MUL ) {
			Val ret = 1;
			for( auto const& arg : args ) {
				auto varg = _get_value(arg);
				ret *= varg.is_val() | [&]{ throw Error("#smt:get_value","\"bad value\""); };
			}
			return ret;
		}
	}
	throw Error("#smt:bad-get_value");
}
Smt::Exp Smt::Solver::_get_value_base( Exp const& e ) & {
	_proc->to << "(get-value (" << e << "))" << endl;
	_reader.open();
	_reader.open();
	auto re = _reader.read_post_exp();
	if( re != e ) {
		cerr << re << endl; assert(false);
	}
	Exp ret = _reader.read_post_exp();
	_reader.close();
	_reader.close();
	return ret;
}

std::string Smt::Solver::_make_fresh() & {
	return string("_") + to_string(_var_count++);
}

Smt::Exp Smt::car( Exp const& arg ) {
	if( arg.is_app().contains(CONS) ) {
		auto& args = arg._term.args();
		if( args.size() == 2 ) return args[0];
	}
	throw Error{"#car-on",arg.exp()};
}
Smt::Exp Smt::cdr( Exp const& arg ) {
	if( arg.is_app().contains(CONS) ) {
		auto& args = arg._term.args();
		if( args.size() == 2 ) return args[1];
	}
	throw Error{"#cdr-on",arg.exp()};
}
Smt::Exp Smt::Exp::operator!() const {
	if( *this == TRUE ) {
		return FALSE;
	}
	if( *this == FALSE ) {
		return TRUE;
	}
	if( is_app().contains(NOT) ) {
		if( _term.args().size() != 1 ) throw Error("#smt:bad-not");
		return _term.arg(0);
	}
	return Term<Fun>(NOT,*this);
}
Smt::Exp operator+( Smt::Exp const& x, Smt::Exp const& y ) {
	if( auto num = x.is_val() ) {
		if( *num == 0 ) {
			return y;
		}
		if( auto num2 = y.is_val() ) {
			return *num + *num2;
		}
	} else if( auto num2 = y.is_val() ) {
		if( *num2 == 0 ) {
			return x;
		}
	}
	return Term<Smt::Fun>(Smt::ADD,x,y);
}
Smt::Exp& Smt::Exp::mul_eq( Smt::Exp const& y, bool linear ) & {
	if( auto num = is_val() ) {
		if( *num == 0 ) {
			return *this;
		}
		if ( *num == 1 ) {
			return *this = y;
		}
		if( auto num2 = y.is_val() ) {
			return *this = *num * *num2;
		}
	} else if( auto num2 = y.is_val() ) {
		if( *num2 == 0 ) {
			return *this = 0;
		}
		if( *num2 == 1 ) {
			return *this;
		}
	}
	if( linear ) {
		if( auto const& ite = is_ite() ) {
			auto const& [i,t,e] = *ite;
			_term = Term<Fun>(ITE,i,Smt::mul(t,y,true),Smt::mul(e,y,true));
			return *this;
		}
		if( auto const& ite = y.is_ite() ) {
			auto const& [i,t,e] = *ite;
			_term = Term<Fun>(ITE,i,Smt::mul(*this,t,true),Smt::mul(*this,e,true));
			return *this;
		}
	}
	return *this = Term<Fun>(MUL,*this,y);
}

Smt::Exp Smt::Solver::expand( PreExp const& p, bool temp ) {
	if( auto post = p.is_post() ) {
		return *post;
	}
	if( auto o = p.is_app() ) {
		auto const& [fun,args] = *o;
		auto eargs = vector<Term<Fun>>();
		if( fun == AND ) {
			Exp ret = true;
			for( auto const& arg : args ) {
				ret = ret && expand(arg,temp);
				if( ret == false ) break;
			}
			return ret;
		}
		if( fun == OR ) {
			Exp ret = false;
			for( auto const& arg : args ) {
				ret = ret || expand(arg,temp);
				if( ret == true ) break;
			}
			return ret;
		}
		if( fun == NOT ) {
			assert( args.size() == 1 );
			return !expand(args[0],temp);
		}
		if( fun == IMP ) {
			assert( args.size() == 2 );
			auto const& x = expand(args[0],temp);
			if( x == false ) return true;
			auto const& y = expand(args[1],temp);
			return x >>= y;
		}
		if( fun == ITE ) {
			assert( args.size() == 3 );
			auto const& i = expand(args[0],temp);
			if( i == TRUE ) {
				return expand(args[1],temp);
			}
			if( i == FALSE ) {
				return expand(args[2],temp);
			}
			return ite(i,expand(args[1],temp),expand(args[2],temp));
		}
		if( fun == EQ ) {
			assert( args.size() == 2 );
			return expand(args[0],temp).eq(expand(args[1],temp));
		}
		if( fun == GE ) {
			assert( args.size() == 2 );
			return expand(args[0],temp).ge(expand(args[1],temp));
		}
		if( fun == LE ) {
			assert( args.size() == 2 );
			return expand(args[0],temp).le(expand(args[1],temp));
		}
		if( fun == GT ) {
			assert( args.size() == 2 );
			return expand(args[0],temp).gt(expand(args[1],temp));
		}
		if( fun == ADD ) {
			for( auto const& arg : args ) {
				auto const& earg = expand(arg,temp);
				if( auto const& oi = earg.is_val() ) {
					if( *oi == 0 ) {
						continue;
					}
				} else if( earg.is_app().contains(ADD) ) {
					for( auto& eaarg : earg._term.args() ) {
						eargs.push_back(eaarg);
					}
					continue;
				}
				eargs.push_back(earg);
			}
			switch( eargs.size() ) {
				case 0: return 0;
				case 1: return eargs[0];
			}
		} else if( fun == MUL ) {
			assert( args.size() == 2 );
			auto const& earg1 = expand(args[0],temp);
			if( auto num1 = earg1.is_val() ) {
				if( *num1 == 0 ) return 0;
				if( *num1 == 1 ) return expand(args[1],temp);
			}
			auto const& earg2 = expand(args[1],temp);
			if( auto num2 = earg2.is_val() ) {
				if( *num2 == 0 ) return 0;
				if( *num2 == 1 ) return earg1;
			}
			if( logic().linear() ) {
				if( earg1.is_app().contains(ITE) ) {
					auto const& eargs1 = earg1._term.args();
					assert( eargs1.size() == 3 );
					auto v = temp ? let(logic().base_sort(),earg2) : earg2;//TODO
					return ite( eargs1[0], Smt::mul(eargs1[1],v,true), Smt::mul(eargs1[2],v,true) );
				}
				if( earg2.is_app().contains(ITE) ) {
					auto const& eargs2 = earg2._term.args();
					assert( eargs2.size() == 3 );
					auto v = temp ? let(logic().base_sort(),earg1) : earg1;//TODO
					return ite( eargs2[0], Smt::mul(v,eargs2[1],true), Smt::mul(v,eargs2[2],true) );
				}
			}
			return Term<Fun>(MUL,earg1,earg2);
		} else if( fun == CAR ) {
			assert( args.size() == 1 );
			return car(expand(args[0],temp));
		} else if( fun == CDR ) {
			assert( args.size() == 1 );
			return cdr(expand(args[0],temp));
		} else {
			for( auto const& arg : args ) {
				eargs.push_back(expand(arg,temp));
			}
		}
		return app(fun,std::move(eargs));
	}
	if( auto tp = p.is_let() ) {
		auto const& [val,sort,body] = *tp;
		return expand(body(let(sort,expand(val,temp))));
	}
	if( auto lazy = p.is_lazy() ) {
		return expand((*lazy)(*this),temp);
	}
	if( auto o = p.is_forall() ) {
		auto const& [var,body] = *o;
		return ForAll(var) ^= expand(body,false);
	}
	assert(false);
};
Smt::Exp Smt::Solver::let( Sort const& sort, Exp const& val ) & {
	if( !_use_let || val.is_val() ) {
		return val;
	}
	auto vfun = *val.is_app();
	auto const& vargs = val._term.args();
	if( _logic._linear ) {
		if( vfun == MUL ) {
			return val;
		}
		if( vfun == ITE ) {
			auto i = let(BOOL,vargs[0]);
			auto t = let(sort,vargs[1]);
			auto e = let(sort,vargs[2]);
			return Smt::ite(i,t,e);
		}
	}
	if( auto const& base = sort.base() ) {
		if( !vargs.empty() ) {
			auto var = _make_fresh();
			return define_fun(var,{},*base,val);
		}
		return val;
	}
	if( auto const& cons = sort.cons() ) {
		auto const& [sort1,sort2] = cons.get();
		assert( vfun == CONS );
		auto const& v1 = let(sort1,vargs[0]);
		auto const& v2 = let(sort2,vargs[1]);
		return (v1,v2);
	}
	assert(false);
};

Smt::Logic Smt::Logic::of( ::Exp const& x ) {
	if( auto c = x.is_unapplied() ) {
		if( *c == "QF_LIA" ) return QF_LIA;
		if( *c == "QF_LRA" ) return QF_LRA;
		if( *c == "LIA" ) return LIA;
		if( *c == "LRA" ) return LRA;
		if( *c == "QF_NIA" ) return QF_NIA;
		if( *c == "QF_NRA" ) return QF_NRA;
		if( *c == "NIA" ) return NIA;
		if( *c == "NRA" ) return NRA;
	}
	throw Error("#unknown-logic",x);
}
Smt::Sort Smt::Sort::of( ::Exp const& x ) {
	auto const& f = x.fun();
	auto const& n = x.args().size();
	if( n == 0 ) {
		if( f == "Bool" ) return BOOL;
		if( f == "Int" ) return INT;
		if( f == "Real" ) return REAL;
	} else if( f == "tuple" ) {
		size_t i = n - 1;
		Sort ret = of(x.arg(i));
		while( i > 0 ) {
			i--;
			ret = Sort(ret,of(x.arg(i)));
		}
	}
	throw Error("#malformed-sort",x);
}

Smt::Solver Smt::Solver::of( ::Exp const& x ) {
	auto proc = x.proc();
	Opt<OStream> tee;
	Opt<bool> let;
	::Exp::KeyValProc proc_tee_key = [&]( auto key, auto val ){
		if( key == "tee" ) {
			tee.emplace(OStream::of(val));
			return true;
		}
		return false;
	};
	::Exp::KeyValProc proc_let_key = ::Exp::OnKey("let") / [&]( auto const& val ){
		if( let ) throw Error("#duplicate","let");
		let = {val.as_bool()};
	};
	if( x.fun() == "z3" ) {
		auto logic = Logic::of(proc.get_arg());
		proc, proc_tee_key || proc_let_key;
		return z3(logic,std::move(tee),let.value_or(true));
	}
	if( x.fun() == "cvc5" ) {
		auto logic = Logic::of(proc.get_arg());
		proc, proc_tee_key || proc_let_key;
		return cvc5(logic,std::move(tee),let.value_or(true));
	}
	throw Error("#malformed-smt-solver",x);
}

int Smt::test() try {
	cout << "this is Smt::test()." << endl;
	cout << 1 + Exp("x") << endl;
	cout << !!(Exp(0) + [](auto&){ return Exp("x"); }) << endl;
	cout << ite(Exp("p"), 3 * Exp("x") * Exp("y"), Exp(0)) << endl;
	cout << (!Exp("x").ge("y") && Exp("y").ge(3)) << endl;
	auto z3 = Smt::Solver::of({"z3","QF_LIA",":tee","cout"});
	auto x = z3.declare_const("x","Int");
	auto y = z3.define_fun("y",{},Smt::INT,5);
	z3.assert_(x.gt(y+4));
	bool sat = z3.check_sat().result().is_sat();
	assert(sat);
	auto xv = z3.get_value(x);
	cout << x << " := " << xv << endl;
	auto yv = z3.get_value(y);
	cout << y << " := " << yv << endl;
	assert( xv.as_val() > yv.as_val() + 4);

	cout << z3.expand( FALSE && [](auto&){ return Exp("BUG"); } ) << endl;

	cout << z3.expand( TRUE || [](auto&){ return Exp("BUG"); } ) << endl;

	cout << z3.expand( If( TRUE ) ^ [](auto&){ return Exp("ok"); } ^ [](auto&){ return Exp("BUG"); } ) << endl;

	cout << z3.expand( If( FALSE ) ^ [](auto&){ return Exp("BUG"); } ^ [](auto&){ return Exp("ok"); } ) << endl;

	cout << z3.expand( If( Exp("cond") ) ^ [](auto&){ return Exp("then"); } ^ [](auto&){ return Exp("else"); } ) << endl;

	z3.assert_(
		Let(INT, x + y) ^ []( Exp const& x5 ){ return (x5 + x5).ge(20); }
	);
	sat = z3.check_sat().result().is_sat();
	assert(sat);

	auto car_xy = car((x,Exp("y")));
	cout << car_xy << endl;
	cout << z3.expand(car_xy) << endl;

	auto cons_let = Let((BOOL,INT), (TRUE,x)) ^ []( PreExp const& pair ) { return cdr(pair); };
	cout << cons_let << endl;
	cout << z3.expand(cons_let) << endl;

	auto xy = PreExp(x) * ite(y,0,1);
	cout << xy << "  -->  " << z3.expand(xy) << endl;

	cout << (ForAll("x",INT) ^= Exp(Local("x")).ge(0) || Exp(0).ge(Local("x"))) << endl;

	cout << "--- Smt::test done ---" << endl;
	return 0;
} catch( ::Error const& e ) {
	cerr << e << endl;
	return -1;
}
