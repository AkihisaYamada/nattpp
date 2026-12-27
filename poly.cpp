#include"poly.hpp"

using namespace std;

ostream& operator<<( ostream& os, Range const& r ) {
	switch( r ) {
		case Range::POS: return os << " :range >=0";
		case Range::NEG: return os << " :range <=0";
		case Range::FULL: return os;
		default: assert(false);
	}
}

ostream& operator<<( ostream& os, Poly::Var const& v ) {
	return os << "(var " << (string)v << v.range << ')';
}

ostream& operator<<( ostream& os, Poly::VarProd const& vs ) {
	os << "(vars"; 
	for( auto const& var : vs.vars() ) {
		os << ' ' << (string)var;
	}
	return os << vs.range() << ')';
}

static ostream& put_monom( ostream& os, pair<Poly::VarProd,Smt::PreExp> const& m ) {
	auto const& [vs,c] = m;
	if( vs.range() == Range::NONE ) return os << c;
	if( c == 1 ) {
		return os << m.first;
	}
	return os << "(* " << c << ' ' << m.first << ')';
}

Smt::PreExp Poly::VarProd::as_smt() const {
	Smt::PreExp ret = 1;
	for( auto const& var : _vars ) {
		ret *= Smt::Local(var);
	}
	return ret;
}
Smt::PreExp Poly::as_smt() & {
	if( !_as_smt ) {
		Smt::PreExp ret = 0;
		for( auto const& [vars,coeff] : _monoms ) {
			ret += vars.as_smt() * coeff;
		}
		_as_smt = {std::move(ret)};
	}
	return *_as_smt;
}

ostream& operator<<( ostream& os, Poly const& p ) {
	auto const& map = p.monoms();
	auto const& n = map.size();
	if( n == 0 ) return os << '0';
	auto it = map.begin();
	if( n == 1 ) return put_monom(os,*it);
	auto const& end = map.end();
	os << "(+";
	for( ; it != end; it++ ) {
		put_monom( os << ' ', *it );
	}
	return os << ')';
}
std::ostream& operator<<( std::ostream& os, MPoly const& p ) {
	switch( p.cands().size() ) {
	case 0: return os << "-inf";
	case 1: return os << p.cands()[0];
	}
	os << "(join";
	for( auto const& x : p.cands() ) {
		os << ' ' << x;
	}
	return os << ')';
}

Poly operator+( Poly const& p1, Poly const& p2 ) {
	Poly ret;
	iter2(p1.monoms(),p2.monoms(),
		[&]( auto it1, auto it2 ){ ret.set_coeff( it1->first, it1->second + it2->second ); },
		[&]( auto it1 ){ ret.set_coeff( it1->first, it1->second ); },
		[&]( auto it2 ){ ret.set_coeff( it2->first, it2->second ); }
	);
	return ret;
}
Poly& operator+=( Poly& p1, Poly const& p2 ) {
	iter2(p1.monoms(),p2.monoms(),
		[&]( auto it1, auto it2 ){ it1->second += it2->second; },
		[&]( auto it1 ){},
		[&]( auto it2 ){ p1.set_coeff( it2->first, it2->second ); }
	);
	return p1;
}
Poly operator-( Poly const& p1, Poly const& p2 ) {
	Poly ret;
	iter2(p1.monoms(),p2.monoms(),
		[&]( auto it1, auto it2 ){ ret.set_coeff( it1->first, it1->second - it2->second ); },
		[&]( auto it1 ){ ret.set_coeff( it1->first, it1->second ); },
		[&]( auto it2 ){ ret.set_coeff( it2->first, it2->second ); }
	);
	return ret;
}

