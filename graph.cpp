#include"map.hpp"
#include"graph.hpp"
#include"util.hpp"

using namespace std;


Printable print_map( auto const& map ){
	return Printable([&]( ostream& os )->ostream&{
		os << '(';
		for( auto const& [k,v] : map ) {
			os << "\n  (" << k << ' ' << v << ')' << flush;
		}
		return os << ')' << endl;
	});	
}

void graph_test() {
	cerr << "=== Graph ===" << endl;
	auto map = Map<std::string,Set<std::string>>{
		{"n0",{"n1"}},
		{"n1",{"n2"}},
		{"n2",{"n0","n3"}},
		{"n3",{"n4"}},
		{"n4",{"n5"}},
		{"n5",{"n3","n6"}},
		{"n6",{"n7"}},
		{"n7",{"n6"}},
		{"n8",{"n7"}}
	};
	auto g = Graph<std::string>(map);
	cout << g << endl;
	cout << print_sccs(g.sccs());
	cout << "trancl: " << Graph(g.trancl()) << endl;
	auto g2 = Graph<int>({
		{0,{1}},
		{1,{2}},
		{2,{0,3}},
		{3,{}}
	});
	cout << g2 << endl;
	cout << print_sccs(g2.sccs());
	cout << "trancl: " << Graph(g2.trancl()) << endl;
	auto g3 = Graph<std::string>({
		{"n0",{"n1"}},
		{"n1",{"n2"}},
		{"n2",{"n0","n3"}},
		{"n3",{"n4"}}
	});
	auto g4 = Graph<std::string>({
		{"n0",{"n1"}},
		{"n1",{"n2"}},
		{"n2",{"n0","n3"}},
		{"n3",{"n4"}}
	}).trancl();
	cout << Graph(g4) << endl;
}
