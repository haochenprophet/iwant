#include "tree_iso.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace n_tree_iso {

	//One canonical subtree identity for the exact (collision-free) matcher:
	//the metadata fields selected by the caller plus the sorted canonical ids of
	//the children.  Unselected fields are normalized to 0/empty, and every
	//comparison builds its own map, so different flag combinations can never mix.
	struct Iso_key
	{
		long long value;
		std::string label;
		int type;
		int property;
		std::vector<size_t> child_ids;

		Iso_key() : value(0), type(0), property(0) {}
		bool operator < (const Iso_key &other) const
		{
			if (this->value != other.value) return this->value < other.value;
			if (this->label != other.label) return this->label < other.label;
			if (this->type != other.type) return this->type < other.type;
			if (this->property != other.property) return this->property < other.property;
			return this->child_ids < other.child_ids;
		}
	};

	//Snapshot of one validated tree: nodes in preorder from the input root (root
	//at index 0) plus undirected adjacency derived from child links.  The walk
	//follows sub_node only, so stale parent pointers can neither hide nodes nor
	//create a false cycle; any null child, shared node or back edge rejects the
	//whole tree.  All later phases (centers, re-rooting at a center) run on this
	//snapshot, never on node->parent.
	struct Iso_graph
	{
		std::vector<const tree_node *> nodes;
		std::vector<std::vector<size_t> > adj;
	};

	//64-bit mixing/hash domain constants (all unsigned: no signed-overflow UB).
	static const unsigned long long iso_hash_seed = 0x243f6a8885a308d3ULL;
	static const unsigned long long iso_hash_golden = 0x9e3779b97f4a7c15ULL;
	static const unsigned long long iso_hash_fnv_prime = 1099511628211ULL;

	//SplitMix64 finalizer: full-width avalanche for combining metadata and
	//child hashes.
	static unsigned long long iso_mix64(unsigned long long x)
	{
		x += iso_hash_golden;
		x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
		x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
		return x ^ (x >> 31);
	}

	//Fold one tagged 64-bit field into the running hash; order-sensitive.
	static unsigned long long iso_hash_combine(unsigned long long h,
		unsigned long long tag, unsigned long long x)
	{
		h ^= iso_mix64(x + tag * iso_hash_golden);
		return iso_mix64(h);
	}

	//Fold the label length and then every byte as unsigned char, so NUL bytes,
	//spaces and high bytes are hashed exactly; empty and long labels are stable.
	static unsigned long long iso_hash_label(unsigned long long h, const std::string &label)
	{
		size_t i;

		h = iso_hash_combine(h, 2ULL, (unsigned long long)label.size());
		for (i = 0; i < label.size(); ++i)
		{
			h ^= (unsigned long long)(unsigned char)label[i];
			h *= iso_hash_fnv_prime;
		}
		return h;
	}

	//Fold only the metadata selected by the flags; unselected fields do not
	//influence the node hash (and therefore not the tree hash).
	static unsigned long long iso_hash_metadata(unsigned long long h,
		const tree_node *node, bool match_values, bool match_labels,
		bool match_type_property)
	{
		if (match_values)
		{
			h = iso_hash_combine(h, 1ULL, (unsigned long long)node->value);
		}
		if (match_labels)
		{
			h = iso_hash_label(h, node->label);
		}
		if (match_type_property)
		{
			h = iso_hash_combine(h, 3ULL, (unsigned long long)(unsigned int)node->type);
			h = iso_hash_combine(h, 4ULL, (unsigned long long)(unsigned int)node->property);
		}
		return h;
	}

	//Fold the sorted multiset of child hashes after its count, so child order
	//never matters and different arities are tagged apart.
	static unsigned long long iso_hash_children(unsigned long long h,
		std::vector<unsigned long long> &child_hashes)
	{
		size_t i;

		std::sort(child_hashes.begin(), child_hashes.end());
		h = iso_hash_combine(h, 5ULL, (unsigned long long)child_hashes.size());
		for (i = 0; i < child_hashes.size(); ++i)
		{
			h = iso_hash_combine(h, 6ULL, child_hashes[i]);
		}
		return h;
	}

	//Validate the tree reachable from root along child links and build the
	//snapshot described by Iso_graph.  Iterative: a 50k-deep chain never
	//touches the call stack.  Rejects null root/child, shared nodes and cycles
	//(including a self-loop or an edge back to the root).
	static bool iso_build_graph(const tree_node *root, Iso_graph &graph)
	{
		std::map<const tree_node *, size_t> index;
		size_t i;

		graph.nodes.clear();
		graph.adj.clear();
		if (root == nullptr) return false;
		graph.nodes.push_back(root);
		graph.adj.push_back(std::vector<size_t>());
		index[root] = 0;
		for (i = 0; i < graph.nodes.size(); ++i)
		{
			const tree_node *u = graph.nodes[i];

			for (tree_sub_node::const_iterator it = u->sub_node.begin(); it != u->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				size_t ci;

				if (c == nullptr || index.count(c) != 0) return false;
				ci = graph.nodes.size();
				index[c] = ci;
				graph.nodes.push_back(c);
				graph.adj.push_back(std::vector<size_t>());
				graph.adj[i].push_back(ci);
				graph.adj[ci].push_back(i);
			}
		}
		return true;
	}

	//BFS order of the validated graph rooted at start: every parent appears
	//before its children.  order[pos] is a graph index and parent[pos] is the
	//parent graph index (SIZE_MAX for the root).  Returns false for an unknown
	//start or a disconnected graph.
	static bool iso_root_order(const Iso_graph &graph, size_t start,
		std::vector<size_t> &order, std::vector<size_t> &parent)
	{
		std::vector<char> visited;
		size_t n = graph.nodes.size();
		size_t head;

		order.clear();
		parent.clear();
		if (n == 0 || start >= n) return false;
		order.reserve(n);
		parent.reserve(n);
		visited.assign(n, 0);
		order.push_back(start);
		parent.push_back(SIZE_MAX);
		visited[start] = 1;
		head = 0;
		while (head < order.size())
		{
			size_t u = order[head];
			const std::vector<size_t> &neigh = graph.adj[u];

			++head;
			for (size_t k = 0; k < neigh.size(); ++k)
			{
				size_t v = neigh[k];

				if (visited[v] != 0) continue;
				visited[v] = 1;
				parent.push_back(u);
				order.push_back(v);
			}
		}
		return order.size() == n;
	}

	//One BFS sweep returning the farthest node; parent/dist are filled for the
	//whole component.  Only called on a validated non-empty tree.
	static size_t iso_bfs_farthest(const Iso_graph &graph, size_t start,
		std::vector<size_t> &parent, std::vector<size_t> &dist)
	{
		std::vector<size_t> queue;
		size_t head = 0;
		size_t farthest = start;
		size_t best = 0;

		parent.assign(graph.nodes.size(), SIZE_MAX);
		dist.assign(graph.nodes.size(), SIZE_MAX);
		dist[start] = 0;
		queue.push_back(start);
		while (head < queue.size())
		{
			size_t u = queue[head];
			size_t du = dist[u];

			++head;
			if (du > best)
			{
				best = du;
				farthest = u;
			}
			for (size_t k = 0; k < graph.adj[u].size(); ++k)
			{
				size_t v = graph.adj[u][k];

				if (dist[v] != SIZE_MAX) continue;
				dist[v] = du + 1;
				parent[v] = u;
				queue.push_back(v);
			}
		}
		return farthest;
	}

	//Center(s) of a validated non-empty tree.  A BFS from node 0 and then a BFS
	//from its farthest node u yield a diameter path u..v; its middle node is the
	//unique center (odd number of path nodes), or its middle pair is the two
	//centers (even number of path nodes).  A tree never has more than two centers.
	static void iso_centers(const Iso_graph &graph, std::vector<size_t> &out)
	{
		std::vector<size_t> parent;
		std::vector<size_t> dist;
		std::vector<size_t> path;
		size_t u;
		size_t v;
		size_t cur;

		out.clear();
		if (graph.nodes.empty()) return;
		u = iso_bfs_farthest(graph, 0, parent, dist);
		v = iso_bfs_farthest(graph, u, parent, dist);
		cur = v;
		while (true)
		{
			path.push_back(cur);
			if (cur == u) break;
			if (parent[cur] == SIZE_MAX) break;//defensive: unreachable in a tree
			cur = parent[cur];
		}
		if (path.size() % 2 == 1)
		{
			out.push_back(path[path.size() / 2]);
		}
		else
		{
			out.push_back(path[path.size() / 2 - 1]);
			out.push_back(path[path.size() / 2]);
		}
	}

	//Canonical subtree ids for the validated graph rooted at start (a graph
	//index).  Reverse BFS order guarantees every child id is known before its
	//parent; child ids are sorted, and the intern map is shared by all rootings
	//and both trees of one comparison, so equal root ids mean rooted isomorphism.
	static bool iso_ids_at(const Iso_graph &graph, size_t start,
		bool match_values, bool match_labels, bool match_type_property,
		std::map<Iso_key, size_t> &intern, size_t &root_id)
	{
		std::vector<size_t> order;
		std::vector<size_t> parent;
		std::vector<size_t> ids;
		size_t n = graph.nodes.size();
		Iso_key key;

		if (!iso_root_order(graph, start, order, parent)) return false;
		ids.assign(n, 0);
		for (size_t pos = n; pos > 0; --pos)
		{
			size_t idx = pos - 1;
			size_t u = order[idx];
			size_t p = parent[idx];
			const tree_node *node = graph.nodes[u];
			const std::vector<size_t> &neigh = graph.adj[u];
			std::map<Iso_key, size_t>::iterator it;

			key.value = match_values ? node->value : 0;
			if (match_labels) key.label = node->label;
			else key.label.clear();
			key.type = match_type_property ? node->type : 0;
			key.property = match_type_property ? node->property : 0;
			key.child_ids.clear();
			key.child_ids.reserve(neigh.size());
			for (size_t k = 0; k < neigh.size(); ++k)
			{
				size_t v = neigh[k];

				if (v == p) continue;
				key.child_ids.push_back(ids[v]);
			}
			std::sort(key.child_ids.begin(), key.child_ids.end());
			it = intern.find(key);
			if (it == intern.end())
			{
				size_t id = intern.size();

				intern.insert(std::make_pair(key, id));
				ids[u] = id;
			}
			else
			{
				ids[u] = it->second;
			}
		}
		root_id = ids[start];
		return true;
	}

	//64-bit rooted structural hash for the validated graph rooted at start.
	//Same reverse BFS order and sorted child hashes as iso_ids_at, but hash-only:
	//isomorphic rooted trees always agree; two different trees may collide with
	//probability about 2^-64 (use isomorphic() when exactness is required).
	static bool iso_hash_at(const Iso_graph &graph, size_t start,
		bool match_values, bool match_labels, bool match_type_property,
		unsigned long long &out)
	{
		std::vector<size_t> order;
		std::vector<size_t> parent;
		std::vector<unsigned long long> hashes;
		std::vector<unsigned long long> child_hashes;
		size_t n = graph.nodes.size();

		if (!iso_root_order(graph, start, order, parent)) return false;
		hashes.assign(n, 0);
		for (size_t pos = n; pos > 0; --pos)
		{
			size_t idx = pos - 1;
			size_t u = order[idx];
			size_t p = parent[idx];
			const std::vector<size_t> &neigh = graph.adj[u];
			unsigned long long h = iso_hash_seed;

			child_hashes.clear();
			child_hashes.reserve(neigh.size());
			for (size_t k = 0; k < neigh.size(); ++k)
			{
				size_t v = neigh[k];

				if (v == p) continue;
				child_hashes.push_back(hashes[v]);
			}
			h = iso_hash_metadata(h, graph.nodes[u], match_values, match_labels, match_type_property);
			h = iso_hash_children(h, child_hashes);
			hashes[u] = iso_mix64(h);
		}
		out = hashes[start];
		return true;
	}

	int Ctree_iso::my_init(void *p)
	{
		this->name = "Ctree_iso";
		this->alias = "tree_iso";
		return 0;
	}

	Ctree_iso::Ctree_iso()
	{
		this->my_init();
	}

	Ctree_iso::~Ctree_iso()
	{
	}

	//Rooted isomorphism of the two subtrees rooted at a and b (child links only;
	//stale parent pointers are ignored).  Both trees are validated first: a null
	//root, null child, shared node or cycle returns false without computing an
	//answer.  Canonical ids come from one shared intern map, so equal root ids are
	//exact rooted isomorphism, not a hash comparison.
	bool Ctree_iso::rooted_isomorphic(const tree_node *a, const tree_node *b,
		bool match_values, bool match_labels, bool match_type_property)
	{
		Iso_graph graph_a;
		Iso_graph graph_b;
		std::map<Iso_key, size_t> intern;
		size_t id_a;
		size_t id_b;

		if (a == nullptr || b == nullptr) return false;
		if (!iso_build_graph(a, graph_a)) return false;
		if (a == b) return true;//valid non-empty tree, identical to itself
		if (!iso_build_graph(b, graph_b)) return false;
		if (graph_a.nodes.size() != graph_b.nodes.size()) return false;
		if (!iso_ids_at(graph_a, 0, match_values, match_labels, match_type_property, intern, id_a)) return false;
		if (!iso_ids_at(graph_b, 0, match_values, match_labels, match_type_property, intern, id_b)) return false;
		return id_a == id_b;
	}

	//Unrooted isomorphism of the two validated reachable trees.  Both trees are
	//rooted at their one or two centers (the center itself is re-rooted through
	//the undirected snapshot, not just its child subtree); one-center trees
	//compare their center-rooted id, two-center trees compare the unordered pair
	//of center-rooted ids.  Different center counts or node counts are not
	//isomorphic.
	bool Ctree_iso::isomorphic(const tree_node *a, const tree_node *b,
		bool match_values, bool match_labels, bool match_type_property)
	{
		Iso_graph graph_a;
		Iso_graph graph_b;
		std::vector<size_t> centers_a;
		std::vector<size_t> centers_b;
		std::map<Iso_key, size_t> intern;
		size_t a1;
		size_t a2;
		size_t b1;
		size_t b2;

		if (a == nullptr || b == nullptr) return false;
		if (!iso_build_graph(a, graph_a)) return false;
		if (a == b) return true;//valid non-empty tree, identical to itself
		if (!iso_build_graph(b, graph_b)) return false;
		if (graph_a.nodes.size() != graph_b.nodes.size()) return false;
		iso_centers(graph_a, centers_a);
		iso_centers(graph_b, centers_b);
		if (centers_a.size() != centers_b.size()) return false;
		if (centers_a.size() == 1)
		{
			if (!iso_ids_at(graph_a, centers_a[0], match_values, match_labels, match_type_property, intern, a1)) return false;
			if (!iso_ids_at(graph_b, centers_b[0], match_values, match_labels, match_type_property, intern, b1)) return false;
			return a1 == b1;
		}
		if (centers_a.size() != 2) return false;//a non-empty tree has one or two centers
		if (!iso_ids_at(graph_a, centers_a[0], match_values, match_labels, match_type_property, intern, a1)) return false;
		if (!iso_ids_at(graph_a, centers_a[1], match_values, match_labels, match_type_property, intern, a2)) return false;
		if (!iso_ids_at(graph_b, centers_b[0], match_values, match_labels, match_type_property, intern, b1)) return false;
		if (!iso_ids_at(graph_b, centers_b[1], match_values, match_labels, match_type_property, intern, b2)) return false;
		return (a1 == b1 && a2 == b2) || (a1 == b2 && a2 == b1);
	}

	//Rooted 64-bit structural hash of the subtree rooted at root (child links
	//only).  Null/invalid inputs (null child, shared node, cycle) return false and
	//leave out untouched.
	bool Ctree_iso::rooted_hash(const tree_node *root, unsigned long long &out,
		bool match_values, bool match_labels, bool match_type_property)
	{
		Iso_graph graph;
		unsigned long long h;

		if (root == nullptr) return false;
		if (!iso_build_graph(root, graph)) return false;
		if (!iso_hash_at(graph, 0, match_values, match_labels, match_type_property, h)) return false;
		out = h;
		return true;
	}

	//Unrooted 64-bit structural hash of the validated reachable tree.  One center
	//uses the rooted hash at that center directly; two centers combine the sorted
	//pair (min,max) with domain tags, so swapping or re-rooting the tree cannot
	//change the fingerprint.  Null/invalid inputs return false and leave out
	//untouched.
	bool Ctree_iso::hash(const tree_node *root, unsigned long long &out,
		bool match_values, bool match_labels, bool match_type_property)
	{
		Iso_graph graph;
		std::vector<size_t> centers;
		unsigned long long h;
		unsigned long long h1;
		unsigned long long h2;

		if (root == nullptr) return false;
		if (!iso_build_graph(root, graph)) return false;
		iso_centers(graph, centers);
		if (centers.size() == 1)
		{
			if (!iso_hash_at(graph, centers[0], match_values, match_labels, match_type_property, h)) return false;
			out = h;
			return true;
		}
		if (centers.size() != 2) return false;
		if (!iso_hash_at(graph, centers[0], match_values, match_labels, match_type_property, h1)) return false;
		if (!iso_hash_at(graph, centers[1], match_values, match_labels, match_type_property, h2)) return false;
		if (h1 > h2)
		{
			unsigned long long tmp = h1;

			h1 = h2;
			h2 = tmp;
		}
		h = iso_hash_combine(iso_hash_seed, 7ULL, h1);
		out = iso_hash_combine(h, 8ULL, h2);
		return true;
	}
}

#ifndef TREE_ISO_TEST
#define TREE_ISO_TEST 0//1
#endif

#if TREE_ISO_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_ISO_TEST\n\n";

	return 0;
}
#endif
