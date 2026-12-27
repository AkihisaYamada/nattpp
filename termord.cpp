#include<sstream>
#include "template.hpp"
#include "poly.hpp"
#include "reach.hpp"
#include "tpalgebra.hpp"
#include "termord.hpp"// Should be included after template specializations occur!

using namespace std;

std::string escape( std::string const& str ) {
	static constexpr char const h[] = "0123456789ABCDEF";
	auto ss = std::ostringstream();
	for( unsigned char c : str ) {
		if( isalnum(c) ) {
			ss << c;
			continue;
		}
		switch(c) {
		case '+': case '-': case '*': case '/': case '@': case '$': case '^': case '&': case '_': case '=': case '<': case '>': case '~': case '.': case '!': case '?':
			ss << c;
			continue;
		}
		ss << '%' << h[c>>4] << h[c&15];
	}
	return ss.str();
}

PathOrder::PathOrder(
	std::unique_ptr<TermOrder>&& weight,
	StatusFun&& status,
	int log
) : _weight(
		[&]{// ugly but C++ 
			if( log & INIT ) cerr << "; initializing path order" << endl;
			return std::move(weight);
		}()
	),
	_log(log),
	_mono(_weight->solver().declare_const("MONO",Smt::BOOL)),
	_status(std::move(status))
{
	if( log & INIT ) cerr << "; monotonicity flag: " << _mono << endl;
}
void PathOrder::extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) {
	if( _info.gets(f) ) return;
	auto& sol = solver();
	auto const& sort = sol.logic().base_sort();
	if( _log & INIT ) cerr << "; fun " << f << ' ' << rank.print_content() << endl;
	_weight->extend_sig(f,rank,heuristic);
	std::string fesc = escape(f);
	auto prec = sol.declare_const("p_"+fesc,sol.logic().base_sort());//sol.declare_fresh(sort);
	sol.assert_( prec.ge(0) );
	if( _log & INIT ) cerr << "; prec " << f << ": " << prec << endl;
	uint16_t arity = rank.arity;
	Status status = _status(f,rank);
	if( auto map_opt = status.mapped() ) {
		uint16_t post_arity = map_opt->post_arity;
		if( post_arity == 0 ) {// empty status
			_info.emplace(f,_SymInfo{
				.arity = arity,
				.status = status,
				.prec = prec,
				.collapse = false,
				.empty = true,
				.map = []( uint16_t i, uint16_t j ){ return false; },
				.mapped = []( uint16_t i ){ return false; },
				.occupied = []( uint16_t i ){ return false; },
				.used = [&]( uint16_t i ){ return _weight->arg_used(f,i); },
			});
		} else {
			std::vector<Smt::Exp> used_tbl;
			Smt::Exp collapse =
				map_opt->collapse == Collapse::AUTO ? sol.declare_const("c_"+fesc,Smt::BOOL) :
				map_opt->collapse == Collapse::FORCE ? true :
				false;
			auto col_imp_triv = collapse >>= _weight->fun_triv(f);
			if( _log & INIT ) cerr << "; collapse[" << f << "] => trivial weight: " << col_imp_triv << endl;
			sol.assert_(col_imp_triv);
			std::vector<Smt::Exp> mapped_tbl;
			std::vector<std::vector<Smt::Exp>> map_tbl;
			for( uint16_t i = 0; i < arity; i++ ) {
				auto& mapi = map_tbl.emplace_back();
				for( uint16_t k = 0; k < post_arity; k++ ) {// k-th place after mapping
					auto const& ik = mapi.emplace_back(
						sol.declare_const("m_"+fesc+"_"+to_string(i)+"_"+to_string(k),Smt::BOOL)
					);
					for( uint16_t j = 0; j < i; j++ ) {// k-th place cannot be shared
						sol.assert_( !map_tbl[i][k] || !map_tbl[j][k] );
					}
				}
				if( _log & INIT ) cerr << ";  map[" << f << ',' << i << "] = {" << print_list(mapi) << '}' << std::endl;
				// mapped[i] means i-th argument survives mapping
				auto const& mappedi = mapped_tbl.emplace_back(
					sol.define_fun( "s_"+fesc+"_"+to_string(i), {}, Smt::BOOL, Smt::Exp::disj(mapi))
				);
				if( _log & INIT ) cerr << "; monotonicity => mapped[" << f << ',' << i << "]" << endl;
				sol.assert_( _mono >>= mappedi );
				auto map_imp_infl = mappedi >>= _weight->arg_infl(f,i);
				if( _log & INIT ) cerr << "; mapped[" << f << ',' << i << "] => weight weak simple: " << map_imp_infl << endl;
				sol.assert_( map_imp_infl );
				used_tbl.emplace_back(_weight->arg_used(f,i));
				auto col_imp_used_imp_mapped = collapse >>= _weight->arg_used(f,i) >>= mappedi;
				if( _log & INIT ) cerr << "; collapse[" << f << "] => weight used => mapped: " << col_imp_used_imp_mapped << endl;
				sol.assert_( col_imp_used_imp_mapped ); 
			}
			if( _log & INIT ) cerr << "; require argument mapping to be contiguous" << endl;
			std::vector<Smt::Exp> occupied;
			auto add_occupied = [&]( uint16_t k )->Smt::Exp const&{
				return occupied.emplace_back(
					sol.define_fun("o_"+fesc+"_"+to_string(k),{},
						Smt::BOOL,Smt::Exp::disj(0u,rank.arity,[&]( unsigned int const& i )->Smt::Exp{ return map_tbl[i][k]; })
					)
				);
			};
			add_occupied(0);
			for( uint16_t k = 1; k < post_arity; k++ ) {
				auto& next = add_occupied(k);
				sol.assert_(next >>= occupied[k-1]);
			}
			auto collapse_imp_ex1 =
				collapse >>= occupied[0] && (post_arity > 1 ? !occupied[1] : Smt::Exp(true) );
			if( _log & INIT ) {
				cerr << "; post-position occupancy: {" << print_list(occupied) << "}" << endl;
				cerr << "; collapse => exactly one post argument is occupied: " << collapse_imp_ex1 << endl;
			}
			sol.assert_(collapse_imp_ex1);
			_info.emplace(f,_SymInfo{
				.arity = arity,
				.status = status,
				.prec = prec,
				.collapse = collapse,
				.empty = !occupied[0],
				.map = [map_tbl=std::move(map_tbl),arity,post_arity]( uint16_t i, uint16_t j )->Smt::Exp{
					if( i < arity && j < post_arity ) return map_tbl[i][j];
					return false;
				},
				.mapped = [mapped_tbl=std::move(mapped_tbl),arity]( uint16_t i )->Smt::Exp{
					if( i < arity ) return mapped_tbl[i];
					return false;
				},
				.occupied = [occupied=std::move(occupied),post_arity]( uint16_t i )->Smt::Exp{
					if( i < post_arity ) return occupied[i];
					return false;
				},
				.used = [used_tbl=std::move(used_tbl)]( uint16_t i ){ return used_tbl[i]; }
			});
		}
	} else {// straight status
		if( _log & INIT ) cerr << "; straight status requires inflationarity on all arguments" << endl;
		sol.assert_( Smt::Exp::conj( 0, arity, [&]( uint16_t i ){ return _weight->arg_infl(f,i); } ) );
		_info.emplace(f,_SymInfo{
			.arity = arity,
			.status = status,
			.prec = prec,
			.collapse = false,
			.empty = arity == 0,
			.map = []( uint16_t i, uint16_t j ){ return i == j; },
			.mapped = []( uint16_t i ){ return true; },
			.occupied = [arity]( uint16_t i ){ return i < arity; },
			.used = []( uint16_t i ){ return true; }
		});
	}
}

