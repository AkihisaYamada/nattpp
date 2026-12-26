#ifndef DERIVER_HPP
#define DERIVER_HPP
#include"smt.hpp"
#include"trs.hpp"

/** SMT extended with custom functions.
 * @todo Consider moving features from smt.hpp
 */
struct Template {
	Template() = delete;
	struct Fun {
		std::string name;
	};
	struct Sym {
	private:
		using _Sum = Sum<std::string,Fun,Smt::PreExp>;
		_Sum _sum;
	public:
		template<typename... Args>
			requires std::is_constructible_v<_Sum,Args...>
		Sym( Args&&... args ) : _sum(std::forward<Args>(args)...) {}
		_Sum const& ref() const& { return _sum; }
		_Sum ref() && { return std::move(_sum); }
		Opt<std::string const&> is_var() const& {
			return _sum.gets<std::string>();
		}
		Opt<Fun const&> is_fun() const& {
			return _sum.gets<Fun>();
		}
		Opt<Smt::PreExp const&> is_smt() const& {
			return _sum.gets<Smt::PreExp>();
		}
	};
	struct Deriver : ::Deriver<std::string,Sym> {
	private:
		Deriver() = delete;
		Smt::Solver& _solver;
		Exp _template_exp;
//		std::function<Smt::PostExp(std::string const&, size_t)> const simp;
	public:
		int log;
		Smt::Exp const mono;
		struct ArgInfo {
			Smt::Exp infl, used;
		};
		struct FunInfo {
			Smt::Exp triv;
			std::vector<ArgInfo> args;
		};
		Map<std::string,FunInfo> sig;
		Deriver(
			Exp const& e,
			Smt::Solver& solver,
			Smt::Exp const& mono,
			int log
		) : _template_exp(e),
			_solver(solver),
			mono(mono),
			log(log) {}
		void extend_sig( std::string const& f, Trs::Rank const& rank, bool heuristic ) &;
		void extend_sig( Trs::Sig const& sig, Set<std::string> const& heuristic ) & {
			for( auto [f,rank] : sig ) {
				extend_sig(f,rank,heuristic.contains(f));
			}
		}
	private:
		Term<Sum<Sym,Arg>> _deriver_of(
			Exp const& exp,
			std::string const& f,
			Trs::Rank const& rank,
			Opt<uint16_t> pos,
			Smt::Exp const& used,
			FunInfo const& finfo,
			bool heuristic
		);
	};
	/** instantiate SMT expressions in templates via get_value */
	static Algebra<Sum<Sym,Arg>,ArgTerm<Sym>> instantiator( Smt::Solver& solver );

	static ::Exp const SUM, MONO_SUM, MONO_POLY2, SIMP_MAX, MAX, MAXSUM, IMAX, IMAXSUM,
		MAT2B, MAT2N, SUM_NEGSUM, IMAXSUM_NEGSUM, FULL_NEG;

	static inline Exp const USED = Exp("=>","_","#used");// non-zero coefficient implies used
	static Exp bool_constrain( Exp const& c );

	static void test();
};

ArgTerm<Template::Sym>& operator+=( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y );
ArgTerm<Template::Sym>& operator*=( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y );
ArgTerm<Template::Sym> ite(
	ArgTerm<Template::Sym> const& i,
	ArgTerm<Template::Sym> const& t,
	ArgTerm<Template::Sym> const& e
);
ArgTerm<Template::Sym>& max_eq( ArgTerm<Template::Sym>& x, ArgTerm<Template::Sym> const& y );

std::ostream& operator<<( std::ostream& os, Template::Sym const& sym );
#endif