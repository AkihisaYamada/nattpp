#ifndef PROBLEM_HPP_
#define PROBLEM_HPP_

#include<deque>
#include"trs.hpp"

struct Answer : Exp {
private:
	Answer() = delete;
	Answer( Exp const& other ) : Exp(other) {}
public:
	static Answer const YES, NO, MAYBE;
};

struct Problem : public Trs {
	enum class Answer {
		YES, NO, MAYBE
	};
	enum {
		TRS,
		SRS,
	} format;
	OrdSet<ruleId> rule_ids;// ids of original rules
	OrdSet<ruleId> dp_ids;// ids of dps
	Map<ruleId,Set<ruleId>> uses_map;// will be ready by make_dps
	Map<ruleId,Shared<Set<ruleId>>> dp_use_map;// will be ready by make_dps
	struct Component {
		Map<ruleId,Set<ruleId>> graph;
	};
	std::deque<Component> components;
	ruleId next_rule;
	enum {
		NONE = 0,
		SN,// termination
		DP,// DP problem
		SAT,// Satisfiability modulo rewriting
	} mode;
	std::set<std::pair<ruleId,std::string>> extra_var;
	std::set<ruleId> triv_rules;
private:
	Problem() = delete;
	Map<ruleId,Exp> _rename_cache;// renamed variant of lhss
public:
	Problem( std::istream& is );
	void insert_rule( Trs::Rule const& rule, ruleId rule_ind ) &;
	void insert_rule( Trs::Rule const& rule ) &;
	void erase_rule( ruleId rule_id ) & {
		Trs::erase_rule(rule_id);
		rule_ids.erase(rule_id);
	}
	void erase_dp( ruleId dp_id ) & {
		Trs::erase_rule(dp_id);
		dp_ids.erase(dp_id);
	}
	void make_dps( uint8_t edge_len ) &;
	bool decomp_sccs() &;
	void init_uses() &;
	std::ostream& print( std::ostream& os ) const &;
	bool reads_sym_decl( ::Reader& eis ) &;
	void read_rule_decl( ::Reader& eis, Trs::Reader& tis, bool main ) &;
	bool freeze( bool leftmost ) &;
	Exp get_renamed_lhs( ruleId i ) & {
		if( auto opt = _rename_cache.gets(i) ) return *opt;
		auto const& [l,r,w] = rules.gets(i) | [&]{ throw Error("#problem","rule not found",std::to_string(i)); };
		// register renamed the rhs of the source DP
		auto src = l.map( [&]( auto const& f ){ return sig.gets(f) ? f : std::string("_")+f; } );
		return _rename_cache.emplace(i,src).first;
	}
	static bool test();
};

inline std::ostream& operator<<( std::ostream& os, Problem const& prob ) {
	return prob.print(os);
}

#endif