Smt::Compare PathOrder::_compare_sub( _TermComp const& comp_sub, _TermComp const& w_comp, _SymComp const& p_comp, Exp const& l, Exp const& r ) {
	auto [w_ge,w_str] = w_comp(l,r);
	if( w_ge == false ) {
		return {false,false};
	}
	auto const& [lf,largs] = l.ref();
	auto const& linfo = _info.gets(lf);
	if( !linfo ) {// x >=? t
		auto const& [rf,rargs] = r.ref();
		auto const& rinfo = _info.gets(rf);
		if( !rinfo ) {// x >=? y
			return { l == r, false };// variables must be identical, gl cannot be ensured
		}
		// x >=? g(t...)
		Smt::Exp ge_all_arg = true, str_all_arg = true;
		for( uint16_t j = 0; j < rinfo->arity; j++ ) {
			auto const& [j_ge,j_str] = comp_sub(l,rargs[j]);
			ge_all_arg = ge_all_arg && (rinfo->mapped(j) >>= j_ge);
			str_all_arg = str_all_arg && (rinfo->mapped(j) >>= j_str);
		}
		auto ge = w_ge && (
			rinfo->collapse && ge_all_arg ||// g is collapsed
			Smt::Exp(0).eq(rinfo->prec) && rinfo->empty// g is least and no t_j survives
		);
		if( ge == false ) return {false,false};
		return { ge, w_str || rinfo->collapse && str_all_arg };
	}
	// f(s...) >=? t
	auto const& [rf,rargs] = r.ref();
	auto& sol = solver();
	Smt::Exp some_arg_ge = false;
	Smt::Exp some_arg_str = false;
	for( uint16_t i = 0; i < largs.size(); i++ ) {
		auto const& i_mapped = linfo->mapped(i);
//			if( i_mapped == false ) break;
		auto const& [i_ge,i_str] = comp_sub(largs[i],r);
		some_arg_ge = some_arg_ge || i_mapped && i_ge;// s_i survives and s_i ≥ t
		some_arg_str = some_arg_str || i_mapped && i_str;
	}
	auto const& rinfo = _info.gets(rf);
	if( !rinfo ) {// f(s..) >=? y
		w_str = sol.let(Smt::BOOL,w_str);
		return { w_str || some_arg_ge,
			w_str || (linfo->collapse >>= some_arg_str)// if f is collapsed, s = y is weak
		};
	}
	// f(s...) >=? g(t...)
	Smt::Exp ge_all_arg = true;
	Smt::Exp str_all_arg = true;
	for( uint16_t j = 0; j < rargs.size(); j++ ) {
		auto const& j_mapped = rinfo->mapped(j);
//				if( j_mapped == false ) break;
		auto const& [ge_j,str_j] = comp_sub(l,rargs[j]);
		ge_all_arg = ge_all_arg && (j_mapped >>= ge_j);
		str_all_arg = str_all_arg && (j_mapped >>= str_j); // if t_j survives, then s > t_j is prerequisite
	}
//	if( ge_all_arg == false ) return { false, false };
	auto const& [p_ge,p_str] = p_comp(*linfo,*rinfo);
	auto const& [args_ge,args_str] = mapped_lex_order(
		sol, [&]( auto const& x, auto const& y ){ return comp_sub(x,y); },
		linfo->occupied, rinfo->occupied, linfo->map, rinfo->map, largs, rargs
	);
	if( _log & DEBUG ) {
		cerr << "; path-order: arguments (" << lf;
		for( auto const& a : largs ) cerr << ' ' << a;
		cerr << ") >=? (" << rf;
		for( auto const& a : rargs ) cerr << ' ' << a;
		cerr << ") = {" << args_ge << ", " << args_str << '}' << endl;
	}
	some_arg_ge = sol.let(Smt::BOOL,some_arg_ge);
	str_all_arg = sol.let(Smt::BOOL,str_all_arg);
	auto const& ge = sol.let( Smt::BOOL,
		w_ge && (
			w_str ||
			some_arg_ge ||
			ge_all_arg && (
				rinfo->collapse ||// s ≥ t_j is enough if g is collapsed
				str_all_arg &&// s > t_j is required if g survives
				// compare precedence if f and g survive
				!linfo->collapse && !rinfo->collapse && p_ge && (p_str || args_ge)
			)
		)
	);
	if( ge == false ) return {false,false};
	auto const& str =
		w_str ||// w(s) > w(t)
		some_arg_ge && (linfo->collapse >>= some_arg_str) ||// s_i > t
		rinfo->collapse && str_all_arg ||
		!linfo->collapse && !rinfo->collapse && (p_str || args_str);
	return {ge,str};
}

