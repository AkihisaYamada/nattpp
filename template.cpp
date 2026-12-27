#include"template.hpp"
#include"tpalgebra.hpp"
#include"poly.hpp"
#include <limits>

using namespace std;

std::ostream& operator<<( std::ostream& os, Template::Sym const& sym ) {
	if( auto const& e = sym.is_smt() ) {
		return os << *e;
	}
	if( auto const& f = sym.is_fun() ) {
		return os << f->name;
	}
	if( auto const& f = sym.is_var() ) {
		return os << *f;
	}
	assert(false);
}

ArgTerm<Template::Sym>& operator+=( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y ) {
	auto xf = x.fun().gets<Template::Sym>();
	auto yf = y.fun().gets<Template::Sym>();
	if( xf ) {
		auto const& xe = xf->is_smt();
		if( yf ) {
			if( auto const& ye = yf->is_smt() ) {
				if( *ye == 0 ) return x;
				if( xe ) {
					if( *xe == 0 ) return x = y;
					return x = *xe + *ye;
				}
			}
			vector<ArgTerm<Template::Sym>> args;
			if( xf->is_fun() && [&](auto const& f){ return f.name == Smt::ADD; } ) {
				for( auto const& xarg : x.args() ) {
					args.emplace_back(xarg);
				}
			} else if( xf->is_smt().contains(0) ) {
			} else {
				args.emplace_back(x);
			}
			if( yf->is_fun() && [&](auto const& f){ return f.name == Smt::ADD; } ) {
				for( auto const& yarg : y.args() ) {
					args.emplace_back(yarg);
				}
			} else {
				args.emplace_back(y);
			}
			if( args.size() == 1 ) return x = args[0];
			return x = app(Template::Fun(Smt::ADD),std::move(args));
		}
		if( xe.contains(0) ) {
			return x = y;
		}
	} else if( yf ) {
		if( yf->is_smt().contains(0) ) {
			return x;
		}
		if( yf->is_fun() && [&](auto const& f){ return f.name == Smt::ADD; } ) {
			vector<ArgTerm<Template::Sym>> args = {x};
			for( auto const& yarg : y.args() ) {
				args.emplace_back(yarg);
			}
			if( args.size() == 1 ) return x = args[0];
			return x = app(Template::Fun(Smt::ADD),std::move(args));
		}
	}
	return x = {Template::Fun(Smt::ADD),x,y};
}

ArgTerm<Template::Sym>& operator*=( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y ) {
	auto xs = x.fun().gets<Template::Sym>();
	auto ys = y.fun().gets<Template::Sym>();
	if( xs ) {
		auto const& xe = xs->is_smt();
		if( xe ) {
			if( *xe == 0 ) return x;
			if( *xe == 1 ) return x = y;
			if( ys ) {
				if( auto const& ye = ys->is_smt() ) {
					return x = *xe * *ye;
				}
			}
		} else if( ys ) {
			auto const& ye = ys->is_smt();
			if( ye ) {
				if( *ye == 0 ) return x = y;
				if( *ye == 1 ) return x;
			}
			vector<ArgTerm<Template::Sym>> args;
			if( xs->is_fun() && [&](auto const& f){ return f.name == Smt::MUL; } ) {
				for( auto xarg : x.args() ) {
					args.emplace_back(xarg);
				}
			} else {
				args.emplace_back(x);
			}
			if( ys->is_fun() && [&](auto const& f){ return f.name == Smt::MUL; } ) {
				for( auto const& yarg : y.args() ) {
					args.emplace_back(yarg);
				}
			} else {
				args.emplace_back(y);
			}
			return x = app(Template::Fun(Smt::MUL),std::move(args));
		}
	}
	return x = {Template::Fun(Smt::MUL),x,y};
}
ArgTerm<Template::Sym> ite(
	ArgTerm<Template::Sym> const& i,
	ArgTerm<Template::Sym> const& t,
	ArgTerm<Template::Sym> const& e
) {
	if( auto const& ifun = i.fun().gets<Template::Sym>() ) {
		if( auto ie = ifun->is_smt() ) {
			if( auto const& ie2 = ie->is_post() ) {
				if( *ie2 == Smt::TRUE ) return t;
				if( *ie2 == Smt::FALSE ) return e;
			}
		}
	}
	return {Template::Fun(Smt::ITE),i,t,e};
}
ArgTerm<Template::Sym>& max_eq( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y ) {
	auto const& [xsym,xargs] = x.ref();
	auto const& [ysym,yargs] = y.ref();
	std::vector<ArgTerm<Template::Sym>> args;
	if( xsym.gets<Template::Sym>() && [&]( auto const& sym ){
		return sym.is_fun() && [&]( auto const& f ){ return f.name == Smt::MAX; };
	} ) {
		for( auto const& xarg : xargs ) {
			args.emplace_back(xarg);
		}
	} else {
		args.emplace_back(x);
	}
	if( ysym.gets<Template::Sym>() && [&]( auto const& sym ){
		return sym.is_fun() && [&]( auto const& f ){ return f.name == Smt::MAX; };
	} ) {
		for( auto const& yarg : yargs ) {
			args.emplace_back(yarg);
		}
	} else {
		args.emplace_back(y);
	}
	return x = app(Template::Fun(Smt::MAX),std::move(args));
}

