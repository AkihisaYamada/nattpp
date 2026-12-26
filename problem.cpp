#include<fstream>
#include"problem.hpp"
#include"reach.hpp"
#include"graph.hpp"

using namespace std;

Answer const Answer::YES = Answer("YES"), Answer::NO = Answer("NO"), Answer::MAYBE("MAYBE");

static void _switch(
	string const& key,
	map<string,function<void(void)>> map,
	function<void(string const&)> other
) {
	auto it = map.find(key);
	if( it == map.end() ) {
		other(key);
	} else {
		it->second();
	}
}
void Problem::insert_rule( Trs::Rule const& rule, ruleId rule_ind ) & {
	auto [ref,fl] = rules.emplace(rule_ind,rule);
	if( !fl ) throw Error("#duplicate-rule-no",to_string(rule_ind));
	next_rule = std::max(next_rule,rule_ind) + 1;
}
void Problem::insert_rule( Trs::Rule const& rule ) & {
	rules.emplace(next_rule,rule);
	next_rule++;
}

bool Problem::reads_sym_decl( ::Reader& eis ) & {
	if( eis.reads_sym("fun") ) {
		string fun = eis.read_sym();
		unsigned char arity = 255;
		Opt<ruleId> index = {};
		if( auto num = eis.reads_nat() ) {
			if( arity != 255 ) {
				throw Error("#duplicate-arity",fun,to_string(*num));
			}
			arity = *num;
		}
		while( auto key = eis.reads_key() ) {
			if( *key == ":arity" ) {
				if( arity != 255 ) {
					throw eis.error("#duplicate-arity",fun);
				}
				arity = eis.read_nat([](auto n){ return n < 255; });
			} else if( *key == ":index" ) {
				if( index ) throw eis.error("#duplicate-index",fun);
				index = {ruleId(eis.read_nat())};
			} else if( *key == ":defined_by" ) {// ignore defined-by
				eis.read_exp();
			} else {
				throw eis.error("#unknown-key",*key);
			}
		}
		if( auto [prev,suc] = sig.emplace(fun,Trs::Rank{arity,false}); !suc ) {
			throw Error{"#duplicate-fun",fun,to_string(prev.arity),to_string(arity)};
		}
		return true;
	}
	return false;
}

void Problem::read_rule_decl( ::Reader& eis, Trs::Reader& tis, bool main ) & {
		std::set<std::string> vars;
		auto l = tis.read([&]( auto const& var ){
			vars.emplace(var);
		});
		auto r = tis.read([&]( auto const& var ){
			if( !vars.contains(var) ) {
				extra_var.emplace(next_rule,var);
			}
		});
		Opt<int> weight;
		Opt<ruleId> rule_indo;
		Opt<int> set_index;
		while( auto key = eis.reads_key() ) {
			if( *key == ":cost" ) {
				if( weight ) throw Error{"#duplicate-cost"};
				int i = eis.read_int();
				weight = {i};
			} else if( *key == ":index" ) {
				if( set_index ) throw Error{"#duplicate-index"};
				int i = eis.read_nat([&](auto n){ return 0 < n && n <= components.size()+1; });
				set_index = {i};
			} else if( *key == ":number" ) {
				if( rule_indo ) throw Error{"#duplicate-rule-number"};
				rule_indo = {ruleId(eis.read_nat())};
			} else {
				throw Error{"#unknown-key",*key};
			}
		}
		auto const& rule = Trs::Rule(l,r,weight.value_or(1));
		ruleId rule_ind = rule_indo ? *rule_indo : next_rule;
		if( auto rank = sig.gets(l.fun()) ) {
			rank->defined_by.emplace(rule_ind);
		}
		if( set_index && *set_index != 1 ) {// main rule
			throw Error("#unsupported-index");
		}
		if( main ) {// mark as main rule
			rule_ids.emplace(rule_ind);
		}
		if( rule_indo ) {
			insert_rule(std::move(rule),rule_ind);
		} else {
			insert_rule(std::move(rule));
		}
		if( l.subterm_eq(r) ) {// trivially nonterminating rule
			triv_rules.emplace(rule_ind);
		}
}
Problem::Problem( istream& is ) : next_rule(ruleId(0)) {
	auto eis = ::Reader(is);
	mode = NONE;
	eis.open();
	if( eis.reads_sym("format") ) {
		if( eis.reads_sym("TRS") ) {
			format = TRS;
			Opt<ulong> number;
			while( auto key = eis.reads_key() ) {
				if( *key == ":number" ) {
					if( number ) throw eis.error("#duplicate-number");
					number = {eis.read_nat([](auto n){ return n < 10; })};
				} else if( *key == ":problem" ) {
					if( mode != NONE ) throw eis.error("#duplicate-problem");
					if( eis.reads_sym("termination") ) {
						mode = SN;
					} else if( eis.reads_sym("dp") ) {
						mode = DP;
					} else if( eis.reads_sym("sat") ) {
						mode = SAT;
					} else {
						throw eis.error("#unknown-problem");
					}
				} else {
					throw Error("#unknown-key",*key);
				}
			}
			eis.close();// of format
			Trs::SigFun sig_fun = [&](string const& sym ){ return sig.gets(sym); };
			if( number && *number > 1 ) {
				components = std::deque<Component>(*number-1);
			}
			auto tis = Trs::Reader(eis,sig_fun);
			while( eis.opens() ) {
				if( reads_sym_decl(eis) ) {
				} else if( eis.reads_sym("rule") ) {
					read_rule_decl(eis,tis,true);
				} else if( eis.reads_sym("dp") ) {
					read_rule_decl(eis,tis,false);
				} else if( mode == DP && eis.reads_sym("component") ) {
					auto& graph = components.emplace_back().graph;
					auto read_rule_id = [&]{
						return ruleId(eis.read_nat([&]( auto n ){ return n < std::to_underlying(next_rule); } ));
					};
					while( eis.opens() ) {
						eis.read_sym("node");
						auto& nexts = graph.emplace(read_rule_id(),Set<ruleId>{}).first;
						while( !eis.closes() ) {
							nexts.emplace(read_rule_id());
						}
					}
				} else {
					throw Error{"#unknown-command",eis.read_exp()};
				};
				eis.close();
			}
		} else {
			throw Error("#unsupported-format",eis.read_exp());
		}
	}
}