std::ostream& PathOrder::print_sym_info( std::ostream& os, std::string const& sym ) {
	auto info = _info.gets(sym);
	assert(info);
	auto& sol = solver();
	os << " :prec " << sol.get_value(info->prec);
	if( auto mapped = info->status.mapped(); mapped && mapped->post_arity > 0 ) {
		auto f = [&]( string_view const& prefix, uint16_t k ){
			uint16_t i = 0;
			for(;;){
				if( i == info->arity ) {
					return false;
				}
				if( solver().get_value(info->map(i,k)).as_bool() ) {
					os << prefix << i;
					return true;
				}
				i++;
			}
		};
		if( sol.get_value(info->collapse).as_bool() ) {
			os << " :collapse ";
			f("",0);
		} else {
			os << " :map (";
			f("",0);
			for( uint16_t k = 1; f(" ",k); k++ );
			os << ')';
		}
	}
	return os << _weight->print_sym_info(sym);
}

PathOrder::Collapse collapse_mode_of( Exp const& x ) {
	auto v = x.as_unapplied();
	if( v == "none" ) return PathOrder::Collapse::NONE;
	if( v == "auto" ) return PathOrder::Collapse::AUTO;
	if( v == "force" ) return PathOrder::Collapse::FORCE;
	throw Error("#path-order","\"unknown collapse mode\"",x);
}

