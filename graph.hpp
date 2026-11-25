#ifndef GRAPH_HPP
#define GRAPH_HPP

#include <limits>
#include<vector>
#include<iostream>
#include"set.hpp"
#include"map.hpp"
#include "util.hpp"
#include"ref.hpp"
#include"sum.hpp"
#include"stack.hpp"

template<typename N>
struct Graph;

template<typename N>
struct MutableGraph;

template<typename N>
struct GraphInterface {
	friend Graph<N>;
	struct SccInfo {
		std::vector<Sum<Set<N>,N>> sccs;
		Map<N,unsigned> scc_inds;// node to SCC index
		std::vector<Set<unsigned>> scc_dag;
	};
protected:
	class _SccMaker;
	mutable Opt<SccInfo> _scc_info_opt;
	mutable Opt<Map<N,Shared<Set<N>>>> _trancl_opt;
public:
	virtual ~GraphInterface() {}
	virtual void iter_nodes( std::function<void(N)> const& ) const& = 0;
	virtual void iter_nexts( N src, std::function<void(N)> const& ) const& = 0;
	virtual SccInfo const& scc_info() const&;
	Map<N,Shared<Set<N>>> const& trancl() const&;
	Map<N,Shared<Set<N>>> trancl() && {
		return trancl();
	}
	std::vector<Sum<Set<N>,N>> const& sccs() const& {
		return scc_info().sccs;
	}
	unsigned scc_ind( N node ) const& {
		return *ASSERTED(scc_info().scc_inds.gets(node));
	}
	struct Acyclic;
	Printable print_nodes( std::string_view const& node_prefix, std::string_view const& pref, std::string_view const& _sep ) const& {
		return Printable([&]( std::ostream& os )->std::ostream&{
			std::string_view sep = pref;
			iter_nodes([&]( auto const& src ){
				os << sep << '(' << node_prefix << src;
				sep = _sep;
				iter_nexts(src,[&]( auto const& tgt ){
					os << ' ' << tgt;
				});
				os << ')' << std::flush;
			});
			return os;
		});
	}
};

template<typename N>
inline std::ostream& operator<<( std::ostream& os, GraphInterface<N> const& g ) {
	return os << '(' << g.print_nodes("",""," ") << ')';
}

template<typename N>
struct MutableGraphInterface : GraphInterface<N> {
	virtual bool erase_node( N node ) & = 0;
	virtual bool erase_edges( N src, std::function<bool(N)> const& test ) & = 0;
};

template<typename N>
struct Graph final : GraphInterface<N> {
private:
	Shared<GraphInterface<N>> _ptr;
public:
	Graph( Shared<GraphInterface<N>>&& org ) : _ptr(std::move(org)) {}
	/** turn node iterator function and adjacency function into a graph */
	Graph(
		std::function<void(std::function<void(N)> const&)>&&,
		std::function<Set<N>const&(N)>&&
	);
	/** Turn an adjacency map into a graph. */
	Graph( Map<N,Set<N>>&& map );
	/** Wrap an adjacency map as a graph. */
	Graph( Map<N,Set<N>>const& map );
	/** Turn an adjacency shared map into a graph. */
	Graph( Map<N,Shared<Set<N>>>&& map );
	/** Wrap an adjacency shared map into a graph. */
	Graph( Map<N,Shared<Set<N>>>const& map );
	struct Acyclic;
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nodes(f);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nexts(src,f);
	}
};

template<typename N>
struct MutableGraph : MutableGraphInterface<N> {
private:
	Shared<MutableGraphInterface<N>> _ptr;
public:
	MutableGraph( Shared<MutableGraphInterface<N>>&& org ) : _ptr(std::move(org)) {}
	/** Turn an adjacency map into a graph. */
	MutableGraph( Map<N,Set<N>>&& map );
	/** Wraps an adjacency map as a graph. */
	MutableGraph( Map<N,Set<N>>& map );
	struct Acyclic;
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nodes(f);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nexts(src,f);
	}
	bool erase_node( N node ) & override {
		return _ptr->erase_node(node);
	}
	bool erase_edges( N src, std::function<bool(N)> const& test ) & override {
		return _ptr->erase_edges(src,test);
	}
};

/** Acyclic graph interface. Nodes are supposed to be reverse-topologically ordered. */
template<typename N>
struct GraphInterface<N>::Acyclic : GraphInterface<N> {
	SccInfo const& scc_info() const& override {
		assert(false/*not supported*/);
	}
	Graph<N>::Acyclic acyc_trancl() const;
};

