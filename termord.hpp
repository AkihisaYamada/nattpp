#ifndef TERMORD_HPP_
#define TERMORD_HPP_

#include"trs.hpp"
#include"template.hpp"

struct TermOrder {
	virtual ~TermOrder() = default;// to be able to make pointer of TermOrder 
	virtual int log() = 0;
	virtual void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) = 0;
	virtual Smt::Solver& solver() = 0;
	virtual std::ostream& print_extra( std::ostream& os ) = 0;
	virtual std::ostream& print_name( std::ostream& os ) = 0;
	virtual std::ostream& print_sym_info( std::ostream& os, std::string const& f ) = 0;
	virtual Smt::Compare order( Exp const& l, Exp const& r ) = 0;
	virtual Smt::Compare co_order( Exp const& s, Exp const& t ) = 0;
	virtual Smt::Exp gt_if( Exp const& l, Exp const& r, Exp const& t ) {
		throw Error("#term-order","\"unsupported gt_if\"");
	}
	virtual Smt::Exp co_ge( Exp const& s, Exp const& t ) = 0;
	virtual Smt::Exp mono() = 0;
	/** collapsing: f(...x_i...) = x_i for some i */
	virtual Smt::Exp fun_triv( std::string const& f ) = 0;
	/** inflationary: f(...x_i...) >= x_i */
	virtual Smt::Exp arg_infl( std::string const& f, uint16_t i ) = 0;
	/** used: f(...x_i...) depends on x_i */
	virtual Smt::Exp arg_used( std::string const& f, uint16_t i ) = 0;
	virtual void extend_sig( Trs::Sig const& sig, Set<std::string> const& heuristic ) {
		for( auto const& [f,rank] : sig ) {
			extend_sig(f,rank,heuristic.contains(f));
		}
	}
	Printable print_name() & {
		return Printable([&]( std::ostream& os )->std::ostream&{
			return print_name(os);
		});
	}
	Printable print_extra() & {
		return Printable([&]( std::ostream& os )->std::ostream&{
			return print_extra(os);
		});
	}
	Printable print_sym_info( std::string const& f ) {
		return Printable([&]( std::ostream& os )->std::ostream&{
			return print_sym_info(os,f);
		});
	}
	virtual std::ostream& print( std::ostream& os, Trs::Sig const& sig ) {
		os << '(' << print_name();
		for( auto [f,rank] : sig ) {
			os << "\n    (" << f << print_sym_info(f) << ')';
		}
		return os << print_extra() << ')';
	}
	Printable print( Trs::Sig const& sig ) & {
		return Printable([&]( std::ostream& os )->std::ostream&{
			return print(os,sig);
		});
	}

	static void test();
	static int log_of( Exp const& exp );
	static std::unique_ptr<TermOrder> make(
		Exp const& x,
		Smt::Solver&& smt,
		int default_log
	);
};

struct MemoizedTermOrder : TermOrder {
protected:
	OrdMap<std::pair<Exp,Exp>,Smt::Compare> _order_cache;
	OrdMap<std::pair<Exp,Exp>,Smt::Compare> _co_order_cache;
	virtual Smt::Compare order_inner( Exp const& l, Exp const& r ) = 0;
	virtual Smt::Compare co_order_inner( Exp const& s, Exp const& t ) = 0;
public:
	Smt::Compare order( Exp const& l, Exp const& r ) override {
		if( auto const& cache = _order_cache.gets({l,r}) ) {
			return *cache;
		}
		auto ret = solver().let(order_inner(l,r));
		if( log() & PAIR ) {
			std::cerr << "; " << print_name() << ": (>=? " << l << ' ' << r << ") := " << ret << std::endl;
		}
		_order_cache.emplace(std::pair{l,r},ret);
		return ret;
	}
	Smt::Compare co_order( Exp const& s, Exp const& t ) override {
		if( auto const& cache = _co_order_cache.gets({s,t}) ) {
			return *cache;
		}
		auto ret = solver().let(co_order_inner(s,t));
		if( log() & PAIR ) {
			std::cerr << "; " << print_name() << ": (>< " << s << ' ' << t << ") := " << ret << std::endl;
		}
		_co_order_cache.emplace(std::pair{s,t},ret);
		return ret;
	}
	static std::unique_ptr<MemoizedTermOrder> make_unique( std::unique_ptr<TermOrder>&& ref );
private:
	struct _Wrapper;
};