string mark_sym( string const& sym ) {
	return string("#")+sym;
}

static void collect_dps(
	Trs::Term const& l, Trs::Term const& L, Trs::Rank& Finfo, Trs::Term const& r,
	Problem& p, Set<ruleId>& org_uses,
	Map<ruleId,Set<ruleId>>& dp_uses
) {
	auto const& [g,rs] = r.ref();
	auto ginfo = p.sig.gets(g);
	if( !ginfo || ginfo->defined_by.empty() ) {// rhs is a variable or constructor
		for( auto const& a : rs ) {// just look into arguments
			collect_dps(l,L,Finfo,a,p,org_uses,dp_uses);
		}
	} else {// rhs is defined
		if( r.subterm(l) ) {// Dershowitz criterion
			for( auto const& a : rs ) {// look into arguments
				collect_dps(l,L,Finfo,a,p,org_uses,dp_uses);
			}
		} else {// make dp
			// record here rules this dp will use
			Set<ruleId>& this_uses = dp_uses.emplace(p.next_rule,Set<ruleId>{}).first;
			Finfo.defined_by.emplace(p.next_rule);// assign this dp to f
			p.dp_ids.emplace(p.next_rule);
			p.insert_rule(Trs::Rule(L,app(mark_sym(g),rs)));
			for( auto const& a : rs ) {// look into arguments
				collect_dps(l,L,Finfo,a,p,this_uses,dp_uses);
			}
			for( auto const& used : this_uses ) {
				org_uses.emplace(used);// origin uses those rules which this dp uses
			}
		}
		for( ruleId i : ginfo->defined_by ) {// the origin also uses the rules that define g
			if( auto const& rule = p.rules.gets(i) ) {
				auto const& [l2,r2,w] = *rule;
				if( may_reach(p,r,l2,8,false) ) {
					org_uses.emplace(i);
				}
			}
		}
	}
}