template<typename N>
struct Graph<N>::Acyclic final : GraphInterface<N>::Acyclic {
private:
	std::unique_ptr<typename GraphInterface<N>::Acyclic> _ptr;
public:
	/** Turn an acyclic adjacency map into a graph. */
	Acyclic( OrdMap<N,Set<N>>&& map );
	/** Wrap an acyclic adjacency map as a graph. */
	Acyclic( OrdMap<N,Set<N>>const& map );
	/** Turn an acyclic adjacency vector into a graph. */
	Acyclic( std::vector<Set<N>>&& map );
	/** Wrap an acyclic adjacency vector as a graph. */
	Acyclic( std::vector<Set<N>>const& map );
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nodes(f);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		return _ptr->iter_nexts(src,f);
	}
};

template<typename N>
Map<N,Shared<Set<N>>> const& GraphInterface<N>::trancl() const& {
	if( !_trancl_opt ) {
		_trancl_opt = {{}};
		auto const& [sccs,scc_inds,scc_dag] = scc_info();
		auto scc_trancl = typename Graph<unsigned>::Acyclic(scc_dag).acyc_trancl();
		std::vector<Shared<Set<N>>> scc_reachables;
		scc_trancl.iter_nodes([&]( unsigned scc )->void{
			auto& reachables = scc_reachables.emplace_back(Shared<Set<N>>::make());
			scc_trancl.iter_nexts(scc,[&]( unsigned next_scc ){
				// nodes reachable from the next SCC are reachable
				for( auto const& node : *scc_reachables[next_scc] ) {
					reachables->emplace(node);
				}
				// if next is a trivial SCC, then mark the node reachable, since it is not so from the SCC 
				if( auto const& triv = sccs[next_scc].template ref<N>() ) {
					reachables->emplace(*triv);
				}
			});
			if( auto const& triv = sccs[scc].template ref<N>() ) {// trivial SCC
					_trancl_opt->emplace(*triv,reachables);// the node reaches where the SCC reaches
			} else if( auto const& nodes = sccs[scc].template ref<Set<N>>() ) {
				for( auto const& node : *nodes ) {
					_trancl_opt->emplace(node,reachables);// the node reaches where the SCC reaches
					reachables->emplace(node);// the node is reachable
				}
			} else {
				assert(false);
			}
		});
	}
	return *_trancl_opt;
}

template<typename N>
struct _FunMutableGraph final : GraphInterface<N> {
private:
	std::function<void(std::function<void(N)> const&)> _node_iter;
	std::function<Set<N>const&(N)> _nexts;
public:
	_FunMutableGraph(
		std::function<void(std::function<void(N)> const&)>&& node_iter,
		std::function<Set<N>const&(N)>&& nexts
	) : _node_iter(std::move(node_iter)), _nexts(std::move(nexts)) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		_node_iter(f);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		for( auto const& next : _nexts(src) ) f(next);
	}
};
template<typename N>
Graph<N>::Graph( std::function<void(std::function<void(N)> const&)>&& node_iter, std::function<Set<N>const&(N)>&& nexts ) :
	_ptr(Shared<_FunMutableGraph<N>>(std::move(node_iter),std::move(nexts))) {}

template<typename N>
struct _ConstMapMutableGraph final : GraphInterface<N> {
	using Body = Map<N,Set<N>>;
private:
	Body const& _body;
public:
	_ConstMapMutableGraph( Body const& org ) : _body(org) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : nexts ) f(next);
		};
	}
};
template<typename N>
Graph<N>::Graph( Map<N,Set<N>>const& map ) :
	_ptr( Shared<_ConstMapMutableGraph<N>>::make(map) ) {}

template<typename N>
struct _ConstRefMapMutableGraph final : GraphInterface<N> {
	using Body = Map<N,Shared<Set<N>>>;
private:
	Body const& _body;
public:
	_ConstRefMapMutableGraph( Map<N,Shared<Set<N>>>const& org ) : _body(org) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : *nexts ) f(next);
		};
	}
};
template<typename N>
Graph<N>::Graph( Map<N,Shared<Set<N>>>const& map ) :
	_ptr( Shared<_ConstRefMapMutableGraph<N>>::make(map) ) {}

