#ifndef GRAPH_H
#define GRAPH_H

#include "object/object.h"

#include <utility>
#include <vector>

// Static graph algorithms for the algorithm package.
//
// A graph is passed as a caller-owned adjacency list indexed by [0, n):
//   unweighted : adj[u] holds the head vertices of u's outgoing edges
//   weighted   : adj[u] holds (head, weight) pairs for Dijkstra
// An undirected graph is passed as an edge list of (u, v) pairs.
// Vertices outside [0, n) and edges with an endpoint outside [0, n) are
// ignored, so malformed input never indexes outside the caller's vectors.
namespace n_graph {

	struct GraphEdge
	{
		int u;
		int v;
		double weight;
	};

	class Cgraph :public Object
	{
	public:
		typedef n_graph::GraphEdge GraphEdge;//same type, also reachable as Cgraph::GraphEdge
		Cgraph();
		~Cgraph();
		int my_init(void *p=nullptr);
		// Breadth first order from src. order is cleared when n<=0; an out of
		// range src returns without touching order.
		static void bfs(int n, const std::vector<std::vector<int>>& adj, int src, std::vector<int>& order);
		// Preorder identical to recursive DFS. order is cleared when n<=0; an
		// out of range src returns without touching order.
		static void dfs(int n, const std::vector<std::vector<int>>& adj, int src, std::vector<int>& order);
		// Shortest distances from src; an unreachable vertex keeps 1e300.
		// dist is cleared when n<=0; an out of range src returns untouched.
		static void dijkstra(int n, const std::vector<std::vector<std::pair<int, double>>>& adj, int src,
			std::vector<double>& dist);
		// Kahn topological order; false when the directed graph has a cycle
		// (order is then cleared), true with an empty order when n<=0.
		static bool topological_sort(int n, const std::vector<std::vector<int>>& adj, std::vector<int>& order);
		// Number of undirected connected components; 0 when n<=0.
		static int count_components(int n, const std::vector<std::pair<int, int>>& edges);
		// Undirected cycle test; a self-loop counts as a cycle.
		static bool has_cycle_undirected(int n, const std::vector<std::pair<int, int>>& edges);
		// Kruskal MST weight; a disconnected graph returns the weight of the
		// selected spanning forest edges.
		static double kruskal_mst(int n, std::vector<GraphEdge> edges);
	};
}

using namespace n_graph;

#endif