static Opt<Smt::Val> _is_val( ArgTerm<Template::Sym> const& t ) {
	if( auto const& c1 = t.is_unapplied() )
	if( auto const& s1 = c1->template gets<Template::Sym>() )
	if( auto const& e1 = s1->is_smt() )
	if( auto const& p1 = e1->is_post() )
		return p1->is_val();
	return {};
}

Algebra<Sum<Template::Sym,Arg>,ArgTerm<Template::Sym>> Template::instantiator( Smt::Solver& solver ) {
	return [&]( Sum<Sym,Arg> const& sym, std::vector<ArgTerm<Sym>>&& args )->ArgTerm<Sym>{
		if( auto const& a = sym.gets<Arg>() ) {
			assert( args.empty() );
			return sym;
		}
		auto const& fe = sym.get<Sym>();
		if( auto const& e = fe.is_smt() ) {
			assert( args.empty() );
			return solver.get_value(*e);
		}
		if( auto const& f = fe.is_fun() ) {
			if( f->name == Smt::ADD ) {
				return chain(ArgTerm<Sym>(Smt::Exp(0)),BINARY(operator+=),args);
			}
			if( f->name == Smt::MUL ) {
				return chain(ArgTerm<Sym>(Smt::Exp(1)),BINARY(operator*=),args);
			}
			if( f->name == Smt::ITE ) {
				assert( args.size() == 3 );
				return ite(args[0],args[1],args[2]);
			}
			if( f->name == Smt::MAX ) {
				std::vector<ArgTerm<Sym>> targs;
				Opt<Smt::Val> valo;
				for( auto&& arg : args ) {
					if( auto const& v1 = _is_val(arg) ) {
						valo | Cases{
							[&]( auto val ){ if( *v1 > val ) valo = {val}; },
							[&]{ valo = {*v1}; }
						};
						continue;
					}
					targs.emplace_back(std::move(arg));
				}
				if( valo ) targs.emplace_back(*valo);
				switch( targs.size() ) {
					case 0: throw Error("#template","\"empty max\"");
					case 1: return std::move(targs[0]);
					default: return app(fe,std::move(targs));
				}
			}
		}
		std::vector<ArgTerm<Sym>> targs;
		for( auto&& arg : args ) {
			targs.emplace_back(std::move(arg));
		}
		return app(fe,std::move(targs));
	};
}

