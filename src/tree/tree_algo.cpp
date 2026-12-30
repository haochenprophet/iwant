#include "tree_algo.h"

#include <algorithm>
#include <climits>
#include <map>
#include <queue>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_algo {

	// ------------------------------------------------------------------
	// Internal helpers (all iterative; see tree_algo.h for public contracts).
	// ------------------------------------------------------------------

	static const tree_node *ta_left(const tree_node *n)
	{
		return (n != nullptr) ? n->child(0) : nullptr;
	}

	static const tree_node *ta_right(const tree_node *n)
	{
		return (n != nullptr) ? n->child(1) : nullptr;
	}

	//Two's-complement wrap helpers for legacy aggregate accumulators: values at
	//LLONG_MIN/LLONG_MAX stay defined (matching Ctree_generic G5 wrapping).
	static long long ta_add_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a + (unsigned long long)b);
	}

	// Collect nodes into postorder without recursion. Returns false when a
	// node has more than two children only if binary_strict is true? Not used
	// here; callers check child counts themselves.
	static void ta_collect_order(const tree_node *root, std::vector<const tree_node *> &order)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		std::vector<const tree_node *> reversed;

		order.clear();
		if (root == nullptr) return;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			reversed.push_back(n);
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		order.assign(reversed.rbegin(), reversed.rend());
	}

	// One BFS sweep for the diameter: returns the farthest node and optional
	// distance/parent info over the undirected tree reachable from start.
	static const tree_node *ta_bfs_farthest(
		const std::map<const tree_node *, std::vector<const tree_node *> > &adj,
		const tree_node *start,
		std::map<const tree_node *, const tree_node *> *parent_out,
		std::map<const tree_node *, int> *dist_out)
	{
		std::map<const tree_node *, int> dist;
		std::map<const tree_node *, const tree_node *> parent;
		std::queue<const tree_node *> q;
		const tree_node *farthest = start;
		int best = 0;

		if (start == nullptr) return nullptr;
		dist[start] = 0;
		q.push(start);
		while (!q.empty())
		{
			const tree_node *u = q.front();
			int du = dist[u];

			q.pop();
			if (du > best)
			{
				best = du;
				farthest = u;
			}
			std::map<const tree_node *, std::vector<const tree_node *> >::const_iterator ait = adj.find(u);
			if (ait == adj.end()) continue;
			for (size_t i = 0; i < ait->second.size(); ++i)
			{
				const tree_node *v = ait->second[i];
				if (v == nullptr || dist.count(v) != 0) continue;
				dist[v] = du + 1;
				parent[v] = u;
				q.push(v);
			}
		}
		if (parent_out != nullptr) *parent_out = parent;
		if (dist_out != nullptr) *dist_out = dist;
		return farthest;
	}

	static bool ta_has_extra_children(const tree_node *n)
	{
		return n != nullptr && n->sub_node_count() > 2;
	}

	static bool ta_is_binary_tree(const tree_node *root)
	{
		std::vector<const tree_node *> order;

		if (root == nullptr) return true;
		ta_collect_order(root, order);
		for (size_t i = 0; i < order.size(); ++i)
		{
			if (ta_has_extra_children(order[i])) return false;
		}
		return true;
	}

	// ------------------------------------------------------------------
	// Traversals
	// ------------------------------------------------------------------
	static void ta_preorder_rec(const tree_node *root, std::vector<tree_node *> &out)
	{
		if (root == nullptr) return;
		out.push_back(const_cast<tree_node *>(root));
		for (tree_sub_node::const_iterator it = root->sub_node.begin(); it != root->sub_node.end(); ++it)
		{
			const tree_node *c = (const tree_node *)*it;
			if (c != nullptr) ta_preorder_rec(c, out);
		}
	}

	static void ta_postorder_rec(const tree_node *root, std::vector<tree_node *> &out)
	{
		if (root == nullptr) return;
		for (tree_sub_node::const_iterator it = root->sub_node.begin(); it != root->sub_node.end(); ++it)
		{
			const tree_node *c = (const tree_node *)*it;
			if (c != nullptr) ta_postorder_rec(c, out);
		}
		out.push_back(const_cast<tree_node *>(root));
	}

	static void ta_inorder_rec(const tree_node *root, std::vector<tree_node *> &out)
	{
		if (root == nullptr) return;
		ta_inorder_rec(ta_left(root), out);
		out.push_back(const_cast<tree_node *>(root));
		ta_inorder_rec(ta_right(root), out);
	}


	void Ctree_algo::preorder(const tree_node *root, std::vector<tree_node *> &out)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;

		out.clear();
		if (root == nullptr) return;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			out.push_back(const_cast<tree_node *>(n));
			for (tree_sub_node::const_reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
	}

	void Ctree_algo::postorder(const tree_node *root, std::vector<tree_node *> &out)
	{
		std::set<const tree_node *> seen;
		std::vector<std::pair<const tree_node *, bool> > stack;

		out.clear();
		if (root == nullptr) return;
		stack.push_back(std::make_pair(root, false));
		while (!stack.empty())
		{
			const tree_node *n = stack.back().first;
			bool expanded = stack.back().second;

			stack.pop_back();
			if (n == nullptr) continue;
			if (!expanded)
			{
				if (seen.count(n) != 0) continue;
				seen.insert(n);
				stack.push_back(std::make_pair(n, true));
				for (int i = (int)n->sub_node.size() - 1; i >= 0; --i)
				{
					const tree_node *c = n->child((size_t)i);
					if (c != nullptr) stack.push_back(std::make_pair(c, false));
				}
			}
			else
			{
				out.push_back(const_cast<tree_node *>(n));
			}
		}
	}

	void Ctree_algo::level_order(const tree_node *root, std::vector<tree_node *> &out)
	{
		std::queue<const tree_node *> q;
		std::set<const tree_node *> seen;

		out.clear();
		if (root == nullptr) return;
		seen.insert(root);
		q.push(root);
		while (!q.empty())
		{
			const tree_node *n = q.front();

			q.pop();
			out.push_back(const_cast<tree_node *>(n));
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c == nullptr || seen.count(c) != 0) continue;
				seen.insert(c);
				q.push(c);
			}
		}
	}

	void Ctree_algo::inorder(const tree_node *root, std::vector<tree_node *> &out)
	{
		std::vector<const tree_node *> stack;
		std::set<const tree_node *> seen;
		const tree_node *cur = root;

		out.clear();
		while (cur != nullptr || !stack.empty())
		{
			while (cur != nullptr)
			{
				if (seen.count(cur) != 0)
				{
					cur = nullptr;
					break;
				}
				seen.insert(cur);
				stack.push_back(cur);
				cur = ta_left(cur);
			}
			if (stack.empty()) break;
			cur = stack.back();
			stack.pop_back();
			out.push_back(const_cast<tree_node *>(cur));
			cur = ta_right(cur);
		}
	}

	void Ctree_algo::preorder_recursive(const tree_node *root, std::vector<tree_node *> &out)
	{
		out.clear();
		ta_preorder_rec(root, out);
	}

	void Ctree_algo::postorder_recursive(const tree_node *root, std::vector<tree_node *> &out)
	{
		out.clear();
		ta_postorder_rec(root, out);
	}

	void Ctree_algo::inorder_recursive(const tree_node *root, std::vector<tree_node *> &out)
	{
		out.clear();
		ta_inorder_rec(root, out);
	}

	// ------------------------------------------------------------------
	// Basic measurements
	// ------------------------------------------------------------------

	size_t Ctree_algo::size(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		size_t count = 0;

		if (root == nullptr) return 0;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			++count;
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		return count;
	}

	int Ctree_algo::height(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<std::pair<const tree_node *, int> > stack;
		int best = 0;

		if (root == nullptr) return 0;
		stack.push_back(std::make_pair(root, 1));
		while (!stack.empty())
		{
			const tree_node *n = stack.back().first;
			int d = stack.back().second;

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			if (d > best) best = d;
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(std::make_pair(c, d + 1));
			}
		}
		return best;
	}

	size_t Ctree_algo::leaves(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		size_t count = 0;

		if (root == nullptr) return 0;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			if (n->sub_node.empty()) ++count;
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		return count;
	}

	int Ctree_algo::degree(const tree_node *node)
	{
		return (node == nullptr) ? 0 : (int)node->sub_node_count();
	}

	int Ctree_algo::depth(const tree_node *node)
	{
		return (node == nullptr) ? -1 : node->depth();
	}

	size_t Ctree_algo::max_width(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> current;
		std::vector<const tree_node *> next;
		size_t best = 0;

		if (root == nullptr) return 0;
		seen.insert(root);
		current.push_back(root);
		while (!current.empty())
		{
			if (current.size() > best) best = current.size();
			next.clear();
			for (size_t i = 0; i < current.size(); ++i)
			{
				const tree_node *n = current[i];

				for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
				{
					const tree_node *c = (const tree_node *)*it;
					if (c == nullptr || seen.count(c) != 0) continue;
					seen.insert(c);
					next.push_back(c);
				}
			}
			current.swap(next);
		}
		return best;
	}

	long long Ctree_algo::sum_depths(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<std::pair<const tree_node *, int> > stack;
		long long total = 0;

		if (root == nullptr) return 0;
		stack.push_back(std::make_pair(root, 0));
		while (!stack.empty())
		{
			const tree_node *n = stack.back().first;
			int d = stack.back().second;

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			total = ta_add_wrap(total, (long long)d);
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(std::make_pair(c, d + 1));
			}
		}
		return total;
	}

	// ------------------------------------------------------------------
	// Paths / LCA
	// ------------------------------------------------------------------

	tree_node *Ctree_algo::lca(tree_node *a, tree_node *b)
	{
		std::set<const tree_node *> path_a;
		std::set<const tree_node *> seen_b;
		tree_node *cur;

		if (a == nullptr || b == nullptr) return nullptr;
		for (cur = a; cur != nullptr && path_a.count(cur) == 0; cur = cur->parent)
		{
			path_a.insert(cur);
		}
		for (cur = b; cur != nullptr && seen_b.count(cur) == 0; cur = cur->parent)
		{
			if (path_a.count(cur) != 0) return cur;
			seen_b.insert(cur);
		}
		return nullptr;
	}

	int Ctree_algo::distance(const tree_node *a, const tree_node *b)
	{
		tree_node *l;
		int da;
		int db;

		if (a == nullptr || b == nullptr) return -1;
		l = Ctree_algo::lca(const_cast<tree_node *>(a), const_cast<tree_node *>(b));
		if (l == nullptr) return -1;
		da = Ctree_algo::depth(a);
		db = Ctree_algo::depth(b);
		return da + db - 2 * Ctree_algo::depth(l);
	}

	bool Ctree_algo::path_between(const tree_node *a, const tree_node *b,
		std::vector<tree_node *> &path)
	{
		tree_node *l;
		std::vector<tree_node *> left_part;
		std::vector<tree_node *> right_part;
		const tree_node *cur;

		path.clear();
		if (a == nullptr || b == nullptr) return false;
		l = Ctree_algo::lca(const_cast<tree_node *>(a), const_cast<tree_node *>(b));
		if (l == nullptr) return false;
		for (cur = a; cur != nullptr && cur != l; cur = cur->parent) left_part.push_back(const_cast<tree_node *>(cur));
		if (cur != l) return false;
		left_part.push_back(l);
		for (cur = b; cur != nullptr && cur != l; cur = cur->parent) right_part.push_back(const_cast<tree_node *>(cur));
		if (cur != l) return false;
		for (size_t i = 0; i < left_part.size(); ++i) path.push_back(left_part[i]);
		for (size_t i = right_part.size(); i > 0; --i) path.push_back(right_part[i - 1]);
		return true;
	}

	void Ctree_algo::ancestors(const tree_node *node, std::vector<tree_node *> &out)
	{
		std::set<const tree_node *> seen;
		const tree_node *cur;

		out.clear();
		if (node == nullptr) return;
		for (cur = node->parent; cur != nullptr && seen.count(cur) == 0; cur = cur->parent)
		{
			seen.insert(cur);
			out.push_back(const_cast<tree_node *>(cur));
		}
	}

	bool Ctree_algo::is_ancestor(const tree_node *a, const tree_node *b)
	{
		if (a == nullptr || b == nullptr) return false;
		return a->is_ancestor_of(b);
	}

	size_t Ctree_algo::subtree_size(const tree_node *node)
	{
		return Ctree_algo::size(node);
	}

	// ------------------------------------------------------------------
	// Diameter / centers / centroid
	// ------------------------------------------------------------------

	int Ctree_algo::diameter(const tree_node *root, std::vector<tree_node *> *path)
	{
		std::map<const tree_node *, std::vector<const tree_node *> > adj;
		std::set<const tree_node *> reachable;
		std::vector<const tree_node *> stack;
		std::vector<const tree_node *> order;
		std::map<const tree_node *, const tree_node *> parent;
		const tree_node *u;
		const tree_node *v;
		int best;

		if (path != nullptr) path->clear();
		if (root == nullptr) return 0;
		//Reachable node set via child links.
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || reachable.count(n) != 0) continue;
			reachable.insert(n);
			order.push_back(n);
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		//Undirected adjacency restricted to the reachable set.
		for (size_t i = 0; i < order.size(); ++i)
		{
			const tree_node *n = order[i];
			std::vector<const tree_node *> &edges = adj[n];

			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr && reachable.count(c) != 0)
				{
					edges.push_back(c);
					adj[c].push_back(n);
				}
			}
		}
		//Two BFS sweeps on the unweighted tree.
		u = ta_bfs_farthest(adj, root, nullptr, nullptr);
		v = ta_bfs_farthest(adj, u, &parent, nullptr);
		if (path != nullptr)
		{
			const tree_node *cur = v;

			while (cur != nullptr)
			{
				path->push_back(const_cast<tree_node *>(cur));
				if (cur == u) break;
				std::map<const tree_node *, const tree_node *>::const_iterator pit = parent.find(cur);
				if (pit == parent.end()) break;
				cur = pit->second;
			}
			std::reverse(path->begin(), path->end());
		}
		best = (u == nullptr || v == nullptr) ? 0 : Ctree_algo::distance(u, v);
		return best;
	}

	void Ctree_algo::centers(const tree_node *root, std::vector<tree_node *> &out)
	{
		std::vector<tree_node *> path;

		out.clear();
		if (root == nullptr) return;
		Ctree_algo::diameter(root, &path);
		if (path.empty())
		{
			out.push_back(const_cast<tree_node *>(root));
			return;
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

	tree_node *Ctree_algo::center(const tree_node *root)
	{
		std::vector<tree_node *> cs;

		Ctree_algo::centers(root, cs);
		return cs.empty() ? nullptr : cs[0];
	}

	tree_node *Ctree_algo::centroid(const tree_node *root)
	{
		std::vector<const tree_node *> pre;
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		std::map<const tree_node *, size_t> sub;
		size_t total;
		const tree_node *best_node = nullptr;
		size_t best_part = 0;

		if (root == nullptr) return nullptr;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			pre.push_back(n);
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		total = pre.size();
		for (size_t i = pre.size(); i > 0; --i)
		{
			const tree_node *n = pre[i - 1];
			size_t s = 1;

			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c == nullptr || seen.count(c) == 0) continue;
				std::map<const tree_node *, size_t>::const_iterator sit = sub.find(c);
				if (sit != sub.end()) s += sit->second;
			}
			sub[n] = s;
		}
		best_part = total;
		for (size_t i = 0; i < pre.size(); ++i)
		{
			const tree_node *n = pre[i];
			std::map<const tree_node *, size_t>::const_iterator sit = sub.find(n);
			size_t own = (sit != sub.end()) ? sit->second : 0;
			size_t max_part = total - own;

			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				std::map<const tree_node *, size_t>::const_iterator cs = sub.find(c);
				if (cs != sub.end() && cs->second > max_part) max_part = cs->second;
			}
			if (max_part < best_part)
			{
				best_part = max_part;
				best_node = n;
			}
		}
		return const_cast<tree_node *>(best_node);
	}

	// ------------------------------------------------------------------
	// Weighted tree DP
	// ------------------------------------------------------------------

	long long Ctree_algo::max_path_sum(const tree_node *root)
	{
		std::vector<const tree_node *> post;
		std::map<const tree_node *, long long> gain;
		bool have = false;
		long long best = 0;

		if (root == nullptr) return 0;
		ta_collect_order(root, post);
		for (size_t i = 0; i < post.size(); ++i)
		{
			const tree_node *n = post[i];
			long long top1 = 0;
			long long top2 = 0;
			long long through;

			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				std::map<const tree_node *, long long>::const_iterator git = gain.find(c);
				long long g = (git == gain.end()) ? 0 : git->second;
				if (g < 0) g = 0;
				if (g >= top1)
				{
					top2 = top1;
					top1 = g;
				}
				else if (g > top2)
				{
					top2 = g;
				}
			}
			through = ta_add_wrap(ta_add_wrap(n->value, top1), top2);
			if (!have || through > best)
			{
				best = through;
				have = true;
			}
			gain[n] = ta_add_wrap(n->value, top1);
		}
		return best;
	}

	long long Ctree_algo::tree_max_independent_set(const tree_node *root)
	{
		std::vector<const tree_node *> post;
		std::map<const tree_node *, long long> include_dp;
		std::map<const tree_node *, long long> exclude_dp;
		long long answer;

		if (root == nullptr) return 0;
		ta_collect_order(root, post);
		for (size_t i = 0; i < post.size(); ++i)
		{
			const tree_node *n = post[i];
			long long inc = n->value;
			long long exc = 0;

			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				std::map<const tree_node *, long long>::const_iterator ii = include_dp.find(c);
				std::map<const tree_node *, long long>::const_iterator ei = exclude_dp.find(c);
				long long ci = (ii == include_dp.end()) ? 0 : ii->second;
				long long ce = (ei == exclude_dp.end()) ? 0 : ei->second;

				inc = ta_add_wrap(inc, ce);
				exc = ta_add_wrap(exc, (ci > ce) ? ci : ce);
			}
			include_dp[n] = inc;
			exclude_dp[n] = exc;
		}
		answer = include_dp[root] > exclude_dp[root] ? include_dp[root] : exclude_dp[root];
		return answer > 0 ? answer : 0;
	}

	// ------------------------------------------------------------------
	// Binary-tree properties / transforms
	// ------------------------------------------------------------------

	bool Ctree_algo::is_balanced(const tree_node *root)
	{
		std::vector<const tree_node *> order;
		std::map<const tree_node *, int> h;

		if (root == nullptr) return true;
		if (!ta_is_binary_tree(root)) return false;
		ta_collect_order(root, order);
		for (size_t i = 0; i < order.size(); ++i)
		{
			const tree_node *n = order[i];
			const tree_node *l = ta_left(n);
			const tree_node *r = ta_right(n);
			int hl = (l == nullptr) ? 0 : h[l];
			int hr = (r == nullptr) ? 0 : h[r];
			int diff = hl - hr;

			if (diff < 0) diff = -diff;
			if (diff > 1) return false;
			h[n] = 1 + (hl > hr ? hl : hr);
		}
		return true;
	}

	bool Ctree_algo::is_full(const tree_node *root)
	{
		std::vector<const tree_node *> order;

		if (root == nullptr) return true;
		ta_collect_order(root, order);
		for (size_t i = 0; i < order.size(); ++i)
		{
			size_t cnt = order[i]->sub_node_count();

			if (cnt != 0 && cnt != 2) return false;
		}
		return true;
	}

	bool Ctree_algo::is_complete(const tree_node *root)
	{
		std::queue<const tree_node *> q;
		bool seen_null = false;

		if (root == nullptr) return true;
		if (!ta_is_binary_tree(root)) return false;
		q.push(root);
		while (!q.empty())
		{
			const tree_node *n = q.front();

			q.pop();
			if (n == nullptr)
			{
				seen_null = true;
				continue;
			}
			if (seen_null) return false;
			q.push(ta_left(n));
			q.push(ta_right(n));
		}
		return true;
	}

	bool Ctree_algo::is_perfect(const tree_node *root)
	{
		int h;
		size_t s;

		if (root == nullptr) return true;
		if (!Ctree_algo::is_full(root)) return false;
		h = Ctree_algo::height(root);
		if (h <= 0 || h >= (int)(sizeof(size_t) * 8)) return false;
		s = Ctree_algo::size(root);
		return s == (((size_t)1 << h) - 1);
	}

	bool Ctree_algo::is_bst(const tree_node *root)
	{
		std::vector<tree_node *> nodes;
		bool have_prev = false;
		long long prev = 0;

		if (root == nullptr) return true;
		if (!ta_is_binary_tree(root)) return false;
		Ctree_algo::inorder(root, nodes);
		if (nodes.size() != Ctree_algo::size(root)) return false;
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			if (have_prev && nodes[i]->value <= prev) return false;
			prev = nodes[i]->value;
			have_prev = true;
		}
		return true;
	}

	bool Ctree_algo::is_symmetric(const tree_node *root)
	{
		std::vector<std::pair<const tree_node *, const tree_node *> > stack;

		if (root == nullptr) return true;
		if (!ta_is_binary_tree(root)) return false;
		stack.push_back(std::make_pair(ta_left(root), ta_right(root)));
		while (!stack.empty())
		{
			const tree_node *a = stack.back().first;
			const tree_node *b = stack.back().second;

			stack.pop_back();
			if (a == nullptr && b == nullptr) continue;
			if (a == nullptr || b == nullptr) return false;
			if (a->value != b->value) return false;
			if (a->sub_node_count() != b->sub_node_count()) return false;
			if (a->sub_node_count() > 2 || b->sub_node_count() > 2) return false;
			stack.push_back(std::make_pair(ta_left(a), ta_right(b)));
			stack.push_back(std::make_pair(ta_right(a), ta_left(b)));
		}
		return true;
	}

	void Ctree_algo::mirror(tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<tree_node *> stack;

		if (root == nullptr) return;
		stack.push_back(root);
		while (!stack.empty())
		{
			tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			std::reverse(n->sub_node.begin(), n->sub_node.end());
			for (tree_sub_node::iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				tree_node *c = (tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
	}

	// ------------------------------------------------------------------
	// Search / structure utilities
	// ------------------------------------------------------------------

	tree_node *Ctree_algo::find(const tree_node *root, long long value)
	{
		std::set<const tree_node *> seen;
		std::vector<const tree_node *> stack;

		if (root == nullptr) return nullptr;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			if (n->value == value) return const_cast<tree_node *>(n);
			for (tree_sub_node::const_reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c != nullptr) stack.push_back(c);
			}
		}
		return nullptr;
	}

	bool Ctree_algo::equal(const tree_node *a, const tree_node *b)
	{
		std::vector<std::pair<const tree_node *, const tree_node *> > stack;
		std::set<std::pair<const tree_node *, const tree_node *> > seen;

		if (a == nullptr && b == nullptr) return true;
		if (a == nullptr || b == nullptr) return false;
		stack.push_back(std::make_pair(a, b));
		while (!stack.empty())
		{
			const tree_node *x = stack.back().first;
			const tree_node *y = stack.back().second;
			std::pair<const tree_node *, const tree_node *> pair_key;

			stack.pop_back();
			if (x == nullptr && y == nullptr) continue;
			if (x == nullptr || y == nullptr) return false;
			pair_key = std::make_pair(x, y);
			if (!seen.insert(pair_key).second) continue;//repeated/cyclic pair already verified
			if (x->value != y->value || x->label != y->label ||
				x->type != y->type || x->property != y->property) return false;
			if (x->sub_node_count() != y->sub_node_count()) return false;
			for (size_t i = 0; i < x->sub_node_count(); ++i)
			{
				stack.push_back(std::make_pair(x->child(i), y->child(i)));
			}
		}
		return true;
	}

	bool Ctree_algo::has_cycle(const tree_node *root)
	{
		std::set<const tree_node *> seen;
		std::vector<std::pair<const tree_node *, const tree_node *> > stack;

		if (root == nullptr) return false;
		stack.push_back(std::make_pair(root, root->parent));
		while (!stack.empty())
		{
			const tree_node *n = stack.back().first;
			const tree_node *expected_parent = stack.back().second;

			stack.pop_back();
			if (n == nullptr) return true;
			if (seen.count(n) != 0) return true;
			seen.insert(n);
			if (n->parent != expected_parent) return true;
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;
				if (c == nullptr) return true;
				stack.push_back(std::make_pair(c, n));
			}
		}
		//A root's parent chain must not re-enter the subtree (or loop).
		{
			std::set<const tree_node *> up;
			const tree_node *p = root->parent;

			while (p != nullptr)
			{
				if (seen.count(p) != 0 || up.count(p) != 0) return true;
				up.insert(p);
				p = p->parent;
			}
		}
		return false;
	}
}

int Ctree_algo::my_init(void *p)
{
	this->name = "Ctree_algo";
	this->alias = "tree_algo";
	return 0;
}

Ctree_algo::Ctree_algo()
{
	this->my_init();
}

Ctree_algo::~Ctree_algo()
{
}

#ifndef TREE_ALGO_TEST
#define TREE_ALGO_TEST 0//1
#endif

#if TREE_ALGO_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
