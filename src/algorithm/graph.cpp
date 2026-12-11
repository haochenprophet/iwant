#include "graph.h"

#include <algorithm>
#include <functional>
#include <queue>

namespace n_graph {

	// The interface promises 1e300 for a vertex unreachable from src.
	static const double graph_inf = 1e300;

	// Disjoint-set union with path compression and union by rank.
	struct GraphDsu
	{
		std::vector<int> parent;
		std::vector<int> rank;
		GraphDsu(int n);
		int find(int x);
		bool join(int a, int b);
	};

	GraphDsu::GraphDsu(int n)
	{
		int i;

		this->parent.resize((size_t)n);
		this->rank.assign((size_t)n, 0);
		for (i = 0; i < n; i++) this->parent[(size_t)i] = i;
	}

	int GraphDsu::find(int x)
	{
		int root = x;
		int next;

		while (this->parent[(size_t)root] != root) root = this->parent[(size_t)root];
		while (this->parent[(size_t)x] != root)//compress the walked path
		{
			next = this->parent[(size_t)x];
			this->parent[(size_t)x] = root;
			x = next;
		}
		return root;
	}

	bool GraphDsu::join(int a, int b)
	{
		int ra = this->find(a);
		int rb = this->find(b);
		int tmp;

		if (ra == rb) return false;
		if (this->rank[(size_t)ra] < this->rank[(size_t)rb])
		{
			tmp = ra;
			ra = rb;
			rb = tmp;
		}
		this->parent[(size_t)rb] = ra;
		if (this->rank[(size_t)ra] == this->rank[(size_t)rb]) this->rank[(size_t)ra]++;
		return true;
	}

	// True when v is a vertex of the graph and adj has a row for it.
	static bool graph_vertex_ok(int n, const std::vector<std::vector<int>>& adj, int v)
	{
		return v >= 0 && v < n && (size_t)v < adj.size();
	}

	static bool graph_vertex_ok(int n, const std::vector<std::vector<std::pair<int, double>>>& adj, int v)
	{
		return v >= 0 && v < n && (size_t)v < adj.size();
	}

	// True when both endpoints are vertices of the graph.
	static bool graph_edge_ok(int n, int u, int v)
	{
		return u >= 0 && u < n && v >= 0 && v < n;
	}

	// Kruskal order: lightest edge first.
	static bool graph_edge_less(const GraphEdge& a, const GraphEdge& b)
	{
		return a.weight < b.weight;
	}

	// One frame of the explicit DFS stack: current vertex and next edge index.
	struct GraphDfsFrame
	{
		int u;
		size_t next;
	};
}

int Cgraph::my_init(void *p)
{
	this->name = "Cgraph";
	this->alias = "graph";
	return 0;
}

Cgraph::Cgraph()
{
	this->my_init();
}

Cgraph::~Cgraph()
{
}

void Cgraph::bfs(int n, const std::vector<std::vector<int>>& adj, int src, std::vector<int>& order)
{
	std::queue<int> q;
	std::vector<char> visited;
	int u;
	int v;
	size_t i;

	if (n <= 0)//no graph: empty result
	{
		order.clear();
		return;
	}
	if (src < 0 || src >= n) return;//out of range: do nothing

	visited.assign((size_t)n, 0);
	order.clear();
	visited[(size_t)src] = 1;
	q.push(src);
	while (!q.empty())
	{
		u = q.front();
		q.pop();
		order.push_back(u);
		if ((size_t)u >= adj.size()) continue;//no adjacency row: no edges
		for (i = 0; i < adj[(size_t)u].size(); i++)
		{
			v = adj[(size_t)u][i];
			if (!graph_vertex_ok(n, adj, v) || visited[(size_t)v]) continue;
			visited[(size_t)v] = 1;
			q.push(v);
		}
	}
}

void Cgraph::dfs(int n, const std::vector<std::vector<int>>& adj, int src, std::vector<int>& order)
{
	std::vector<char> visited;
	std::vector<GraphDfsFrame> stack;
	GraphDfsFrame frame;
	int u;
	int v;

	if (n <= 0)//no graph: empty result
	{
		order.clear();
		return;
	}
	if (src < 0 || src >= n) return;//out of range: do nothing

	visited.assign((size_t)n, 0);
	order.clear();
	visited[(size_t)src] = 1;
	order.push_back(src);
	frame.u = src;
	frame.next = 0;
	stack.push_back(frame);
	while (!stack.empty())//explicit stack keeps recursive preorder without recursion
	{
		u = stack.back().u;
		if ((size_t)u >= adj.size() || stack.back().next >= adj[(size_t)u].size())
		{
			stack.pop_back();
			continue;
		}
		v = adj[(size_t)u][stack.back().next];
		stack.back().next++;
		if (!graph_vertex_ok(n, adj, v) || visited[(size_t)v]) continue;
		visited[(size_t)v] = 1;
		order.push_back(v);
		frame.u = v;
		frame.next = 0;
		stack.push_back(frame);
	}
}