Term<Sum<Template::Sym,Arg>> Template::Deriver::_deriver_of(
	Exp const& exp,
	string const& f,
	Trs::Rank const& rank,
	Opt<uint16_t> poso,
	Smt::Exp const& used,
	FunInfo const& finfo,
	bool heuristic
) {
	auto const& fun = exp.fun();
	auto proc = exp.proc();
	if( fun == "nullable" ) {
		auto const& flag = _solver.declare_fresh(Smt::BOOL);
		auto inner = _deriver_of( proc.get_arg(), f, rank, poso, used && flag, finfo, heuristic );
		return {Template::Fun("ite"),flag,inner,Smt::Exp(0)};
	}
	if( fun == "var" ) {
		Opt<Smt::BaseSort> sort;
		Opt<Exp> constrain;
		proc, Exp::OnKey("sort") / [&]( auto const& val ){ sort = {Smt::BaseSort::of(val)}; } ||
			Exp::OnKey("constrain") / [&]( auto const& val ){ constrain = {val}; };
		auto const& ret = _solver.declare_fresh( sort ? *sort : _solver.logic().base_sort() );
		if( constrain ) {
			_solver.assert_(
				Smt::ALGEBRA.extend({
					{"_",[&](auto){ return ret; }},
					{"#mono",[&](auto){ return mono; }},
					{"#triv",[&](auto){ return finfo.triv; }},
					{"#infl",[&](auto){ return finfo.args[poso.value_or(0)].infl; }},
					{"#used",[&](auto){ return finfo.args[poso.value_or(0)].used; }},
				})(*constrain)
			);
		}
		return ret;
	}
	if( fun == "arg" ) {
		proc, Exp::OnKey("index") / [&]( auto const& val ){
			if( poso ) throw Error("#template","\"arg :index is not allowed here\"");
			poso = {(uint16_t)val.as_nat([](auto n){ return n < 256; })};
		};
		uint16_t pos = poso.value_or(0);
		_solver.assert_(used >>= finfo.args[pos].used);
		return Arg(pos);
	}
	if( fun == "args" ) {
		auto const& agg = proc.get_arg();
		auto const& argexp = proc.get_arg();
		Opt<uint16_t> from = {};
		proc, Exp::OnKey("from") / [&]( auto const& val ){
			if( from ) throw Error("#template","\"duplicate :from\"");
			from = { (uint16_t)val.as_nat( []( auto n ){ return n < 256; } ) };
		};
		if( auto const& aggfun = agg.is_unapplied() ) {
			auto args = vector<Term<Sum<Template::Sym,Arg>>>();
			for( uint16_t i = from.value_or(0); i < rank.arity; i++ ) {
				args.emplace_back(_deriver_of(argexp,f,rank,{i},used,finfo,heuristic));
			}
			return app(Template::Fun(*aggfun),std::move(args));
		}
		throw Error("#invalid-arg-aggregator",agg);
	}
	if( fun == "cond" ) {
		while( auto const& arg = proc.gets_arg() ) {
			auto const& mode = arg->fun();
			auto argproc = arg->proc();
			if( mode == "arity" ? argproc.get_arg().as_nat() == rank.arity :
				mode == "marked" ? rank.dp :
				mode == "name" ? argproc.get_arg().as_unapplied() == f :
				mode == "index" ? [&]{
					if( !poso ) throw Error("#template","\"cond index not allowed here\"");
					return argproc.get_arg().as_nat() == *poso;
				}() :
				mode == "otherwise" || (throw Error("#template","\"unsupported cond\"",mode),false)
			) {
				auto const& aarg = argproc.get_arg();
				argproc, Exp::END;
				return _deriver_of(aarg,f,rank,poso,used,finfo,heuristic);
			}
		}
		throw Error{"#template","\"no matching cond\"",f};
	}
	if( fun == "heuristic" ) {
		auto const& e1 = proc.get_arg(), e2 = proc.get_arg();
		proc, Exp::END;
		return _deriver_of( heuristic ? e1 : e2, f, rank, poso, used, finfo, heuristic );
	}
	if( fun == "ite" ) {
		auto const& i_exp = proc.get_arg();
		auto const& t_exp = proc.get_arg();
		auto const& e_exp = proc.get_arg();
		proc, Exp::END;
		auto const& i = _deriver_of(i_exp,f,rank,poso,used,finfo,heuristic);
		auto const& i_smt = i.is_unapplied() & []( auto const& i_f ){
				return i_f.template gets<Template::Sym>() & []( auto const& i_sym ){
					return i_sym.is_smt() & []( auto const& i_pre ){ return i_pre.is_post(); };
				};
			} | [&]{ throw Error("#template","\"bad ite condition\"",i_exp); };
		auto const& t = _deriver_of(t_exp,f,rank,poso,used&&i_smt,finfo,heuristic);
		auto const& e = _deriver_of(e_exp,f,rank,poso,used&&!i_smt,finfo,heuristic);
		return {Template::Fun("ite"),i,t,e};
	}
	if( auto const& o = is_int(fun) ) {
		proc, Exp::END;
		return Smt::Exp(*o);
	}
	auto args = vector<Term<Sum<Template::Sym,Arg>>>();
	while( auto const& arg = proc.gets_arg() ) {
		args.emplace_back(_deriver_of(*arg,f,rank,poso,used,finfo,heuristic));
	}
	proc, Exp::END;
	if( fun == Smt::ADD ) {
		Term<Sum<Sym,Arg>> ret = Smt::Exp(0);
		for( auto&& arg : args ) {
			ret += std::move(arg);
		}
		return ret;
	}
	return app(Template::Fun(fun),std::move(args));
}
void Template::Deriver::extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) & {
	if( sig.gets(f) ) return;
	auto fesc = escape(f);
	auto [finfo,fl] = sig.emplace(
		f, FunInfo{
			.triv = _solver.declare_const("t_"+fesc,Smt::BOOL),
		}
	);
	if( log & INIT ) cerr << "; intp triv[" << f << "] := " << finfo.triv << endl;
	for( size_t i = 0; i < rank.arity; i++ ) {
		auto infl = _solver.declare_const("i_"+fesc+"_"+to_string(i),Smt::BOOL);
		auto used = _solver.declare_const("u_"+fesc+"_"+to_string(i),Smt::BOOL);
		auto const& arg = finfo.args.emplace_back(ArgInfo{
			.infl = infl,
			.used = used,
		});
	}
	if( log & INIT ) {
		cerr << "; intp infl[" << f << "] := {" << print_list( 0, rank.arity, [&](size_t i){ return finfo.args[i].infl; } ) << "}" << endl;
		cerr << "; intp used[" << f << "] := {" << print_list( 0, rank.arity, [&](size_t i){ return finfo.args[i].used; } ) << "}" << endl;
	}
	assign(f,_deriver_of(_template_exp,f,rank,{},true,finfo,heuristic));
}