template<typename N>
struct _RefMapGraph final : GraphInterface<N> {
	using Body = Map<N,Shared<Set<N>>>;
private:
	Body _body;
public:
	_RefMapGraph( Map<N,Shared<Set<N>>>&& org ) : _body(std::move(org)) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : *nexts ) f(next);
		};
	}
};
template<typename N>
Graph<N>::Graph( Map<N,Shared<Set<N>>>&& map ) :
	_ptr( Shared<_RefMapGraph<N>>::make(std::move(map)) ) {}

template<typename N>
struct _AcyclicMapConstRefMutableGraph final : GraphInterface<N>::Acyclic {
	using Body = OrdMap<N,Set<N>>;
private:
	Body const& _body;
public:
	_AcyclicMapConstRefMutableGraph( Body const& org ) : _body(org) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : nexts ) f(next);
		};
	}
};
template<typename N>
Graph<N>::Acyclic::Acyclic( OrdMap<N,Set<N>>const& map ) :
	_ptr( std::make_unique<_AcyclicMapConstRefMutableGraph<N>>(map) ) {}

template<typename N>
struct _AcyclicMapMutableGraph final : GraphInterface<N>::Acyclic {
	using Body = OrdMap<N,Set<N>>;
private:
	Body _body;
public:
	_AcyclicMapMutableGraph( Body&& map ) : _body(std::move(map)) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : nexts ) f(next);
		};
	}
};
template<typename N>
Graph<N>::Acyclic::Acyclic( OrdMap<N,Set<N>>&& map ) :
	_ptr( std::make_unique<_AcyclicMapMutableGraph<N>>(std::move(map)) ) {}

template<typename N>
struct _AcyclicVecConstRefMutableGraph final : GraphInterface<N>::Acyclic {
	using Body = std::vector<Set<N>>;
private:
	Body const& _body;
public:
	_AcyclicVecConstRefMutableGraph( Body const& org ) : _body(org) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto node = 0; node < _body.size(); node++ ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		if( src < _body.size() ) {
			for( auto const& next : _body[src] ) f(next);
		}
	}
};
template<typename N>
Graph<N>::Acyclic::Acyclic( std::vector<Set<N>>const& map ) :
	_ptr( std::make_unique<_AcyclicVecConstRefMutableGraph<N>>(map) ) {}

template<typename N>
struct _AcyclicVecMutableGraph final : GraphInterface<N>::Acyclic {
	using Body = std::vector<Set<N>>;
private:
	Body _body;
public:
	_AcyclicVecMutableGraph( Body&& org ) : _body(std::move(org)) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto node = 0; node < _body.size(); node++ ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		if( src < _body.size() ) {
			for( auto const& next : _body[src] ) f(next);
		}
	}
};

template<typename N>
Graph<N>::Acyclic::Acyclic( std::vector<Set<N>>&& map ) :
	_ptr( std::make_unique<_AcyclicVecMutableGraph<N>>(std::move(map)) ) {}

template<typename N>
struct _MapMutableGraph final : MutableGraphInterface<N> {
	using Body = Map<N,Set<N>>;
private:
	Body _body;
public:
	_MapMutableGraph( Map<N,Set<N>>&& org ) : _body(std::move(org)) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : nexts ) f(next);
		};
	}
	bool erase_node( N node ) & override {
		return _body.erase(node);
	}
	bool erase_edges( N src, std::function<bool(N)> const& test ) & override {
		return _body.gets(src) && [&]( Set<N>& nexts ){ return nexts.erase_if(test); };
	}
};
template<typename N>
MutableGraph<N>::MutableGraph( Map<N,Set<N>>&& map ) :
	_ptr( Shared<_MapMutableGraph<N>>::make(std::move(map)) ) {
}
template<typename N>
Graph<N>::Graph( Map<N,Set<N>>&& map ) :
	_ptr( Shared<_MapMutableGraph<N>>::make(std::move(map)) ) {
}

template<typename N>
struct _MapRefMutableGraph final : MutableGraphInterface<N> {
	using Body = Map<N,Set<N>>;
private:
	Body& _body;
public:
	_MapRefMutableGraph( Map<N,Set<N>>& org ) : _body(org) {}
	void iter_nodes( std::function<void(N)> const& f ) const& override {
		for( auto const& [node,nexts] : _body ) f(node);
	}
	void iter_nexts( N src, std::function<void(N)> const& f ) const& override {
		_body.gets(src) >>= [&]( auto const& nexts ){
			for( auto const& next : nexts ) f(next);
		};
	}
	bool erase_node( N node ) & override {
		return _body.erase(node);
	}
	bool erase_edges( N src, std::function<bool(N)> const& test ) & override {
		return _body.gets(src) && [&]( Set<N>& nexts ){ return nexts.erase_if(test); };
	}
};
template<typename N>
MutableGraph<N>::MutableGraph( Map<N,Set<N>>& map ) :
	_ptr( Shared<_MapRefMutableGraph<N>>::make(map) ) {
}