struct MemoizedTermOrder::_Wrapper final : MemoizedTermOrder {
private:
	std::unique_ptr<TermOrder> _ref;
public:
	_Wrapper( std::unique_ptr<TermOrder>&& ref ) : _ref(std::move(ref)) {}
	Smt::Compare order_inner( Exp const& l, Exp const& r ) override {
		return _ref->order(l,r);
	}
	Smt::Compare co_order_inner( Exp const& s, Exp const& t ) override {
		return _ref->co_order(s,t);
	}
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override {
		return _ref->co_ge(s,t);
	}
	int log() override { return _ref->log(); }
	Smt::Solver& solver() override { return _ref->solver(); }
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override {
		_ref->extend_sig(f,rank,heuristic);
	}
	std::ostream& print_name( std::ostream& os ) override { return _ref->print_name(os); }
	std::ostream& print_extra( std::ostream& os ) override { return _ref->print_extra(os); }
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override { return _ref->print_sym_info(os,f); }
	Smt::Exp mono() override { return _ref->mono(); }
	Smt::Exp fun_triv( std::string const& f ) override { return _ref->fun_triv(f); }
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override { return _ref->arg_infl(f,i); }
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override { return _ref->arg_used(f,i); }
};

struct TrsOrder : TermOrder {
	virtual Smt::Compare rule_order( ruleId i ) = 0;
	virtual Smt::Exp edge_co_ge( ruleId i, ruleId j ) = 0;
	virtual Smt::Exp orient_by_edge( ruleId i, ruleId j ) = 0;
	static std::unique_ptr<TrsOrder> make( Trs const& trs, std::unique_ptr<TermOrder>&& );
	static std::unique_ptr<TrsOrder> make( Trs&& trs, std::unique_ptr<TermOrder>&& ) = delete;
	Trs const& trs;
	TrsOrder( Trs const& trs ) : trs(trs) {}
	TrsOrder( Trs&& ) = delete;
private:
	struct _Wrapper;
};
struct TrsOrder::_Wrapper final : TrsOrder {
private:
	std::unique_ptr<TermOrder> _ref;
	Map<ruleId,Smt::Compare> _rule_order_cache;
	Map<ruleId,Map<ruleId,Smt::Exp>> _edge_co_ge_cache;
	Map<ruleId,Map<ruleId,Smt::Exp>> _bound_edge_cache;
public:
	_Wrapper( Trs const& trs, std::unique_ptr<TermOrder>&& ref ) : TrsOrder(trs), _ref(std::move(ref)) {}
	Smt::Compare rule_order( ruleId i ) override;
	Smt::Exp edge_co_ge( ruleId i, ruleId j ) override;
	Smt::Exp orient_by_edge( ruleId i, ruleId j ) override;
	int log() override { return _ref->log(); }
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override {
		_ref->extend_sig(f,rank,heuristic);
	}
	Smt::Solver& solver() override { return _ref->solver(); }
	std::ostream& print_name( std::ostream& os ) override { return _ref->print_name(os); }
	std::ostream& print_extra( std::ostream& os ) override { return _ref->print_extra(os); }
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override { return _ref->print_sym_info(os,f); }
	Smt::Compare order( Exp const& l, Exp const& r ) override { return _ref->order(l,r); }
	Smt::Compare co_order( Exp const& s, Exp const& t ) override { return _ref->co_order(s,t); }
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override { return _ref->co_ge(s,t); }
	Smt::Exp mono() override { return _ref->mono(); }
	Smt::Exp fun_triv( std::string const& f ) override { return _ref->fun_triv(f); }
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override { return _ref->arg_infl(f,i); }
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override { return _ref->arg_used(f,i); }
};