Poly ite( Poly const& i, Poly const& p1, Poly const& p2 ) {
	assert( i._monoms.size() == 1 );
	Smt::PreExp ie = i._monoms.gets({}) | [&]{ throw Error("#poly:ite"); };
	Poly ret;
	iter2(p1._monoms,p2._monoms,
		[&]( auto it1, auto it2 ){ ret.set_coeff( it1->first, Smt::ite(ie,it1->second,it2->second) ); },
		[&]( auto it1 ){ ret.set_coeff( it1->first, Smt::ite(ie,it1->second,0) ); },
		[&]( auto it2 ){ ret.set_coeff( it2->first, Smt::ite(ie,0,it2->second) ); }
	);
	return ret;
}
template<>
Smt::Exp smt_eq( Poly const& p1, Poly const& p2 ) {
	Smt::Exp ret = true;
	iter2(p1.monoms(),p2.monoms(),[&]( auto it1, auto it2 ){// e1 * vars == e2 * vars
		ret = ret && it1->second.as_post().eq(it2->second.as_post());
	},[&]( auto it1 ){// e1 * vars == 0
		ret = ret && it1->second.as_post().eq(0);
	},[&]( auto it2 ){// 0 >= e2 * vars
		ret = ret && Smt::Exp(0).eq(it2->second.as_post());
	});
	return ret;
}
static Smt::Exp order_sub( Poly const& p1, Poly const& p2 ) {
	Smt::Exp ge = true;
	iter2(p1.monoms(),p2.monoms(),[&]( auto it1, auto it2 ){// e1 * vars >= e2 * vars
		auto const& e1 = it1->second.as_post();
		auto const& e2 = it2->second.as_post();
		switch( it1->first.range() ) {// range of vars
			case Range::NONE: return;// constant part should be handled by ge/gt
			case Range::POS: ge = ge && e1.ge(e2); return;
			case Range::NEG: ge = ge && e1.le(e2); return;
			case Range::FULL: ge = ge && e1.eq(e2); return;
		}
	},[&]( auto it1 ){// e1 * vars >= 0
		auto const& e1 = it1->second.as_post();
		switch( it1->first.range() ) {
			case Range::NONE: return;
			case Range::POS: ge = ge && e1.ge(0); return;
			case Range::NEG: ge = ge && e1.le(0); return;
			case Range::FULL: ge = ge && e1.eq(0); return;
		}
	},[&]( auto it2 ){// 0 >= e2 * vars
		auto const& e2 = it2->second.as_post();
		switch( it2->first.range() ) {
			case Range::NONE: return;
			case Range::POS: ge = ge && Smt::Exp(0).ge(e2); return;
			case Range::NEG: ge = ge && Smt::Exp(0).le(e2); return;
			case Range::FULL: ge = ge && Smt::Exp(0).eq(e2); return;
		}
	});
	return ge;
}
template<>
Smt::Exp smt_ge( Poly const& x, Poly const& y ) {
	return order_sub(x,y) && x[{}].as_post().ge(y[{}].as_post());
}
template<>
Smt::Exp smt_gt( Poly const& x, Poly const& y ) {
	return order_sub(x,y) && x[{}].as_post().gt(y[{}].as_post());
}
template<>
Smt::Compare smt_order( Poly const& x, Poly const& y ) {
	auto const& xc = x[{}].as_post();
	auto const& yc = y[{}].as_post();
	return { order_sub(x,y) && xc.ge(yc), xc.gt(yc) };
}
Smt::Exp Poly::bounded_below() const {
	Smt::Exp ret = true;
	for( auto const& [v,c] : _monoms ) {
		auto const& ce = c.as_post();
		switch( v.range() ) {
			case Range::POS: ret = ret && ce.ge(0); break;
			case Range::NEG: ret = ret && ce.le(0); break;
			case Range::FULL: ret = ret && ce.eq(0); break;
			case Range::NONE: break;
		}
	}
	return ret;
}
Smt::Exp Poly::bounded_above() const {
	Smt::Exp ret = true;
	for( auto const& [v,c] : _monoms ) {
		auto const& ce = c.as_post();
		switch( v.range() ) {
			case Range::POS: ret = ret && ce.le(0); break;
			case Range::NEG: ret = ret && ce.ge(0); break;
			case Range::FULL: ret = ret && ce.eq(0); break;
			case Range::NONE: break;
		}
	}
	return ret;
}

Smt::Exp smt_gt_cond( Poly const& x, Poly const& y, Poly const& s, Poly const& t ) {
	return y.bounded_above() && [&]{
		return t.bounded_below() && [&]{
			auto const& yc = y[{}].as_post(), sc = s[{}].as_post(), tc = t[{}].as_post();
			if( s.is_const() ) return !sc.ge(tc);
			return order_sub(x,s) && (x[{}].as_post() + tc).gt(yc + sc);
		};
	};
}

ostream& operator<<( ostream& os, Poly::Sig const& f ) {
	if( f.gets<Poly::Add>() ) {
		return os << '+';
	}
	if( f.gets<Poly::Mul>() ) {
		return os << '*';
	}
	if( auto var = f.gets<Poly::Var>() ) {
		return os << *var;
	}
	if( auto cond = f.gets<Poly::Cond>() ) {
		return os << "(#ite " << cond->exp << ')';
	}
	if( auto e = f.gets<Smt::PreExp>() ) {
		return os << *e;
	}
	assert(false);
}

