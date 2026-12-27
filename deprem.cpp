#include "deprem.hpp"

using namespace std;

bool order_some_rule(
	TrsOrder& order,
	Problem const& problem,
	std::function<void(std::vector<ruleId>&&)> f
) {
	auto& solver = order.solver();
	vector<pair<ruleId,Smt::Exp>> gts;
	Smt::Exp all_ge = true;
	for( ruleId i : problem.rule_ids ) {
		if( order.log() & RULE ) {
			cerr << "; for " << i << ": " << problem.rules.get(i) << endl;
		}
		auto const& [ge,gt] = order.rule_order(i);
		all_ge = all_ge && ge;
		gts.emplace_back(i,gt);
	}
	solver.push();
	solver.assert_( order.mono() && all_ge && Smt::Exp::disj(gts,[]( auto const& gt ){ return gt.second; }) );
	solver.check_sat();
	if( solver.result().is_sat() ) {
		std::vector<ruleId> ret;
		for( auto [i,gt] : gts ) {
			if( solver.get_value(gt) == Smt::TRUE ) {
				ret.push_back(i);
			}
		}
		f(std::move(ret));
		solver.pop();
		return true;
	}
	solver.pop();
	return false;
}

/** collect potential usable rules and returns the SMT formula asserting orientation of usable rules */
static std::pair<OrdSet<ruleId> const&, Smt::Exp> _contain_usables( OrdSet<ruleId>& usables_var, UsableRuleOrder& order, Problem const& p ) {
	Smt::Exp ret = true;
	if( order.uses_usable ) {
		for( auto const& [i,js] : p.components.front().graph ) {
			p.dp_use_map.gets(i) >>= [&]( auto const& us ){
				for( auto const& u : us.ref() ) {
					usables_var.emplace(u);
				}
			};
		}
		for( auto const& i : usables_var ) {
			auto const& [ge,str] = order.rule_order(i);
			ret = ret && ( order.rule_used(i) >>= ge );// if the rule is used, then it should be weakly oriented
		}
		return {usables_var,ret};
	} else {
		for( auto const& i : p.rule_ids ) {
			auto const& [ge,str] = order.rule_order(i);
			ret = ret && ge;
		}
		return {p.rule_ids,ret};
	}
}

bool order_some_dp(
	UsableRuleOrder& order,
	Problem const& p,
	std::function<void(std::vector<ruleId>&&,std::vector<ruleId>&&)> const& callback
) {
	auto& solver = order.solver();
	auto& component = p.components.front();
	OrdSet<ruleId> usables_var;
	auto const [usables,contain_usables] = _contain_usables(usables_var,order,p);
	Smt::Exp orient_some_dp = false, contain_dps = true;
	std::vector<std::pair<ruleId,Smt::Exp>> encs;
	for( auto const& [i,js] : component.graph ) {
		auto const& [l,r,w] = p.rules.get(i);
		auto const& [ge,str] = order.rule_order(i);
		contain_dps = contain_dps && ge && order.term_used(r);// rhs of DP should be marked used
		orient_some_dp = orient_some_dp || str;
		encs.emplace_back(i,str);
	}
	bool ret = solver.push().assert_( contain_usables && contain_dps && orient_some_dp ).check_sat().result().is_sat();
	if( ret ) {
		std::vector<ruleId> dp_results;
		for( auto& [i,str] : encs ) {
			if( solver.get_value(str) == true ) {
				dp_results.emplace_back(i);
			}
		}
		std::vector<ruleId> uses;
		for( auto const& usable : usables ) {
			if( solver.get_value(order.rule_used(usable)) == true ) {
				uses.push_back(usable);
			}
		}
		callback(std::move(dp_results),std::move(uses));
	}
	solver.pop();
	return ret;
}