static Exp const _MONO = Exp("=>","#mono","_");// monotonicity requires non-zero coefficient
static Exp const _INFL = Exp("=>","#infl","_");// inflationary position requires non-zero coefficient (and more)
static Exp const _TRIV = Exp("=>","#triv",Exp("=","_","0"));// trivial requires 0

static Exp const _CONST = Exp("var",":constrain",_TRIV);
static Exp const _POSCONST =
	Exp( "var", ":constrain", Exp( "and", Exp(">=","_","0"), _TRIV ) );

Exp Template::bool_constrain( Exp const& c ) {
	return Exp("var",":sort","Bool",":constrain",c);
}
static Exp const _1_OR_2 = Exp("ite",Exp("var",":sort","Bool"),"2","1");
Exp _0_or_1_constrain( Exp const& c ) {
	return Exp("ite",Exp("var",":sort","Bool",":constrain",c),"1","0");
}

Exp const Template::MONO_SUM =
	Exp("+",Exp("args","+","arg"),_POSCONST);
Exp const Template::MONO_POLY2 = 
	Exp("+",Exp("args","+",Exp("*",_1_OR_2,"arg")),_POSCONST);

static Exp const _SUMCOEFF = _0_or_1_constrain(Exp("and",_MONO,_INFL,Template::USED));
Exp const Template::SUM = Exp("+",Exp("args","+",Exp("ite",bool_constrain(_INFL),"arg","0")),_POSCONST);
Exp const Template::SIMP_MAX = Exp("cond",
	Exp("arity","0",_POSCONST),
	Exp("otherwise",Exp("args","max",Exp("+","arg",_POSCONST)))
);
Exp const Template::MAX = Exp("cond",
	Exp("arity","0",_POSCONST),
	Exp("arity","1",Exp("+",Exp("ite",bool_constrain(_INFL),"arg","0"),_POSCONST)),
	Exp("otherwise",
		Exp("args","max",
			Exp("cond",
				Exp("index","0",// c_0 * arg_0 + a_0
					Exp("+",Exp("ite",bool_constrain(_INFL),"arg","0"),_POSCONST)
				),
				Exp("otherwise",// c_i * (arg_i + a_i)
					Exp("ite",bool_constrain(_INFL),Exp("+","arg",_POSCONST),"0")
				)
			)
		)
	)
);
Exp const Template::MAXSUM = Exp("cond",
	Exp("arity","0",_POSCONST),
	Exp("arity","1",Exp("+",Exp("ite",bool_constrain(_INFL),"arg","0"),_POSCONST)),
	Exp("otherwise",
		Exp("heuristic",
			Exp("args","max",
				Exp("cond",
					Exp("index","0",// c_0 * arg_0 + a_0
						Exp("+",Exp("ite",bool_constrain(_INFL),"arg","0"),_POSCONST)
					),
					Exp("otherwise",// c_i * (arg_i + a_i)
						Exp("ite",bool_constrain(_INFL),Exp("+","arg",_POSCONST),"0")
					)
				)
			),
			Exp("+",Exp("args","+",Exp("*",_SUMCOEFF,"arg")),_POSCONST)
		)
	)
);
Exp const Template::IMAX = Exp("cond",
	Exp("arity","0",_POSCONST),
	Exp("arity","1",Exp("max",Exp("+",Exp("nullable","0","arg"),_CONST),"0")),
	Exp("otherwise",
		Exp("max",
			Exp("args","max",
				Exp("cond",
					Exp("index","0",// arg[0]? + a[0]
						Exp("+",Exp("nullable","arg"),_CONST)
					),
					Exp("otherwise",// (arg[i] + a[i])?
						Exp("nullable",Exp("+","arg",_CONST))
					)
				)
			),
			"0"
		)
	)
);
Exp const Template::IMAXSUM = Exp("cond",
	Exp("arity","0",_POSCONST),
	Exp("otherwise",
		Exp("max",
			Exp("heuristic",
				Exp("args","max",
					Exp("cond",
						Exp("index","0",// c_0 * arg_0 + a_0
							Exp("+",Exp("nullable","arg"),_CONST)
						),
						Exp("otherwise",// c_i * (arg_i + a_i)
							Exp("nullable",Exp("+","arg",_CONST))
						)
					)
				),
				Exp("+",Exp("args","+",Exp("nullable","arg")),_CONST)
			),
			"0"
		)
	)
);
Exp const Template::MAT2N = Exp("cons",
	Exp("+",Exp("args","+",
		Exp("+",
			Exp("*",_POSCONST,Exp("car","arg")),
			Exp("*",_POSCONST,Exp("cdr","arg"))
		)),
		_POSCONST
	),
	Exp("+",Exp("args","+",
		Exp("+",
			Exp("*",_POSCONST,Exp("car","arg")),
			Exp("*",_POSCONST,Exp("cdr","arg"))
		)),
		_POSCONST
	)
);
Exp const Template::MAT2B = Exp("cons",
	Exp("+",Exp("args","+",
		Exp("+",
			Exp("ite",bool_constrain(Exp("and",_MONO,_INFL)),Exp("car","arg"),"0"),
			Exp("nullable",Exp("cdr","arg"))
		)),
		_POSCONST
	),
	Exp("cond",
		Exp("marked","0"),
		Exp("otherwise",
			Exp("+",Exp("args","+",
				Exp("+",
					Exp("nullable",Exp("car","arg")),
					Exp("ite",bool_constrain(Exp("and",_INFL)),Exp("cdr","arg"),"0")
				)),
				_POSCONST
			)
		)
	)
);
Exp const Template::SUM_NEGSUM = Exp("cons",
	Exp("cond",
		Exp("arity","0",_POSCONST),
		Exp("otherwise",
			Exp("max",
				Exp("+",
					Exp("args","+",
						Exp("+",
							Exp("nullable",Exp("car","arg")),
							Exp("nullable",Exp("cdr","arg"))
						)
					),
					"var"
				),"0"
			)
		)
	),
	Exp("cond",
		Exp("marked","0"),
		Exp("otherwise",
			Exp("+",
				Exp("args","+",Exp("nullable",Exp("cdr","arg"))),
				Exp("var",":constrain",Exp("<=","_","0"))
			)
		)
	)
);
Exp const Template::IMAXSUM_NEGSUM = Exp("cons",
	Exp("cond",// coordinate 0
		Exp("arity","0",_POSCONST),
		Exp("otherwise",
			Exp("max",
				Exp("heuristic",
					Exp("args","max",
						Exp("cond",
							Exp("index","0",// arg[0]_0? + arg[0]_1? + a[i]_0
								Exp("+",
									Exp("nullable",Exp("car","arg")),
									Exp("nullable",Exp("cdr","arg")),
									_CONST
								)
							),
							Exp("otherwise",// (arg[i]_0 + a[i]_0)
								Exp("nullable",
									Exp("+",Exp("car","arg"),_CONST)
								)
							)
						)
					),
					Exp("+",
						Exp("args","+",
							Exp("+",
								Exp("nullable",Exp("car","arg")),
								Exp("nullable",Exp("cdr","arg"))
							)
						),
						_CONST
					)
				),
				"0"
			)
		)
	),
	Exp("cond",// coordinate 1
		Exp("marked","0"),
		Exp("otherwise",
			Exp("+",
				Exp("args","+",Exp("nullable",Exp("cdr","arg"))),
				Exp("var",":constrain",Exp("<=","_","0"))
			)
		)
	)
);
Exp const Template::FULL_NEG =
	Exp{"cons",
		Exp{"+",
			Exp{"args","+",
				Exp{"+",
					Exp{"nullable",Exp{"car","arg"}},
					Exp{"nullable",Exp{"cdr","arg"}}
				},
			},
			"var"
		},
		Exp{"+",
			Exp{"args","+",
				Exp{"nullable",Exp{"cdr","arg"}},
			},
			Exp{"var",":constrain",Exp{"<=","_","0"}}
		},
	};