PathOrder::Status _status_of( Exp const& x, std::string const& name, Trs::Rank const& rank ) {
	auto proc = x.proc();
	if( x.fun() == "straight" ) {
		proc, Exp::END;
		return PathOrder::Status::Straight();
	}
	if( x.fun() == "map" ) {
		int postarity = -1;
		Opt<PathOrder::Collapse> ocollapse;
		proc, Exp::OnKey("post-arity") / [&]( auto const& val ){
			postarity = val.as_nat([](auto n){ return n < 32; });
		} || Exp::OnKey("collapse") / [&]( auto const& val ){
			ocollapse = {collapse_mode_of(val)};
		};
		return PathOrder::Status::Mapped(
			postarity == -1 ? rank.arity : rank.arity ? postarity : 0,
			ocollapse.value_or(PathOrder::Collapse::AUTO)
		);
	}
	if( x.fun() == "cond" ) {
		while( auto const& xi = proc.gets_arg() ) {
			auto pi = xi->proc();
			if( xi->fun() == "name" ? pi.get_arg().as_unapplied() == name :
				xi->fun() == "arity" ? pi.get_arg().as_nat([](auto n){ return n < 255; }) :
				xi->fun() == "otherwise" || (throw Error("#path-order:status","\"unknown cond\"",*xi), false)
			) {
				auto xj = pi.get_arg();
				pi, Exp::END;
				return _status_of(xj,name,rank);
			}
		}
		throw Error("#path-order:status","\"unmatching cond\"",name);
	}
	throw Error("#path-order","\"malformed status\"",x);
}

PathOrder::StatusFun PathOrder::status_fun_of( Exp const& x ) {
	auto proc = x.proc();
	if( x.fun() == "straight" ) {
		proc, Exp::END;
		return [](auto,auto){ return Status::Straight(); };
	}
	if( x.fun() == "map" ) {
		int postarity = -1;
		Opt<Collapse> ocollapse;
		proc, Exp::OnKey("post-arity") / [&]( auto const& val ){
			postarity = val.as_nat([](auto n){ return n < 32; });
		} || Exp::OnKey("collapse") / [&]( auto const& val ){
			ocollapse = {collapse_mode_of(val)};
		};
		return [postarity,collapse=ocollapse.value_or(Collapse::AUTO)]( std::string const&, Trs::Rank const& rank ){
			return Status::Mapped( postarity == -1 ? rank.arity : rank.arity ? postarity : 0, collapse );
		};
	}
	return [x]( std::string const& name, Trs::Rank const& rank ){
		return _status_of(x,name,rank);
	};
}
int TermOrder::log_of( Exp const& x ) {
	if( x == "init" ) {
		return INIT;
	} else if( x == "rule" ) {
		return INIT | RULE;
	} else if( x == "pair" ) {
		return INIT | RULE | PAIR;
	} else if( x == "use" ) {
		return INIT | RULE | PAIR | USE;
	} else if( x == "debug" ) {
		return INIT | RULE | PAIR | USE | DEBUG;
	} else {
		throw Error("#unknown-log",x);
	}
}