void Problem::make_dps( uint8_t edge_len ) & {
	assert( mode == SN );
	mode = DP;
	// make marked signature
	Trs::Sig msig;// can't insert while iterating over it
	for( auto const& [f,finfo] : sig ) {
		if( !finfo.defined_by.empty() ) {
			msig.emplace(mark_sym(f),Trs::Rank(finfo.arity,true));// mark as dp symbol
		}
	}
	sig.merge(msig);// note: `merge` takes elements from msig.
	// compute DPs
	for( auto const& org : rule_ids ) {
		auto const& [l,r,w] = rules.gets(org) | []{ DEB("lost rule"); throw Error("#fatal"); };
		auto const& [f,ls] = l.ref();
		auto finfo = sig.gets(f);
		if( !finfo ) {
			cerr << "(var-lhs " << org << ')' << endl;
			throw Answer::NO;
		}
		auto F = mark_sym(f);
		Set<ruleId> uses;// collect here rules that the original uses
		collect_dps(l,app(F,ls),*ASSERTED(sig.gets(F)),r,*this,uses,uses_map);
		uses_map.emplace(org,std::move(uses));
	}
	dp_use_map = Graph(uses_map).trancl();
	// creating dependency graph
	auto& component = components.emplace_back();
	for( auto i : dp_ids ) {
		auto const& [L1,R1,W1] = *ASSERTED(rules.gets(i));
		auto [nexts,fl] = component.graph.emplace(i,Set<ruleId>{});
		for( auto const& j : ASSERTED(sig.gets(R1.fun()))->defined_by ) {
			auto const& [L2,R2,W2] = *ASSERTED(rules.gets(j));
			if( may_reach(*this,R1,L2,edge_len,false) ) {
				nexts.emplace(j);
			}
		}
	};
}

static void term_use(
	Trs const& trs,
	Trs::Term const& s,
	Set<ruleId>& uses
) {
	auto const& [f,ss] = s.ref();
	for( auto const& a : ss ) {// use subterms
		term_use(trs,a,uses);
	}
	if( auto rrank = trs.sig.gets(f) ) {
		for( ruleId i : rrank->defined_by ) {// uses the rules that define the root
			if( auto const& rule = trs.rules.gets(i) ) {
				auto const& [l,r,w] = *rule;
				if( may_reach(trs,s,l,8,false) ) {
					uses.emplace(i);
				}
			}
		}
	}
}
void Problem::init_uses() & {
	assert( mode == DP );
	for( auto const& [i,rule] : rules ) {
		auto const& [l,r,w] = rule;
		auto uses = Set<ruleId>{};
		term_use(*this,r,uses);
		uses_map.emplace(i,std::move(uses));
	}
	for( auto const& comp : components ) {
		for( auto const& [i,js] : comp.graph ) {
			auto const& [l,r,w] = *ASSERTED(rules.gets(i));
			auto uses = Set<ruleId>{};
			term_use(*this,r,uses);
			uses_map.emplace(i,std::move(uses));
		}
	}
	dp_use_map = Graph(uses_map).trancl();
};

bool Problem::decomp_sccs() & {
	assert( mode == DP );
	if( components.empty() ) return false;// nothing to decompose
	auto component = std::move(components.front());
	components.pop_front();
	auto dg = Graph(component.graph);
	auto sccs = dg.sccs();
	if( sccs.size() == 1 ) {// no decomposition was possible
		if( auto triv = sccs[0].gets<ruleId>() ) {
			erase_dp(*triv);
			return true;
		}
		components.push_front(std::move(component));
		return false;
	}
	for( uint32_t i = sccs.size(); i > 0; ) {// push_front from the last
		i--;
		sccs[i] | Cases{
			[&]( Set<ruleId> const& nodes ){// nontrivial SCCs
				auto& back = components.emplace_front();
				for( auto const& dpind : nodes ) {
					auto& nexts = back.graph.emplace(dpind,Set<ruleId>{}).first;
					dg.iter_nexts(dpind,[&]( ruleId next ){// copy edges inside SCC
						if( dg.scc_ind(next) == i ) {
							nexts.emplace(next);
						}
					});
				}
			}, [&]( ruleId triv ){// trivial SCC
				component.graph.erase(triv);
				erase_dp(triv);
			}
		};
	}
	return true;
}

ostream& Problem::print( ostream& os ) const& {
	os << "(format TRS";
	switch( mode ) {
		case NONE: break;
		case SN: os << " :problem termination"; break;
		case DP: os << " :problem dp"; break;
		case SAT: os << " :problem sat"; break;
		default: assert(false);
	}
	os << ')' << flush;
	Trs::print_sig(os,sig,"\n");
	for( ruleId i : rule_ids ) {
		os << "\n(rule " << rules.get(i).print_content() << " :number " << i << ')' << std::flush;
	}
	for( ruleId i : dp_ids ) {
		os << "\n(dp " << rules.get(i).print_content() << " :number " << i << ')' << std::flush;
	}
	for( auto const& c : components ) {
		os << "\n(component" << Graph(c.graph).print_nodes("","\n  ","\n  ") << ')' << flush;
	}
	return os;
}

bool Problem::test() {
	{
		auto ifs = ifstream("samples/add.ari");
		auto prob = Problem(ifs);
		cout << prob << endl;
	}
	return true;
}