void Cgraph::dijkstra(int n, const std::vector<std::vector<std::pair<int, double>>>& adj, int src,
	std::vector<double>& dist)
{
	typedef std::pair<double, int> QueueItem;//(distance, vertex)
	std::priority_queue<QueueItem, std::vector<QueueItem>, std::greater<QueueItem>> q;
	std::vector<char> settled;
	QueueItem item;
	int u;
	int v;
	double w;
	double nd;
	size_t i;

	if (n <= 0)//no graph: empty result
	{
		dist.clear();
		return;
	}
	if (src < 0 || src >= n) return;//out of range: do nothing

	dist.assign((size_t)n, graph_inf);
	settled.assign((size_t)n, 0);
	dist[(size_t)src] = 0.0;
	q.push(QueueItem(0.0, src));
	while (!q.empty())
	{
		item = q.top();
		q.pop();
		u = item.second;
		if (settled[(size_t)u] || item.first > dist[(size_t)u]) continue;//stale entry
		settled[(size_t)u] = 1;
		if ((size_t)u >= adj.size()) continue;//no adjacency row: no edges
		for (i = 0; i < adj[(size_t)u].size(); i++)
		{
			v = adj[(size_t)u][i].first;
			w = adj[(size_t)u][i].second;
			if (!graph_vertex_ok(n, adj, v) || settled[(size_t)v]) continue;
			nd = dist[(size_t)u] + w;
			if (nd < dist[(size_t)v])
			{
				dist[(size_t)v] = nd;
				q.push(QueueItem(nd, v));
			}
		}
	}
}

bool Cgraph::topological_sort(int n, const std::vector<std::vector<int>>& adj, std::vector<int>& order)
{
	std::queue<int> q;
	std::vector<int> indegree;
	int u;
	int v;
	int done = 0;
	size_t i;

	if (n <= 0)//empty graph is acyclic
	{
		order.clear();
		return true;
	}

	indegree.assign((size_t)n, 0);
	for (u = 0; u < n; u++)
	{
		if ((size_t)u >= adj.size()) continue;
		for (i = 0; i < adj[(size_t)u].size(); i++)
		{
			v = adj[(size_t)u][i];
			if (graph_vertex_ok(n, adj, v)) indegree[(size_t)v]++;
		}
	}
	order.clear();
	for (u = 0; u < n; u++) if (indegree[(size_t)u] == 0) q.push(u);
	while (!q.empty())//Kahn: repeatedly take a zero indegree vertex
	{
		u = q.front();
		q.pop();
		order.push_back(u);
		done++;
		if ((size_t)u >= adj.size()) continue;
		for (i = 0; i < adj[(size_t)u].size(); i++)
		{
			v = adj[(size_t)u][i];
			if (!graph_vertex_ok(n, adj, v)) continue;
			indegree[(size_t)v]--;
			if (indegree[(size_t)v] == 0) q.push(v);
		}
	}
	if (done != n)//some vertices stayed blocked: there is a cycle
	{
		order.clear();
		return false;
	}
	return true;
}

int Cgraph::count_components(int n, const std::vector<std::pair<int, int>>& edges)
{
	GraphDsu dsu(n > 0 ? n : 0);
	int components;
	int u;
	int v;
	size_t i;

	if (n <= 0) return 0;
	components = n;
	for (i = 0; i < edges.size(); i++)
	{
		u = edges[i].first;
		v = edges[i].second;
		if (!graph_edge_ok(n, u, v)) continue;
		if (dsu.join(u, v)) components--;
	}
	return components;
}

bool Cgraph::has_cycle_undirected(int n, const std::vector<std::pair<int, int>>& edges)
{
	GraphDsu dsu(n > 0 ? n : 0);
	int u;
	int v;
	size_t i;

	if (n <= 0) return false;
	for (i = 0; i < edges.size(); i++)
	{
		u = edges[i].first;
		v = edges[i].second;
		if (!graph_edge_ok(n, u, v)) continue;
		if (!dsu.join(u, v)) return true;//already connected: this edge closes a cycle
	}
	return false;
}

double Cgraph::kruskal_mst(int n, std::vector<GraphEdge> edges)
{
	GraphDsu dsu(n > 0 ? n : 0);
	double total = 0.0;
	GraphEdge e;
	size_t i;

	if (n <= 0) return 0.0;
	std::sort(edges.begin(), edges.end(), graph_edge_less);
	for (i = 0; i < edges.size(); i++)
	{
		e = edges[i];
		if (!graph_edge_ok(n, e.u, e.v) || e.u == e.v) continue;//self-loop never joins two trees
		if (dsu.join(e.u, e.v)) total += e.weight;
	}
	return total;
}

#ifndef GRAPH_TEST
#define GRAPH_TEST 0//1
#endif

#if GRAPH_TEST
#include <iostream>
int main()
{
	std::cout << "GRAPH_TEST\n\n";

	return 0;
}
#endif