struct UsableRuleOrder : TrsOrder {
	virtual Smt::Exp term_used( Trs::Term const& t ) & = 0;
	virtual Smt::Exp rule_used( ruleId i ) & = 0;
	const bool uses_usable;
	UsableRuleOrder( Trs const& trs, bool uses_usable ) : TrsOrder(trs), uses_usable(uses_usable) {}
	UsableRuleOrder( Trs&& trs, bool uses_usable ) = delete;
	static std::unique_ptr<UsableRuleOrder> make( std::unique_ptr<TrsOrder>&& org, bool use );
private:
	struct _Wrapper;
	struct _Trivial;
};
struct UsableRuleOrder::_Wrapper final : UsableRuleOrder {
private:
	std::unique_ptr<TrsOrder> _ref;
	Map<ruleId,Smt::Exp> _usable_table;
public:
	_Wrapper( std::unique_ptr<TrsOrder> && org ) :
		UsableRuleOrder(org->trs,true), _ref(std::move(org)) {}
	Smt::Exp term_used( Trs::Term const& t ) & override;
	Smt::Exp rule_used( ruleId i ) & override;
	Smt::Compare rule_order( ruleId i ) override { return _ref->rule_order(i); }
	Smt::Exp edge_co_ge( ruleId i, ruleId j ) override { return _ref->edge_co_ge(i,j); }
	Smt::Exp orient_by_edge( ruleId i, ruleId j ) override { return _ref->orient_by_edge(i,j); }
	int log() override { return _ref->log(); }
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override {
		_ref->extend_sig(f,rank,heuristic);
	}
	Smt::Solver& solver() override { return _ref->solver(); }
	std::ostream& print_name( std::ostream& os ) override { return _ref->print_name(os); }
	std::ostream& print_extra( std::ostream& os ) override { return _ref->print_extra(os); }
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override { return _ref->print_sym_info(os,f); }
	Smt::Compare order( Exp const& l, Exp const& r ) override { return _ref->order(l,r); }
	Smt::Compare co_order( Exp const& s, Exp const& t ) override { return _ref->co_order(s,t); }
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override { return _ref->co_ge(s,t); }
	Smt::Exp mono() override { return _ref->mono(); }
	Smt::Exp fun_triv( std::string const& f ) override { return _ref->fun_triv(f); }
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override { return _ref->arg_infl(f,i); }
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override { return _ref->arg_used(f,i); }
};
struct UsableRuleOrder::_Trivial final : UsableRuleOrder {
private:
	std::unique_ptr<TrsOrder> _ref;
public:
	_Trivial( std::unique_ptr<TrsOrder> && org ) : UsableRuleOrder(org->trs,false), _ref(std::move(org)) {}
	Smt::Exp term_used( Trs::Term const& t ) & override {
		return true;
	}
	Smt::Exp rule_used( ruleId i ) & override {
		return true;
	}
	Smt::Compare rule_order( ruleId i ) override { return _ref->rule_order(i); }
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override { return _ref->co_ge(s,t); }
	Smt::Exp edge_co_ge( ruleId i, ruleId j ) override { return _ref->edge_co_ge(i,j); }
	Smt::Exp orient_by_edge( ruleId i, ruleId j ) override { return _ref->orient_by_edge(i,j); }
	int log() override { return _ref->log(); }
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override {
		_ref->extend_sig(f,rank,heuristic);
	}
	Smt::Solver& solver() override { return _ref->solver(); }
	std::ostream& print_name( std::ostream& os ) override { return _ref->print_name(os); }
	std::ostream& print_extra( std::ostream& os ) override { return _ref->print_extra(os); }
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override { return _ref->print_sym_info(os,f); }
	Smt::Compare order( Exp const& l, Exp const& r ) override { return _ref->order(l,r); }
	Smt::Compare co_order( Exp const& s, Exp const& t ) override { return _ref->co_order(s,t); }
	Smt::Exp mono() override { return _ref->mono(); }
	Smt::Exp fun_triv( std::string const& f ) override { return _ref->fun_triv(f); }
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override { return _ref->arg_infl(f,i); }
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override { return _ref->arg_used(f,i); }
};