void Template::test() {
	cout << "=== Template::test ===" << endl;
	auto z3 = Smt::Solver::of(Exp("z3","LIA",":tee","cout"));
	Trs::Sig sig;
	sig.emplace("f",2);
	sig.emplace("g",1);
	sig.emplace("a",0);
	auto der = Template::Deriver(SUM,z3,false,INIT&DEBUG);
	der.extend_sig(sig,{});
	auto der_intp = der.derive(Poly::POS_ALGEBRA);
	auto e = Exp("f",Exp("g","x"),"a");
	cout << der << endl;
	auto der_term = der.derive(Poly::POS_ALGEBRA);
	cout << "der⟦" << "(g x)" << "⟧ = " << der_term(Exp("g","x")) << endl;
	cout << "der⟦a⟧ = " << der_term("a") << endl;
	cout << "der⟦" << e << "⟧ = " << der_term(e) << endl;
	cout << "Poly: " << der_intp(e) << endl;
	ArgTerm<Template::Sym> x = Smt::Exp(1);
	x *= "foo";
	cout << x << endl;
	auto mat2b = Template::Deriver(MAT2B,z3,false,INIT&DEBUG);
	mat2b.extend_sig(sig,{});
	auto mat_intp = mat2b.derive(tuple_algebra<Range,Poly>({Range::POS,Range::POS}));
	auto gx = Exp("g","x");
	cout << "mat⟦" << gx << "⟧ = " << mat_intp(gx) << endl;
	auto fxy = Exp("f","x","y");
	auto mfxy = mat_intp(fxy);
	cout << "mat⟦" << fxy << "⟧ = " << mfxy << endl;
	mfxy.memoize(z3);
	auto xi = mat_intp(Exp("x"));
	xi.memoize(z3);
	cout << "(<=? " << fxy << " x) : " << smt_order(z3,mfxy,xi) << endl;
}