Smt::Compare TrsOrder::_Wrapper::rule_order( ruleId i ) {
	if( auto const& opt = _rule_order_cache.gets(i) ) return *opt;
	auto const& [l,r,w] = trs.rules.gets(i) | [&]{ throw Error("#fatal","\"rule lost\"",std::to_string(i)); };
	Smt::Solver& sol = _ref->solver();
	if( log() & RULE ) cerr << "; " << _ref->print_name() << ": (rule-n " << i << ' ' << l << ' ' << r << ')' << endl;
	auto [ge,gt] = _ref->order(l,r);
	Smt::Compare ret = {sol.let(Smt::BOOL,ge),sol.let(Smt::BOOL,gt)};
	_rule_order_cache.emplace(i,ret);
	return ret;
}
Smt::Exp TrsOrder::_Wrapper::edge_co_ge( ruleId i, ruleId j ) {
	auto& cache = _edge_co_ge_cache.gets(i) | [&]->Map<ruleId, Smt::Exp>&{
		return _edge_co_ge_cache.emplace(i,Map<ruleId,Smt::Exp>{}).first;
	};
	if( auto const& o = cache.gets(j) ) {
		return *o;
	}
	auto src = ASSERTED(trs.rules.gets(i))->second;
	auto [f,ss] = src.ref();
	auto tgt = trs.get_renamed_lhs(j);
	auto [g,ts] = tgt.ref();
	assert( f == g && ss.size() == ts.size() );
	Smt::Exp sep = false;
	for( size_t i = 0; i < ss.size(); i++ ) {
		 sep = sep || _ref->co_ge(ss[i],ts[i]);
	}
	if( log() & SEP ) {
		cerr << "; (>? " << src << ' ' << tgt << ") = " << sep << endl;
	}
	auto ret = _ref->solver().let(Smt::BOOL,sep);
	cache.emplace(j,ret);
	return ret;
}
Smt::Exp TrsOrder::_Wrapper::orient_by_edge( ruleId i, ruleId j ) {
	auto& cache = _bound_edge_cache.gets(i) | [&]->auto&{
		return _bound_edge_cache.emplace(i,Map<ruleId,Smt::Exp>{}).first;
	};
	if( auto const& o = cache.gets(j) ) {
		return *o;
	}
	auto [l,r,w] = trs.rules.gets(i) | [&]{ throw Error("#fatal","\"rule lost\"",std::to_string(i)); };
	auto tgt = trs.get_renamed_lhs(j);

	if( log() & PAIR ) {
		cerr << "; (orient_by_edge (" << i << ' ' << j << ") " << l << ' ' << r << ' ' << tgt << endl;
	}
	auto sep = _ref->gt_if(l,r,tgt);
	// Declare a boolean variable that implies orientation, but not necessarily vise versa.
	// This is necessary for when the exact value does not contribute to satisfiability.
	auto ret = solver().let(Smt::BOOL,sep);
	if( log() & PAIR ) {
		cerr << "; (orient_by_edge (" << i << ' ' << j << ")) := " << ret << " := " << sep << endl;
	};
	cache.emplace(j,ret);
	return ret;
}

Smt::Exp UsableRuleOrder::_Wrapper::term_used( Trs::Term const& r ) & {
	auto const& [g,rs] = r.ref();
	auto ret = Smt::Exp::conj(0,rs.size(),[&]( uint16_t p ){ return arg_used(g,p) >>= term_used(rs[p]); } );
	if( auto const& ginfo = trs.sig.gets(g); ginfo && !ginfo->dp ) {// non-dp symbol
		return ret && Smt::Exp::conj( ginfo->defined_by, [&]( ruleId i )->Smt::Exp{
			if( auto const& rule = trs.rules.gets(i) )
				if( may_reach(trs,r,rule->first,8,false) ) {//TODO
					if( log() & USE ) cerr << "; " << r << " uses " << i << endl;
					return rule_used(i);
				}
			return true;
		} );
	} else {
		return ret;
	}
}
Smt::Exp UsableRuleOrder::_Wrapper::rule_used( ruleId i ) & {
	if( auto const& ret = _usable_table.gets(i) ) {
		return *ret;
	}
	auto rule = trs.rules.gets(i);
	if( !rule ) {// already removed
		return _usable_table.emplace(i,true).first;
	}
	auto const& [l,r,w] = *rule;
	auto& sol = _ref->solver();
	if( log() & DEBUG ) cerr << "; rule used i => term used " << r << endl;
	auto const& ret = _usable_table.emplace(i,sol.declare_const("used_"+to_string(i),Smt::BOOL)).first;
	sol.assert_(ret >>= term_used(r));
	return ret;
}