struct TrivOrder final : UsableRuleOrder {
private:
	static inline const Trs _dummy_trs = {};
	Smt::Solver _solver;
public:
	TrivOrder( Smt::Solver&& sol ) : UsableRuleOrder(_dummy_trs,false), _solver(std::move(sol)) {}
	int log() override { return NONE; }
	void extend_sig( std::string const&, Trs::Rank const&, bool ) override {}
	void extend_sig( Trs::Sig const&, Set<std::string> const& ) override {}
	Smt::Solver& solver() override { return _solver; }
	Smt::Compare order( Exp const& l, Exp const& r ) override { return {true,false}; }
	Smt::Compare co_order( Exp const& s, Exp const& t ) override { return {true,false}; }
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override { return false; }
	std::ostream& print_name( std::ostream& os ) override { return os << "trivial-order"; }
	std::ostream& print_extra( std::ostream& os ) override { return os; }
	std::ostream& print_sym_info( std::ostream& os, std::string const& sig ) override { return os; }
	Smt::Exp mono() override { return true; }
	Smt::Exp fun_triv( std::string const& f ) override { return true; }
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override { return true; }
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override { return true; }
	Smt::Compare rule_order( ruleId ) override { return {true,false}; }
	Smt::Exp edge_co_ge( ruleId, ruleId ) override { return false; }
	Smt::Exp orient_by_edge( ruleId, ruleId ) override { return false; }
	Smt::Exp term_used( Trs::Term const& ) & override { return true; }
	Smt::Exp rule_used( ruleId ) & override { return true; }
};

