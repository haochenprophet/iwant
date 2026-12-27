#include "tree_lca.h"

#include <map>
#include <utility>
#include <vector>

int Ctree_lca::my_init(void *p)
{
	this->name = "Ctree_lca";
	this->alias = "tree_lca";
	return 0;
}

Ctree_lca::Ctree_lca()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->my_init();
}

//Construct an index for root; same contract as build().
Ctree_lca::Ctree_lca(tree_node *root)
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->my_init();
	this->build(root);
}

//The index only owns its vectors/map, never the caller's tree_node objects.
Ctree_lca::~Ctree_lca()
{
	this->clear();
}

//Drop every derived array; nodes stay alive and the object may be rebuilt.
void Ctree_lca::clear()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->nodes.clear();
	this->depth_value.clear();
	this->up.clear();
	this->index.clear();
}

//Build the depth/parent arrays and the binary-lifting table from child links.
//The walk is iterative (a 100k-deep chain must not touch the call stack) and
//only reads sub_node, so stale parent pointers cannot mislead or break it.
//Any null child, shared node or back edge means the reachable structure is not
//a tree: the partial index is cleared and build returns false.
bool Ctree_lca::build(tree_node *root)
{
	std::vector<size_t> parent_index;
	std::vector<tree_node *> pending;
	size_t n;
	size_t log;
	size_t i;
	size_t k;

	this->clear();
	if (root == nullptr) return true;

	//Pre-order assignment: the root is node 0 and is its own parent, and each
	//child receives its index before it is pushed, so parent_index[i] is always
	//already known when node i is created.
	this->root_node = root;
	this->nodes.push_back(root);
	this->depth_value.push_back(0);
	this->index[root] = 0;
	parent_index.push_back(0);
	this->max_depth_value = 0;
	pending.push_back(root);
	while (!pending.empty())
	{
		tree_node *u = pending.back();
		size_t u_index = this->index[u];
		int u_depth = this->depth_value[u_index];

		pending.pop_back();
		for (tree_sub_node::const_iterator it = u->sub_node.begin(); it != u->sub_node.end(); ++it)
		{
			tree_node *c = (tree_node *)*it;

			if (c == nullptr || this->index.count(c) != 0)
			{
				//Null child, second appearance of a node, or an edge back to an
				//already indexed ancestor: reject and leave an empty index.
				this->clear();
				return false;
			}
			this->index[c] = this->nodes.size();
			this->nodes.push_back(c);
			this->depth_value.push_back(u_depth + 1);
			parent_index.push_back(u_index);
			if (u_depth + 1 > this->max_depth_value) this->max_depth_value = u_depth + 1;
			pending.push_back(c);
		}
	}

	n = this->nodes.size();
	//LOG lifting levels: 2^(LOG-1) <= n < 2^LOG, so any ancestor distance up
	//to n-1 is covered. A single node needs exactly one level (up[0][0] = 0).
	log = 1;
	while (log < sizeof(size_t) * 8 && ((size_t)1 << log) <= n) ++log;
	this->up.assign(log, std::vector<size_t>(n, 0));
	for (i = 0; i < n; ++i) this->up[0][i] = parent_index[i];
	for (k = 1; k < log; ++k)
	{
		for (i = 0; i < n; ++i)
		{
			this->up[k][i] = this->up[k - 1][this->up[k - 1][i]];
		}
	}
	return true;
}

bool Ctree_lca::contains(const tree_node *node) const
{
	if (node == nullptr) return false;
	return this->index.count(node) != 0;
}

int Ctree_lca::depth(const tree_node *node) const
{
	std::map<const tree_node *, size_t>::const_iterator it;

	if (node == nullptr) return -1;
	it = this->index.find(node);
	if (it == this->index.end()) return -1;
	return this->depth_value[it->second];
}

//Raise the deeper endpoint to the shallower depth, then lift both together
//while their 2^k ancestors differ; the parent of the meeting point is the LCA.
tree_node *Ctree_lca::lca(const tree_node *a, const tree_node *b) const
{
	std::map<const tree_node *, size_t>::const_iterator ia;
	std::map<const tree_node *, size_t>::const_iterator ib;
	size_t u;
	size_t v;
	int da;
	int db;
	int diff;

	if (a == nullptr || b == nullptr) return nullptr;
	ia = this->index.find(a);
	ib = this->index.find(b);
	if (ia == this->index.end() || ib == this->index.end()) return nullptr;
	u = ia->second;
	v = ib->second;
	da = this->depth_value[u];
	db = this->depth_value[v];
	if (da < db)
	{
		std::swap(u, v);
		std::swap(da, db);
	}
	diff = da - db;
	for (size_t k = 0; diff > 0; ++k, diff >>= 1)
	{
		if ((diff & 1) != 0) u = this->up[k][u];
	}
	if (u == v) return this->nodes[u];
	for (size_t k = this->up.size(); k > 0; --k)
	{
		if (this->up[k - 1][u] != this->up[k - 1][v])
		{
			u = this->up[k - 1][u];
			v = this->up[k - 1][v];
		}
	}
	return this->nodes[this->up[0][u]];
}