Algebra<Template::Sym,Poly> Poly::algebra_of_range( Range ran ) {
	return [ran]( Template::Sym const& f, std::vector<Poly> const& args )->Poly {
		if( auto const& smt = f.is_smt() ) return *smt;
		if( auto const& sym = f.is_fun() ) {
			if( sym->name == Smt::ADD ) return sum(args);
			if( sym->name == Smt::SUB ) {
				if( args.size() != 1 ) throw Error("#poly-algebra","\"minus requires exactly one arg\"");
				return -args[0];
			}
			if( sym->name == Smt::MUL ) return prod(args);
			if( sym->name == Smt::ITE ) {
				assert( args.size() == 3 );
				return ite(args[0],args[1],args[2]);
			}
			throw Error("#poly","\"unknown fun\"",sym->name);
		}
		if( ran != Range::NONE ) {
			if( auto const& var = f.is_var() ) return Var(*var,ran);
		}
		assert(false);
	};
}
Algebra<Template::Sym,Poly> const Poly::ALGEBRA = algebra_of_range(Range::NONE);
Algebra<Template::Sym,Poly> const Poly::POS_ALGEBRA = algebra_of_range(Range::POS);

Algebra<Template::Sym,MPoly> MPoly::algebra_of_range( Range ran ) {
	return [ran]( Template::Sym const& f, std::vector<MPoly> const& args )->MPoly {
		if( auto const& smt = f.is_smt() ) return *smt;
		if( auto const& sym = f.is_fun() ) {
			if( sym->name == Smt::ADD ) return sum(args);
			if( sym->name == Smt::SUB ) {
				if( args.size() != 1 ) throw Error("#mpoly-algebra","\"minus requires exactly one arg\"");
				return -args[0];
			}
			if( sym->name == Smt::MUL ) return prod(args);
			if( sym->name == Smt::ITE ) {
				assert( args.size() == 3 );
				return ite(args[0],args[1],args[2]);
			} 
			if( sym->name == Smt::MAX ) {
				return chain(MPoly(),(MPoly&(*)(MPoly&,MPoly const&))max_eq,args);
			}
			throw Error("#mpoly","\"unknown fun\"",sym->name);
		}
		if( ran != Range::NONE ) {
			if( auto const& var = f.is_var() ) return Poly::Var(*var,ran);
		}
		throw Error("#mpoly","\"variable range unspecified\"");
	};
}
Algebra<Template::Sym,MPoly> const MPoly::ALGEBRA = algebra_of_range(Range::NONE);
Algebra<Template::Sym,MPoly> const MPoly::POS_ALGEBRA = algebra_of_range(Range::POS);

template<>
Smt::Exp smt_ge( MPoly const& x, MPoly const& y ) {
	return Smt::Exp::conj( y.cands(), [&]( auto const& yp ){
		return Smt::Exp::disj( x.cands(), [&]( auto const& xp ){ return smt_ge(xp,yp); } );
	} );
}
template<>
Smt::Exp smt_co_ge( MPoly const& x, MPoly const& y ) {
	return Smt::Exp::conj( x.cands(), [&]( auto const& xp ){
		return Smt::Exp::disj( y.cands(), [&]( auto const& yp ){ return smt_co_ge(xp,yp); } );
	} );
}

template<>
Smt::Compare smt_order( Smt::Solver& solver, MPoly const& x, MPoly const& y ) {
	Smt::Exp ge_all = true, gt_all = true;
	for( auto const& yp : y.cands() ){
		Smt::Exp some_ge = false, some_gt = false;
		for( auto const& xp : x.cands() ){
			auto sub = solver.let(Smt::BOOL,order_sub(xp,yp));
			auto const& c1 = solver.expand(xp[{}]);
			auto const& c2 = solver.expand(yp[{}]);
			some_ge = some_ge || sub && smt_ge(c1,c2);
			some_gt = some_gt || sub && smt_gt(c1,c2);
		}
		ge_all = ge_all && some_ge;
		gt_all = gt_all && some_gt;
	}
	return {ge_all,gt_all};
}
template<>
Smt::Exp smt_gt_cond( MPoly const& x, MPoly const& y, MPoly const& s, MPoly const& t ) {
	// max s ≥ max t ⟹ max x > max y
	// (∀tp. ∃sp. sp ≥ tp) ⟹ ∀yp. ∃xp. xp > yp
	// ∀yp. ∃xp. (∀tp. ∃sp. sp ≥ tp) ⟹ xp > yp
	// ∀yp. ∃xp. ∃tp. (∃sp. sp ≥ tp) ⟹ xp > yp
	// ∀yp. ∃xp. ∃tp. ∀sp. sp ≥ tp ⟹ xp > yp
	// ∀yp. ∃xp. ∃tp. ∀sp. xp + tp > sp + yp (sufficient)
	return Smt::Exp::conj( y.cands(), [&]( auto const& yp ){
		return Smt::Exp::disj( x.cands(), [&]( auto const& xp ){
			Smt::Exp ret = smt_gt(xp,yp);// unconditional
			if( ret == true || !yp.is_const() ) { // give up using the condition
				return ret;
			}
			// if yp is constant yc, try to use the conditions
			auto const& yc = yp[{}].as_post();
			for( auto const& tp : t.cands() ) {
				// ∀sp. sp ≥ tp ⟹ xp > yp
				// if tp is bounded from below by tc, utilize it by
				// ∀sp. xp + tc > sp + yc
				ret = ret || tp.bounded_below() && [&]{
					auto const& tc = tp[{}].as_post();
					return Smt::Exp::conj( s.cands(), [&]( auto const& sp ){
						auto const& sc = sp[{}].as_post();
						if( sp.is_const() ) {// constant >= constant is useful only when it is false
							return !sc.ge(tc);
						}
						return order_sub(xp,sp) && (xp[{}].as_post() + tc).gt(yc + sc);
					} );
				};
			};
			return ret;
		} );
	} );
}