/* An SCC decomposition similar to Pearce's https://doi.org/10.1016/j.ipl.2015.08.010 */
template<typename N>
struct GraphInterface<N>::_SccMaker {
	GraphInterface<N> const& g;
	/** Node status table
	 * < depth: represents the node's SCC, which is already closed
	 * >= depth: represents the farthest depth the node can reach back
	 */
	Map<N,unsigned>& scc_inds;
	/** Stack of nodes with backlinks */
	Stack<N> node_stack;
	/** Stack containing adjacent SCCs */
	Stack<unsigned> scc_stack;
	std::vector<Sum<Set<N>,N>>& sccs;
	std::vector<Set<unsigned>>& scc_dag;
	unsigned depth = std::numeric_limits<unsigned>::max();

	unsigned visit( N const& u ) {
		auto const [state,fl] = scc_inds.emplace(u,depth);
		if( !fl ) {// already visited
			return state;
		}
		bool root = true, triv = true;
		// remember how many nodes/SCCs were stacked
		auto prev_nodes = node_stack.size(), prev_sccs = scc_stack.size();
		depth--;
		g.iter_nexts( u, [&]( auto const& v ){// iterate over next nodes v of u
			auto vstate = visit(v);
			if( vstate < depth ) {// v's SCC is known
				scc_stack.push(vstate);// v's SCC is adjacent
			} else if( state < vstate ) {// v goes further back
				state = vstate;// u can go back as far as v can
				root = false;
			} else if( state == vstate ) {// detected a loop
				triv = false;
			}
		} );
		if( root ) {
			// u was the entry point of the (possibly trivial) SCC
			state = sccs.size();// register this SCC index
			if( triv ) {
				sccs.emplace_back(u);// trivial SCC
			} else {
				Set<N> scc = {u};// collect nodes from stack
				while( prev_nodes < node_stack.size() ) {
					auto v = node_stack.pop();
					scc.emplace(v);
					scc_inds[v] = state;// mark the SCC index for v
				}
				sccs.emplace_back(std::move(scc));
			}
			auto& scc_node = scc_dag.emplace_back();// build a node in SCC DAG
			while( prev_sccs < scc_stack.size() ) {// connect SCC indices on stack
				scc_node.emplace(scc_stack.pop());
			}
		} else {// u belong to a bigger SCC
			node_stack.push(u);
		}
		return state;
	}
	_SccMaker( GraphInterface const& g ) : depth(-1), g(g),
		sccs(g._scc_info_opt->sccs),
		scc_inds(g._scc_info_opt->scc_inds),
		scc_dag(g._scc_info_opt->scc_dag) {
	}
};

template<typename N>
GraphInterface<N>::SccInfo const& GraphInterface<N>::scc_info() const& {
	if( _scc_info_opt ) return *_scc_info_opt;
	_scc_info_opt = {{}};
	auto maker = _SccMaker(*this);
	iter_nodes([&]( auto const& node ){
		maker.visit(node);
	});
	return *_scc_info_opt;
}
template<typename N>
Graph<N>::Acyclic GraphInterface<N>::Acyclic::acyc_trancl() const {
	OrdMap<N,Set<N>> map;
	iter_nodes([&]( auto const& src ){
		auto [nexts,fl] = map.emplace(src,Set<N>());
		assert(fl);
		iter_nexts(src,[&]( auto const& tgt ){
			for( auto const& next : *ASSERTED(map.gets(tgt)) ) {
				nexts.emplace(next);
			}
			nexts.emplace(tgt);
		});
	});
	return map;
}

template<typename N>
Printable print_sccs( std::vector<Sum<Set<N>,N>> const& sccs ){
	return Printable([&]( std::ostream& os )->std::ostream&{
		os << "(sccs";
		for( auto const& scc : sccs ) {
			if( auto triv = scc.template ref<N>() ) {
				os << "\n  " << *triv << std::flush;
			} else if( auto nodes = scc.template ref<Set<N>>() ){
				os << "\n  (" << print_list(*nodes) << ')' << std::flush;
			}
		}
		return os << ')' << std::endl;
	});
}
extern void graph_test();

#endif