static Exp::KeyValProc log_key( int& log ) {
	return Exp::OnKey("log") / [&]( auto const& val ){
		if( log != -1 ) throw Error("#duplicate-log");
		log = TermOrder::log_of(val);
	};
}

std::unique_ptr<TermOrder> TermOrder::make(
	Exp const& x,
	Smt::Solver&& smt,
	int default_log
) {
	auto const& f = x.fun();
	auto proc = x.proc();
	int log = -1;
	auto set_log = [&]{ if( log == -1 ) log = default_log; };
	bool mono;
	auto mono_key = Exp::OnKey("mono") / [&]( Exp const& val ){ mono = val.as_bool(); };
	if( f == "trivial" ) {
		proc, Exp::END;
		return std::make_unique<TrivOrder>(std::move(smt));
	} else if( f == "mono-sum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<Poly>::make_unique(Poly::POS_ALGEBRA,{
			.name="mono-sum",
			.temp=Template::MONO_SUM,
			.solver=std::move(smt),
			.mono=true,
			.log=log
		});
	} else if( f == "mono-poly2" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<Poly>::make_unique(Poly::POS_ALGEBRA,{
			.name="mono-poly2",
			.temp=Template::MONO_POLY2,
			.solver=std::move(smt),
			.mono=true,
			.log=log
		});
	} else if( f == "sum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<Poly>::make_unique(Poly::POS_ALGEBRA,{
			.name="sum",
			.temp=Template::SUM,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "mat2b" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<BTree<Poly>>::make_unique(
			tuple_algebra<Range,Poly>({Range::POS,Range::POS}), {
				.name="mat2b",
				.temp=Template::MAT2B,
				.solver=std::move(smt),
				.log=log
			}
		);
	} else if( f == "mat2n" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<BTree<Poly>>::make_unique(
			tuple_algebra<Range,Poly>({Range::POS,Range::POS}), {
				.name="mat2n",
				.temp=Template::MAT2N,
				.solver=std::move(smt),
				.log=log
			}
		);
	} else if( f == "max" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<MPoly>::make_unique(MPoly::POS_ALGEBRA,{
			.name="max",
			.temp=Template::MAX,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "maxsum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<MPoly>::make_unique(MPoly::POS_ALGEBRA,{
			.name="maxsum",
			.temp=Template::MAXSUM,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "imax" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<MPoly>::make_unique(MPoly::POS_ALGEBRA,{
			.name="imax",
			.temp=Template::IMAX,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "imaxsum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<MPoly>::make_unique(MPoly::POS_ALGEBRA,{
			.name="imaxsum",
			.temp=Template::IMAXSUM,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "sum_negsum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<BTree<MPoly>>::make_unique(
			tuple_algebra<Range,MPoly>({Range::POS,Range::NEG}), {
				.name="sum_negsum",
				.carrier=Exp{"cons","pos","neg"},
				.temp=Template::SUM_NEGSUM,
				.solver=std::move(smt),
				.log=log
			}
		);
	} else if( f == "imaxsum_negsum" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<BTree<MPoly>>::make_unique(
			tuple_algebra<Range,MPoly>({Range::POS,Range::NEG}), {
				.name="imaxsum_negsum",
				.carrier=Exp{"cons","pos","neg"},
				.temp=Template::IMAXSUM_NEGSUM,
				.solver=std::move(smt),
				.log=log
			}
		);
	} else if( f == "full_neg" ) {
		proc, log_key(log);
		set_log();
		return DerivedTermOrder<BTree<Poly>>::make_unique(
			tuple_algebra<Range,Poly>({Range::FULL,Range::NEG}), {
			.name="full_neg",
			.carrier=Exp{"cons","full","neg"},
			.temp=Template::FULL_NEG,
			.solver=std::move(smt),
			.log=log
		});
	} else if( f == "template" ) {
		Exp ranexp = proc.get_arg();
		Exp exp = proc.get_arg();
		Opt<Exp> ordexpo;
		proc, log_key(log) || mono_key ||
			Exp::OnKey("order") / [&]( Exp const& oexp ){ ordexpo = {oexp}; };;
		set_log();
		return DerivedTermOrder<BTree<MPoly>>::make_unique(
			tuple_algebra<Range,MPoly>(BTree<Range>::of(ranexp)), {
				.name=Exp{"custom-template"},
				.carrier=Opt<Exp>{ranexp},
				.ord = ordexpo,
				.order = [
					ordexp = ordexpo | Cases{ OrdExp::of, []{ return OrdExp{OrdExp::Ge()}; } }
				](
					Smt::Solver& solver, BTree<MPoly> const& l, BTree<MPoly> const& r
				){
					return ordexp.order(solver,l,r);
				},
				.temp=exp,
				.solver=std::move(smt),
				.mono=mono,
				.log=log
			}
		);
	} else if( f == "path-order" ) {
		Opt<Exp> w;
		Opt<PathOrder::StatusFun> status;
		proc,
			Exp::OnKey("weight") / [&]( auto const& val ){ w = {val}; } ||
			Exp::OnKey("status") / [&]( auto const& val ){ status = {PathOrder::status_fun_of(val)}; } ||
			log_key(log);
		set_log();
		auto worder = w ?
				(std::unique_ptr<TermOrder>)MemoizedTermOrder::make_unique(make(*w,std::move(smt),log)) :
				std::make_unique<TrivOrder>(std::move(smt));
		auto sorder = status | [&]{
			return PathOrder::StatusFun( [](std::string const& f, Trs::Rank const& rank ){
				return PathOrder::Status::Mapped(rank.arity,PathOrder::Collapse::AUTO);
			} ); 
		};
		return std::make_unique<PathOrder>( std::move(worder), std::move(sorder), log );
	} else {
		throw Error("#unknown-order",x);
	}
}

std::unique_ptr<MemoizedTermOrder> MemoizedTermOrder::make_unique( std::unique_ptr<TermOrder>&& ref ) {
	if( dynamic_cast<MemoizedTermOrder*>(ref.get()) ) {// do not wrap if origin is already memoized
		return std::unique_ptr<MemoizedTermOrder>(
			static_cast<MemoizedTermOrder*>(ref.release())
		);
	}
	return std::make_unique<_Wrapper>(std::move(ref));
}
std::unique_ptr<TrsOrder> TrsOrder::make( Trs const& trs, std::unique_ptr<TermOrder>&& ref ) {
	if( dynamic_cast<TrsOrder*>(ref.get()) ) {
		return std::unique_ptr<TrsOrder>(
			static_cast<TrsOrder*>(ref.release())
		);
	}
	return std::make_unique<_Wrapper>(trs,std::move(ref));
}
std::unique_ptr<UsableRuleOrder> UsableRuleOrder::make( std::unique_ptr<TrsOrder>&& ref, bool use ) {
	if( !use ) return std::make_unique<_Trivial>(std::move(ref));
	if( dynamic_cast<UsableRuleOrder*>(ref.get()) ) {
		return std::unique_ptr<UsableRuleOrder>(
			static_cast<UsableRuleOrder*>(ref.release())
		);
	}
	return std::make_unique<_Wrapper>(std::move(ref));
}

Exp const SUM_SPEC = Exp{"sum"};
Exp const LPO_SPEC = Exp{"path-order", ":status", "map"};
Exp const LPO3_SPEC = Exp{"path-order", ":status",Exp{"map","3"}};

void TermOrder::test() {
	cout << "=== TermOrder ===" << endl;
	auto z3 = Smt::z3(Smt::LIA);
	auto x = z3.declare_const("x",Smt::INT);
	auto y = z3.declare_const("y",Smt::INT);
	auto z = z3.declare_const("z",Smt::INT);
	cout << lex_order([]( auto& l, auto& r ){ return l.order(r); },vector{x,y},{x,z}).ge << endl;
	cout << lex_order([]( auto& l, auto& r ){ return l.order(r); },vector{x},{x,z}).ge << endl;
	Trs trs;
	trs.sig = {{"+",{2}}};
	trs.insert_rule(ruleId(0),{{"+","x","y"},{"x"}});
	auto lpo = TrsOrder::make(trs,
		std::make_unique<PathOrder>(
			std::make_unique<TrivOrder>(Smt::z3(Smt::LIA)),
			PathOrder::StatusFun( [](auto,auto){ return PathOrder::Status::Mapped(2); } ),
			RULE
		)
	);
	lpo->extend_sig(trs.sig,{});
	cout << lpo->rule_order(ruleId(0)) << endl;

}