Smt::PreExp MPoly::ge_exp( MPoly& y ) & {
	Smt::PreExp ret = true;
	for( auto& yp : y._cands ) {
		Smt::PreExp d = false;
		for( auto& xp : _cands ) {
			d = d || xp.ge_exp(yp);
		}
		ret = ret && d;
	}
	return ret;
}
Smt::PreExp MPoly::gt_exp( MPoly& y ) & {
	Smt::PreExp ret = true;
	for( auto& yp : y._cands ) {
		Smt::PreExp d = false;
		for( auto& xp : _cands ) {
			d = d || xp.gt_exp(yp);
		}
		ret = ret && d;
	}
	return ret;
}

Range Range::of( std::string const& str ) {
	if( str == "full" ) return FULL;
	if( str == "pos" ) return POS;
	if( str == "neg" ) return NEG;
	throw Error("#syntax","\"unknown range\"",str);
}

Range Range::of( Exp const& exp ) {
	return of( exp.is_unapplied() | [&]{ throw Error("#range:of","\"bad range\"",exp); } );
}

int Poly::test() {
	cout << "=== Poly test ===" << endl;
	auto subst = Subst<string>{{"x",Exp{"g","y"}}};
	cout << subst(Exp{"f","x"}) << endl;
	auto subst2 = Subst<string>{{"x",Exp{"g","x"}}};
	cout << subst2(Exp{"f","x","x"}) << endl;
	auto z3 = Smt::z3(Smt::QF_LIA);
	auto c1 = z3.declare_const("c1",Smt::INT);
	auto c2 = z3.declare_const("c2",Smt::INT);
	auto wa = z3.declare_const("wa",Smt::INT);
	auto wb = z3.declare_const("wb",Smt::INT);
	auto hsubst = Deriver<string,Template::Sym>{
		{ "f", Term<Sum<Template::Sym,Arg>>(
			Template::Fun("+"),
			Term<Sum<Template::Sym,Arg>>(Template::Fun("*"),c1,Arg(0)),
			Term<Sum<Template::Sym,Arg>>(Template::Fun("*"),c2,Arg(1))
		)},
		{ "a", Term<Sum<Template::Sym,Arg>>(Template::Fun("+"),Arg(0),wa) },
		{ "b", Term<Sum<Template::Sym,Arg>>(Template::Fun("+"),Arg(0),wb) }
	};
	auto e = Exp{"f",Exp{"a","x"},Exp{"b","x"}};
	cout << "⟦" << e << "⟧ = " << hsubst.derive(TERM<Template::Sym>)(e) << endl;
	cout << hsubst.derive(MPoly::POS_ALGEBRA)(e) << endl;
	Poly x = Poly::Var("x",Range::POS);
	Poly y = Poly::Var("y",Range::NEG);
	auto c = z3.declare_const("c",Smt::INT);
	auto d = z3.declare_const("d",Smt::INT);
	Poly p = x * c + d, q = x * 5 + 3;
	cout << "Poly: " << p << " >= " << q << endl;
	auto ppre = p.as_smt();
	auto ppost = z3.expand(ppre);
	cout << "Smt exp: " << ppre << " --> " << ppost << endl;
	cout << "Smt order exp: " << p.vars().quantify(Smt::INT,ppost) << " --> " << z3.expand(p.as_smt()) << endl;
	p.memoize(z3);
	q.memoize(z3);
	cout << "Smt order: " << smt_ge(p,q) << endl;

	return 0;
}