template<typename A>
struct DerivedTermOrder final : MemoizedTermOrder {
	using Comparer = std::move_only_function<Smt::Compare(Smt::Solver&,A const&,A const&) const>;
private:
	Smt::Solver _solver;
	OrdMap<Trs::Term,A> _evals;
	Exp _name;
	Opt<Exp> _carrier;
	Opt<Exp> _ord;
	int _log;
	Algebra<std::string,A> const _intp;
	Comparer const _order, _co_order;
public:
	Template::Deriver deriver;
	struct Params {
		Exp name;
		Opt<Exp> carrier;
		Opt<Exp> ord;
		Comparer order = []( Smt::Solver& solver, A const& x, A const& y ){ return smt_order(solver,x,y); };
		Comparer co_order = []( Smt::Solver& solver, A const& x, A const& y ){ return smt_co_order(solver,x,y); };
		Exp temp;
		Smt::Solver solver;
		Smt::Exp mono = false;
		int log;
	};
	template<typename I>
	DerivedTermOrder( I&& base, Params&& p ) :
		_solver(std::move(p.solver)),
		_name(std::move(p.name)),
		_carrier(std::move(p.carrier)),
		_ord(std::move(p.ord)),
		_log(p.log),
		deriver(std::move(p.temp),_solver,std::move(p.mono),p.log),
		_intp(deriver.derive(std::forward<I>(base))),
		_order(std::move(p.order)),
		_co_order(std::move(p.co_order)) {
	}
	static std::unique_ptr<DerivedTermOrder> make_unique( Algebra<Template::Sym,A>const& base, Params&& p ) {
		return std::make_unique<DerivedTermOrder>(base,std::move(p));
	}
	static std::unique_ptr<DerivedTermOrder> make_unique( Algebra<Template::Sym,A>&& base, Params&& p ) {
		return std::make_unique<DerivedTermOrder>(std::move(base),std::move(p));
	}
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override {
		deriver.extend_sig(f,rank,heuristic);
		if( _log & DEBUG ) std::cerr << "; template " << f << ": " << *deriver.find(f) << std::endl;
	}
	A& intp( Trs::Term const& s ) & {
		return _evals.gets(s) | [&]->A&{
			auto [ret,fl] = _evals.emplace(s,_intp(s));
			ret.memoize(_solver);
			return ret;
		};
	}
	Smt::Compare order_inner( Exp const& l, Exp const& r ) override {
		A const& li = intp(l), ri = intp(r);
		if( _log & PAIR ) {
			std::cerr << "; (>=? " << l << ' ' << r << ")\n;   " << li << "\n;   " << ri << std::endl;
		}
		return _order(_solver,li,ri);
	}
	Smt::Compare co_order_inner( Exp const& s, Exp const& t ) override {
		A const& si = intp(s), ti = intp(t);
		if( _log & SEP ) {
			std::cerr << "; (< " << s << ' ' << t << ")\n;   " << si << "\n;   " << ti << std::endl;
		}
		return _co_order(_solver,si,ti);
	}
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override {
		A const& si = intp(s), ti = intp(t);
		if( _log & SEP ) {
			std::cerr << "; (< " << s << ' ' << t << ")\n;   " << si << "\n;   " << ti << std::endl;
		}
		return smt_co_ge(_solver,si,ti);
	}
	Smt::Exp gt_if( Exp const& l, Exp const& r, Exp const& t ) override {
		auto const& [f,rs] = r.ref();
		auto const& [g,ts] = t.ref();
		if( f != g || rs.size() != ts.size() ) {
assert(false);
			return true;// edge is trivially infeasible
		}
		Smt::Exp ret = false;
		A& la = intp(l), ra = intp(r);
		for( uint i = 0; i < rs.size(); i++ ) {
			if( log() & SEP ) {
				std::cerr << "; (orient_by_edge_arg " << i << " (=> (>= "
					<< rs[i] << ' ' << ts[i] << ") (> " << l << ' ' << r << ")))" << std::endl;
			}
			A& ti = intp(ts[i]), ri = intp(rs[i]);
			ret = ret || arg_used(f,i) && smt_gt_cond(la,ra,ri,ti);
		}
		return ret;
//		auto sort = solver().logic().base_sort();
//		return solver().expand(la.vars().quantify(sort, cond.imp(la.gt_exp(ra))));
	}
	std::ostream& print_extra( std::ostream& os ) override {
		_carrier >>= [&]( auto const& e ){ os << "\n    :carrier " << e << std::flush; };
		_ord >>= [&]( auto const& e ){ os << "\n    :order " << e << std::flush; };
		return os;
	}
	std::ostream& print_name( std::ostream& os ) override {
		return os << _name;
	};
	Smt::Solver& solver() override { return _solver; }
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override {
		return os << " :intp " << Template::instantiator(solver())(*deriver.find(f));
	}
	int log() override { return _log; }
	Smt::Exp mono() override { return deriver.mono; }
	Smt::Exp fun_triv( std::string const& f ) override {
		return ASSERTED(deriver.sig.gets(f))->triv;
	}
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override {
		return ASSERTED(deriver.sig.gets(f))->args[i].infl;
	}
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override {
		return ASSERTED(deriver.sig.gets(f))->args[i].used;
	}
};