bool unorder_some_edge(
	UsableRuleOrder& order,
	Problem const& p,
	std::function<void(std::vector<std::pair<ruleId,std::vector<ruleId>>>&&,std::vector<ruleId>&&)> const& callback
) {
	auto& solver = order.solver();
	auto& component = p.components.front();
	Smt::Exp separate_some_edge = false;
	OrdSet<ruleId> usables_var;
	auto [usables,contain_usables] = _contain_usables(usables_var,order,p);
	Smt::Exp mark_usables = true;
	struct OrientInfo {
		ruleId i;
		std::vector<std::pair<ruleId,Smt::Exp>> edges;
	};
	std::vector<OrientInfo> encs;

	for( auto const& [i,js] : component.graph ) {
		auto const& [l,r,w] = *ASSERTED(p.rules.gets(i));
		for( auto const& t : r.args() ) {
			mark_usables = mark_usables && order.term_used(t);// args of DP should be marked used
		}
		auto& edges = encs.emplace_back(i).edges;
		for( auto const& j : js ) {
			auto sep = order.edge_co_ge(i,j);
			if( sep == false ) continue;
			separate_some_edge = separate_some_edge || sep;
			edges.emplace_back(j,sep);
		}
	}
	bool ret = solver.push().assert_( contain_usables && mark_usables && separate_some_edge ).check_sat().result().is_sat();
	if( ret ) {
		std::vector<std::pair<ruleId,std::vector<ruleId>>> dp_results;
		for( auto& [i,edge_encs] : encs ) {
			std::vector<ruleId> edge_results;
			for( auto const& [j,sep] : edge_encs ) {
				if( solver.get_value(sep) == true ) {
					edge_results.emplace_back(j);
				}
			}
			if( !edge_results.empty() ) {// some edges are separated
				dp_results.emplace_back(i,std::move(edge_results));
			}
		}
		std::vector<ruleId> uses;
		for( auto const& usable : usables ) {
			if( solver.get_value(order.rule_used(usable)) == true ) {
				uses.push_back(usable);
			}
		}
		callback(std::move(dp_results),std::move(uses));
	}
	solver.pop();
	return ret;
}

bool bound_by_edge(
	UsableRuleOrder& order,
	Problem const& problem,
	std::function<void(std::vector<std::pair<ruleId,std::vector<ruleId>>>&&,std::vector<ruleId>&&)> const& callback
) {
	auto& solver = order.solver();
	auto& component = problem.components.front();
	Smt::Exp rm_some_edge = false;
	OrdSet<ruleId> usables_var;
	auto [usables,contain_usables] = _contain_usables(usables_var,order,problem);
	Smt::Exp contain_dps = true;
	struct OrientInfo {
		ruleId i;
		std::vector<std::pair<ruleId,Smt::Exp>> edges;
	};
	std::vector<OrientInfo> encs;

	for( auto const& [i,js] : component.graph ) {
		auto const& [l,r,w] = *ASSERTED(problem.rules.gets(i));
		auto const& [ge,str] = order.rule_order(i);
		contain_dps = contain_dps && ge && order.term_used(r);// rhs of DP should be marked used
		auto& edges = encs.emplace_back(i).edges;
		Smt::Exp node_cond = false;
		for( auto const& j : js ) {
			auto sep = order.orient_by_edge(i,j);
			if( sep == false ) continue;
			node_cond = node_cond || sep;
			edges.emplace_back(j,sep);
		}
		rm_some_edge = rm_some_edge || node_cond;
	}
	bool ret = solver.push().assert_(contain_usables).assert_(contain_dps).assert_(rm_some_edge).check_sat().result().is_sat();
	if( ret ) {
		std::vector<std::pair<ruleId,std::vector<ruleId>>> dp_results;
		for( auto& [i,edge_encs] : encs ) {
			std::vector<ruleId> edge_results;
			for( auto const& [j,sep] : edge_encs ) {
				if( solver.get_value(sep) == true ) {
					edge_results.emplace_back(j);
				}
			}
			if( !edge_results.empty() ) {// some edges are separated
				dp_results.emplace_back(i,std::move(edge_results));
			}
		}
		std::vector<ruleId> uses;
		for( auto const& usable : usables ) {
			if( solver.get_value(order.rule_used(usable)) == true ) {
				uses.push_back(usable);
			}
		}
		callback(std::move(dp_results),std::move(uses));
	}
	solver.pop();
	return ret;
}