int Ctree_lca::distance(const tree_node *a, const tree_node *b) const
{
	tree_node *l;
	int da;
	int db;

	if (a == nullptr || b == nullptr) return -1;
	l = this->lca(a, b);
	if (l == nullptr) return -1;
	da = this->depth(a);
	db = this->depth(b);
	if (da < 0 || db < 0) return -1;
	return da + db - 2 * this->depth(l);
}

//Climb k edges by consuming the set bits of k from the lifting table.
tree_node *Ctree_lca::kth_ancestor(const tree_node *node, size_t k) const
{
	std::map<const tree_node *, size_t>::const_iterator it;
	size_t v;
	int d;
	size_t bit;

	if (node == nullptr) return nullptr;
	it = this->index.find(node);
	if (it == this->index.end()) return nullptr;
	v = it->second;
	d = this->depth_value[v];
	if (k > (size_t)d) return nullptr;
	bit = 0;
	while (k > 0)
	{
		if (bit >= this->up.size()) return nullptr;//unreachable: k <= depth < 2^LOG
		if ((k & 1) != 0) v = this->up[bit][v];
		k >>= 1;
		++bit;
	}
	return this->nodes[v];
}

tree_node *Ctree_lca::node_at_depth(const tree_node *node, int target_depth) const
{
	int d;

	if (node == nullptr) return nullptr;
	d = this->depth(node);
	if (d < 0) return nullptr;
	if (target_depth < 0 || target_depth > d) return nullptr;
	return this->kth_ancestor(node, (size_t)(d - target_depth));
}

//Assemble the a..b path from the height-0 parent row of the lifting table, so
//it stays valid even when tree_node::parent was not maintained. Cost is
//O(path length) after the O(log n) LCA lookup.
bool Ctree_lca::path(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out) const
{
	std::map<const tree_node *, size_t>::const_iterator ia;
	std::map<const tree_node *, size_t>::const_iterator ib;
	std::map<const tree_node *, size_t>::const_iterator il;
	std::vector<tree_node *> right_part;
	tree_node *l;
	size_t u;
	size_t v;
	size_t li;
	size_t i;

	out.clear();
	if (a == nullptr || b == nullptr) return false;
	ia = this->index.find(a);
	ib = this->index.find(b);
	if (ia == this->index.end() || ib == this->index.end()) return false;
	l = this->lca(a, b);
	if (l == nullptr) return false;
	il = this->index.find(l);
	if (il == this->index.end()) return false;
	li = il->second;
	u = ia->second;
	while (u != li)
	{
		out.push_back(this->nodes[u]);
		u = this->up[0][u];
	}
	out.push_back(l);
	v = ib->second;
	while (v != li)
	{
		right_part.push_back(this->nodes[v]);
		v = this->up[0][v];
	}
	for (i = right_part.size(); i > 0; --i) out.push_back(right_part[i - 1]);
	return true;
}

tree_node *Ctree_lca::path_kth(const tree_node *a, const tree_node *b, size_t k) const
{
	tree_node *l;
	int d;
	int left_len;

	if (a == nullptr || b == nullptr) return nullptr;
	if (!this->contains(a) || !this->contains(b)) return nullptr;
	l = this->lca(a, b);
	if (l == nullptr) return nullptr;
	d = this->distance(a, b);
	if (d < 0) return nullptr;
	if (k > (size_t)d) return nullptr;
	left_len = this->depth(a) - this->depth(l);
	if (k <= (size_t)left_len) return this->kth_ancestor(a, k);
	return this->kth_ancestor(b, (size_t)d - k);
}

//x lies on a..b exactly when dist(a,x) + dist(x,b) equals dist(a,b).
bool Ctree_lca::on_path(const tree_node *x, const tree_node *a, const tree_node *b) const
{
	int dax;
	int dxb;
	int dab;

	if (x == nullptr || a == nullptr || b == nullptr) return false;
	if (!this->contains(x) || !this->contains(a) || !this->contains(b)) return false;
	dax = this->distance(a, x);
	dxb = this->distance(x, b);
	dab = this->distance(a, b);
	if (dax < 0 || dxb < 0 || dab < 0) return false;
	return dax + dxb == dab;
}

#ifndef TREE_LCA_TEST
#define TREE_LCA_TEST 0//1
#endif

#if TREE_LCA_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_LCA_TEST\n\n";

	return 0;
}
#endif