struct PathOrder final : MemoizedTermOrder {
	enum class Collapse {
		NONE, AUTO, FORCE,
	};
	struct Status {
		struct Straight {};
		struct Mapped {
			uint16_t post_arity;
			Collapse collapse;
		};
	private:
		Sum<Straight,Mapped> _sum;
	public:
		Status( Straight const& ) : _sum(Straight()) {}
		Status( Mapped b ) : _sum(b) {}
		bool is_straight() { return (bool)_sum.gets<Straight>(); }
		Opt<Mapped> mapped() {
			return _sum.gets<Mapped>();
		}
	};
	using StatusFun = std::function<Status( std::string const&, Trs::Rank const& )>;
	static StatusFun status_fun_of( Exp const& );
private:
	struct _SymInfo {
		uint16_t arity;
		Status status;
		Smt::Exp prec, collapse, empty;
		std::function<Smt::Exp(uint16_t,uint16_t)> map;// map(i,k) i-th argument is mapped to k-th place
		std::function<Smt::Exp(uint16_t)> mapped;// mapped(i) if the i-th argument is mapped to some place
		std::function<Smt::Exp(uint16_t)> occupied;// occupied(k) if some argument is mapped to k-th place
		std::function<Smt::Exp(uint16_t)> used;// flags if the corresponding argument is used
	};
	std::unique_ptr<TermOrder> _weight;
	Map<std::string,_SymInfo> _info;
	Smt::Exp _mono;// strict monotonicity flag
	int _log;
	StatusFun _status;
	using _TermComp = std::function<Smt::Compare(Exp const&,Exp const&)>;
	using _SymComp = std::function<Smt::Compare(_SymInfo const&,_SymInfo const&)>;
	Smt::Compare _compare_sub( _TermComp const& comp_sub, _TermComp const& weight, _SymComp const& prec, Exp const& l, Exp const& r );
	Smt::Compare _prec_compare( _SymInfo const& lf, _SymInfo const& rf ) {
		return { lf.prec.ge(rf.prec), lf.prec.gt(rf.prec) };
	}
	Smt::Compare _prec_co_order( _SymInfo const& lf, _SymInfo const& rf ) {
		return { !lf.prec.lt(rf.prec), !lf.prec.le(rf.prec) };
	}
public:
	PathOrder(
		std::unique_ptr<TermOrder>&& weight,
		StatusFun&& status,
		int log_
	);
	void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) override;
	std::ostream& print_name( std::ostream& os ) override {
		return os << "path-order " << _weight->print_name();
	}
	std::ostream& print_extra( std::ostream& os ) override {
		return os << _weight->print_extra();
	}
	std::ostream& print_sym_info( std::ostream& os, std::string const& f ) override;
	Smt::Solver& solver() override {
		return _weight->solver();
	}
	Smt::Compare order_inner( Exp const& l, Exp const& r ) override {
		return _compare_sub(
			[&]( Exp const& l, Exp const& r ){ return order(l,r); },
			[&]( Exp const& l, Exp const& r ){ return _weight->order(l,r); },
			[&]( _SymInfo const& l, _SymInfo const& r ){ return _prec_compare(l,r); },
			l,r
		);
	}
	Smt::Compare co_order_inner( Exp const& l, Exp const& r ) override {
		return _compare_sub(
			[&]( Exp const& l, Exp const& r ){ return co_order(l,r); },
			[&]( Exp const& l, Exp const& r ){ return _weight->co_order(l,r); },
			[&]( _SymInfo const& l, _SymInfo const& r ){ return _prec_co_order(l,r); },
			l,r
		);
	}
	Smt::Exp co_ge( Exp const& s, Exp const& t ) override {
		auto co = co_order(t,s);
		return co.ge && co.str;
	}
	int log() override { return _log; }
	Smt::Exp mono() override { return _mono; }
	Smt::Exp fun_triv( std::string const& f ) override {
		return ASSERTED(_info.gets(f))->collapse;
	}
	Smt::Exp arg_infl( std::string const& f, uint16_t i ) override {
		return ASSERTED(_info.gets(f))->mapped(i);
	}
	Smt::Exp arg_used( std::string const& f, uint16_t i ) override {
		return ASSERTED(_info.gets(f))->used(i);
	}
};

extern Exp const SUM_SPEC, LPO_SPEC, LPO3_SPEC;

template<typename F, typename I>
Smt::Compare lex_order( F const& comp, I const& lit, I const& lend, I const& rit, I const& rend ) {
	if( lit == lend ) {// lhs is empty
		if( rit == rend ) return {true,false};// rhs is also empty
		return {false,true};// rhs is longer
	}
	if( rit == rend ) return {true,true};// lhs is longer: >= is enough for >
	auto const& [ge,nle] = comp(*lit,*rit);
	auto const& [rest_ge,rest_nle] = lex_order(comp,lit+1,lend,rit+1,rend);
	return {ge && (nle || rest_ge), nle || rest_nle};
}
template<typename F, typename C>
Smt::Compare lex_order( F const& comp, C const& ls, C const& rs ) {
	return lex_order(comp,ls.begin(),ls.end(),rs.begin(),rs.end());
}

template<typename F, typename T>
Smt::Compare mapped_lex_order(
	Smt::Solver& solver,
	F const& comp,
	std::function<Smt::Exp(uint16_t)> const& locc,// occupancy of post-positions. locc(i+1) => loc(i) is assumed 
	std::function<Smt::Exp(uint16_t)> const& rocc,
	std::function<Smt::Exp(uint16_t,uint16_t)> const& lmap,
	std::function<Smt::Exp(uint16_t,uint16_t)> const& rmap,
	std::vector<T> const& ls,
	std::vector<T> const& rs,
	uint16_t k = 0
) {
	auto lin = ls.size();
	auto rin = rs.size();
	auto const& locck = locc(k);
	auto const& rocck = rocc(k);
	if( locck == false ) {// lhs has no more post arguments
		return { !rocck, false };// ge iff rhs is empty, and never strict
	}
	if( rocck == false ) {// rhs has no more post arguments
		return {true,locck};// always ge, and strict if lhs is nonempty
	}
	auto k_ge =// if rhs survives, lhs must cover it
		Smt::Exp::conj( 0, rin, [&]( uint16_t const& j ){
			return rmap(j,k) >>=
				Smt::Exp::disj( 0, lin, [&]( uint16_t const& i ){// [l] >= [r]
					return lmap(i,k) && comp(ls[i],rs[j]).ge;
				} );
		} );
	auto k_str = solver.let( Smt::BOOL,
		Smt::Exp::disj( 0, lin, [&]( uint16_t const& i ){
			return lmap(i,k) && Smt::Exp::conj( 0, rin, [&]( uint16_t const& j ){// notice: [l] > []
				return rmap(j,k) >>= comp(ls[i],rs[j]).str;
			} );
		} )
	);
	auto [rest_ge,rest_str] = mapped_lex_order(solver,comp,locc,rocc,lmap,rmap,ls,rs,k+1);
	return {
		k_ge && (k_str || rest_ge),// l_0,l_1... ≥ r_0,r_1... <==> l_0 ≥ r_0 && (l_0 ≠ r_0 || l_1... ≥ r_1...)
		k_str || rest_str
	};
}

template<typename F, typename T>
Smt::Exp mapped_lex_separate(
	Smt::Solver& solver,
	F const& sep,
	std::function<Smt::Exp(uint16_t)> const& locc,// occupancy of post-positions. locc(i+1) => loc(i) is assumed 
	std::function<Smt::Exp(uint16_t)> const& rocc,
	std::function<Smt::Exp(uint16_t,uint16_t)> const& lmap,
	std::function<Smt::Exp(uint16_t,uint16_t)> const& rmap,
	std::vector<T> const& ls,
	std::vector<T> const& rs,
	uint16_t k = 0
) {
	auto lin = ls.size();
	auto rin = rs.size();
	auto const& locck = locc(k);
	auto const& rocck = rocc(k);
	if( locck == false ) {// lhs has no more post arguments
		return rocck;// separated iff rhs survives
	}
	if( rocck == false ) {// rhs has no more post arguments
		return locck;// separated iff lhs survives
	}
	auto k_sep = solver.let( Smt::BOOL,
		Smt::Exp::disj( 0, lin, [&]( uint16_t const& i ){
			return lmap(i,k) && Smt::Exp::conj( 0, rin, [&]( uint16_t const& j ){// notice: [l] > []
				return rmap(j,k) >>= sep(ls[i],rs[j]);
			} );
		} )
	);
	return k_sep || mapped_lex_separate(solver,sep,locc,rocc,lmap,rmap,ls,rs,k+1);
}

#endif
