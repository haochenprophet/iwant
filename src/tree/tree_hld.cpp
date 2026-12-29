#include "tree_hld.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace
{
	//Map a node pointer to its index in the current HLD snapshot; false when
	//the pointer is null or not part of the indexed tree.
	static bool hld_lookup(const std::map<const tree_node *, size_t> &index,
		const tree_node *node, size_t &out)
	{
		std::map<const tree_node *, size_t>::const_iterator it;

		if (node == nullptr) return false;
		it = index.find(node);
		if (it == index.end()) return false;
		out = it->second;
		return true;
	}

	//Index of the parent of a child; only chain heads climb upward, so this
	//costs one map lookup per light edge.
	static bool hld_parent_of(const std::map<const tree_node *, size_t> &index,
		const std::vector<tree_node *> &parent, size_t child, size_t &out)
	{
		tree_node *p = parent[child];

		if (p == nullptr) return false;
		return hld_lookup(index, p, out);
	}

	//Split the inclusive a..b path into HLD position intervals, each one
	//inside a single heavy chain; there are O(log n) of them. Returns false
	//without writing segments when either endpoint is unknown. The closing
	//same-chain interval covers the LCA, so the intervals never overlap.
	static bool hld_path_segments(const std::map<const tree_node *, size_t> &index,
		const std::vector<tree_node *> &parent,
		const std::vector<int> &depth_value,
		const std::vector<size_t> &head,
		const std::vector<size_t> &position,
		const tree_node *a, const tree_node *b,
		std::vector<std::pair<int, int> > &segments)
	{
		size_t u;
		size_t v;
		size_t hu;
		size_t hv;
		size_t p;

		segments.clear();
		if (!hld_lookup(index, a, u)) return false;
		if (!hld_lookup(index, b, v)) return false;
		while (head[u] != head[v])
		{
			hu = head[u];
			hv = head[v];
			if (depth_value[hu] >= depth_value[hv])
			{
				segments.push_back(std::make_pair((int)position[hu], (int)position[u]));
				if (!hld_parent_of(index, parent, hu, p)) return false;
				u = p;
			}
			else
			{
				segments.push_back(std::make_pair((int)position[hv], (int)position[v]));
				if (!hld_parent_of(index, parent, hv, p)) return false;
				v = p;
			}
		}
		{
			size_t left = position[u];
			size_t right = position[v];

			if (left > right) std::swap(left, right);
			segments.push_back(std::make_pair((int)left, (int)right));
		}
		return true;
	}
}

int Ctree_hld::my_init(void *p)
{
	this->name = "Ctree_hld";
	this->alias = "tree_hld";
	return 0;
}

Ctree_hld::Ctree_hld()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->my_init();
}

//Construct an index for root; same contract as build().
Ctree_hld::Ctree_hld(tree_node *root)
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->my_init();
	this->build(root);
}

//The index only owns its containers and segment tree, never caller nodes.
Ctree_hld::~Ctree_hld()
{
	this->clear();
}

//Drop every derived array, the node map and the segment tree; the caller's
//tree_node objects stay untouched and the object may be rebuilt.
void Ctree_hld::clear()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->nodes.clear();
	this->parent.clear();
	this->depth_value.clear();
	this->subsize.clear();
	this->heavy.clear();
	this->head.clear();
	this->position.clear();
	this->order.clear();
	this->index.clear();
	this->seg.clear();
}

//Build the static HLD snapshot from child links (node->parent is ignored).
//The whole procedure is iterative, so a 100k-deep chain never touches the
//call stack. A null child, shared node or cycle means the reachable structure
//is not a tree: everything built so far is cleared and false is returned.
bool Ctree_hld::build(tree_node *root)
{
	return this->build(root, nullptr, nullptr);
}

bool Ctree_hld::build(tree_node *root, tree_hld_weight_fn weight, void *ctx)
{
	std::vector<size_t> parent_index;
	std::vector<size_t> pending;
	std::vector<size_t> child_begin;
	std::vector<size_t> child_count;
	std::vector<long long> values;
	std::vector<size_t> chain_stack;
	size_t n;
	size_t i;
	size_t timer;

	this->clear();
	if (root == nullptr) return true;

	this->root_node = root;
	this->nodes.push_back(root);
	this->parent.push_back(nullptr);
	this->depth_value.push_back(0);
	this->index[root] = 0;
	parent_index.push_back(SIZE_MAX);
	child_begin.push_back(0);
	child_count.push_back(0);
	this->max_depth_value = 0;
	pending.push_back(0);

	//Discover nodes from sub_node only. A parent always gets a smaller index
	//than its children, and a node's children receive consecutive indices in
	//sub_node order, which the later passes rely on.
	while (!pending.empty())
	{
		size_t u = pending.back();
		tree_node *u_node = this->nodes[u];
		size_t begin;
		size_t count = 0;
		int child_depth = this->depth_value[u] + 1;

		pending.pop_back();
		begin = this->nodes.size();
		for (tree_sub_node::const_iterator it = u_node->sub_node.begin(); it != u_node->sub_node.end(); ++it)
		{
			tree_node *c = (tree_node *)*it;
			size_t child_idx;

			if (c == nullptr || this->index.count(c) != 0)
			{
				//Null child, second appearance of a node, or an edge back to
				//an indexed node: reject and leave an empty index.
				this->clear();
				return false;
			}
			child_idx = this->nodes.size();
			this->index[c] = child_idx;
			this->nodes.push_back(c);
			this->parent.push_back(u_node);
			this->depth_value.push_back(child_depth);
			parent_index.push_back(u);
			child_begin.push_back(0);
			child_count.push_back(0);
			pending.push_back(child_idx);
			++count;
		}
		child_begin[u] = begin;
		child_count[u] = count;
		if (count > 0 && child_depth > this->max_depth_value) this->max_depth_value = child_depth;
	}

	n = this->nodes.size();
	//The segment tree addresses positions with int; refuse a size it cannot hold.
	if (n > (size_t)INT_MAX)
	{
		this->clear();
		return false;
	}

	//Bottom-up subtree sizes: descending index order visits every child before
	//its parent. Leaves stay 1.
	this->subsize.assign(n, 1);
	this->heavy.assign(n, SIZE_MAX);
	for (i = n; i > 1; --i)
	{
		size_t child = i - 1;

		this->subsize[parent_index[child]] += this->subsize[child];
	}
	//Heavy child = child with the largest subtree; children are visited in
	//sub_node order, so a strict compare keeps the first one on ties. Leaves
	//keep SIZE_MAX.
	for (i = 1; i < n; ++i)
	{
		size_t p = parent_index[i];

		if (this->heavy[p] == SIZE_MAX || this->subsize[i] > this->subsize[this->heavy[p]])
		{
			this->heavy[p] = i;
		}
	}

	//Iterative heavy-first DFS order. A chain is emitted top-down; light
	//children are stacked while walking it, in reverse child order and deeper
	//chains last, so popping reproduces recursive heavy-first DFS exactly and
	//every subtree occupies [position, position + subsize - 1].
	this->head.assign(n, 0);
	this->position.assign(n, 0);
	this->order.assign(n, nullptr);
	chain_stack.push_back(0);
	timer = 0;
	while (!chain_stack.empty())
	{
		size_t h = chain_stack.back();
		size_t u = h;

		chain_stack.pop_back();
		while (u != SIZE_MAX)
		{
			size_t hc = this->heavy[u];
			size_t begin = child_begin[u];
			size_t count = child_count[u];
			size_t k;

			this->head[u] = h;
			this->position[u] = timer;
			this->order[timer] = this->nodes[u];
			++timer;
			for (k = count; k > 0; --k)
			{
				size_t c = begin + k - 1;

				if (c != hc) chain_stack.push_back(c);
			}
			u = hc;
		}
	}
	if (timer != n)
	{
		//Defensive only: every node is reached exactly once by construction.
		this->clear();
		return false;
	}

	//Initial values in position order; node->value is read only here, unless a
	//payload-aware weight provider was supplied.
	values.assign(n, 0);
	for (i = 0; i < n; ++i)
	{
		values[this->position[i]] = (weight != nullptr) ? weight(ctx, this->nodes[i]) : this->nodes[i]->value;
	}
	this->seg.build(values);
	if (this->seg.size() != n)
	{
		this->clear();
		return false;
	}
	return true;
}

bool Ctree_hld::contains(const tree_node *node) const
{
	if (node == nullptr) return false;
	return this->index.count(node) != 0;
}

int Ctree_hld::depth(const tree_node *node) const
{
	size_t idx;

	if (!hld_lookup(this->index, node, idx)) return -1;
	return this->depth_value[idx];
}

size_t Ctree_hld::subtree_size(const tree_node *node) const
{
	size_t idx;

	if (!hld_lookup(this->index, node, idx)) return 0;
	return this->subsize[idx];
}

//Classic HLD LCA: jump the deeper chain head upward until both nodes share a
//chain, then the shallower node is the LCA. At most O(log n) light edges.
tree_node *Ctree_hld::lca(const tree_node *a, const tree_node *b) const
{
	size_t u;
	size_t v;
	size_t hu;
	size_t hv;
	size_t p;

	if (!hld_lookup(this->index, a, u)) return nullptr;
	if (!hld_lookup(this->index, b, v)) return nullptr;
	while (this->head[u] != this->head[v])
	{
		hu = this->head[u];
		hv = this->head[v];
		if (this->depth_value[hu] >= this->depth_value[hv])
		{
			if (!hld_parent_of(this->index, this->parent, hu, p)) return nullptr;
			u = p;
		}
		else
		{
			if (!hld_parent_of(this->index, this->parent, hv, p)) return nullptr;
			v = p;
		}
	}
	return (this->depth_value[u] <= this->depth_value[v]) ? this->nodes[u] : this->nodes[v];
}

int Ctree_hld::distance(const tree_node *a, const tree_node *b) const
{
	tree_node *l;
	int da;
	int db;

	l = this->lca(a, b);
	if (l == nullptr) return -1;
	da = this->depth(a);
	db = this->depth(b);
	if (da < 0 || db < 0) return -1;
	return da + db - 2 * this->depth(l);
}

//Climb from idx through chain positions; crossing a chain head subtracts the
//whole chain prefix and continues at the head's parent. Returns SIZE_MAX if
//the snapshot is inconsistent.
size_t Ctree_hld::kth_ancestor_index(size_t idx, size_t k) const
{
	size_t h;
	size_t steps;
	size_t p;

	while (k > 0)
	{
		h = this->head[idx];
		steps = (size_t)(this->depth_value[idx] - this->depth_value[h]);
		if (k <= steps)
		{
			//Same chain: positions grow by one per edge going downward.
			tree_node *ancestor = this->order[this->position[idx] - k];

			if (!hld_lookup(this->index, ancestor, p)) return SIZE_MAX;
			return p;
		}
		k -= steps + 1;
		if (!hld_parent_of(this->index, this->parent, h, p)) return SIZE_MAX;
		idx = p;
	}
	return idx;
}

tree_node *Ctree_hld::kth_ancestor(const tree_node *node, size_t k) const
{
	size_t idx;
	size_t result;

	if (!hld_lookup(this->index, node, idx)) return nullptr;
	if (k > (size_t)this->depth_value[idx]) return nullptr;
	result = this->kth_ancestor_index(idx, k);
	if (result >= this->nodes.size()) return nullptr;
	return this->nodes[result];
}

//0-based k-th node on a->b: walk k edges up from a while k stays on the
//a..lca segment, otherwise walk distance-k edges up from b.
tree_node *Ctree_hld::kth_on_path(const tree_node *a, const tree_node *b, size_t k) const
{
	tree_node *l;
	int da;
	int db;
	int dl;
	int d;
	int left_len;

	if (!this->contains(a) || !this->contains(b)) return nullptr;
	l = this->lca(a, b);
	if (l == nullptr) return nullptr;
	da = this->depth(a);
	db = this->depth(b);
	dl = this->depth(l);
	if (da < 0 || db < 0 || dl < 0) return nullptr;
	d = da + db - 2 * dl;
	if (k > (size_t)d) return nullptr;
	left_len = da - dl;
	if (k <= (size_t)left_len) return this->kth_ancestor(a, k);
	return this->kth_ancestor(b, (size_t)d - k);
}

//Assemble a..b as a..lca (inclusive, walking chains upward) followed by the
//reversed b..lca tail. Works without recursion or node->parent.
bool Ctree_hld::path_nodes(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out) const
{
	std::map<const tree_node *, size_t>::const_iterator il;
	std::vector<tree_node *> right;
	tree_node *l_node;
	size_t u;
	size_t v;
	size_t l;

	out.clear();
	if (!hld_lookup(this->index, a, u)) return false;
	if (!hld_lookup(this->index, b, v)) return false;
	l_node = this->lca(a, b);
	if (l_node == nullptr) return false;
	il = this->index.find(l_node);
	if (il == this->index.end()) return false;
	l = il->second;

	//a -> lca inclusive.
	while (this->head[u] != this->head[l])
	{
		size_t h = this->head[u];
		size_t pos_h = this->position[h];
		size_t pos_u = this->position[u];
		size_t p;
		size_t parent_idx;

		for (p = pos_u; ; --p)
		{
			out.push_back(this->order[p]);
			if (p == pos_h) break;
		}
		if (!hld_parent_of(this->index, this->parent, h, parent_idx)) return false;
		u = parent_idx;
	}
	{
		size_t pos_l = this->position[l];
		size_t p;

		for (p = this->position[u]; ; --p)
		{
			out.push_back(this->order[p]);
			if (p == pos_l) break;
		}
	}

	//b -> lca exclusive, collected upward and appended reversed.
	while (this->head[v] != this->head[l])
	{
		size_t h = this->head[v];
		size_t pos_h = this->position[h];
		size_t pos_v = this->position[v];
		size_t p;
		size_t parent_idx;

		for (p = pos_v; ; --p)
		{
			right.push_back(this->order[p]);
			if (p == pos_h) break;
		}
		if (!hld_parent_of(this->index, this->parent, h, parent_idx)) return false;
		v = parent_idx;
	}
	{
		size_t pos_l = this->position[l];
		size_t p;

		for (p = this->position[v]; p > pos_l; --p)
		{
			right.push_back(this->order[p]);
		}
	}
	for (size_t i = right.size(); i > 0; --i) out.push_back(right[i - 1]);
	return true;
}

//x lies on a..b exactly when dist(a,x) + dist(x,b) equals dist(a,b).
bool Ctree_hld::on_path(const tree_node *x, const tree_node *a, const tree_node *b) const
{
	int dax;
	int dxb;
	int dab;

	if (!this->contains(x) || !this->contains(a) || !this->contains(b)) return false;
	dax = this->distance(a, x);
	dxb = this->distance(x, b);
	dab = this->distance(a, b);
	if (dax < 0 || dxb < 0 || dab < 0) return false;
	return dax + dxb == dab;
}

//Range sum over the O(log n) chain intervals; each partial sum is already
//wrapped by the segment tree, so the accumulation wraps through unsigned
//arithmetic as well (no signed-overflow UB).
bool Ctree_hld::path_sum(const tree_node *a, const tree_node *b, long long &out) const
{
	std::vector<std::pair<int, int> > segments;
	long long total = 0;
	size_t i;

	if (!hld_path_segments(this->index, this->parent, this->depth_value,
		this->head, this->position, a, b, segments)) return false;
	for (i = 0; i < segments.size(); ++i)
	{
		long long part = 0;

		if (!this->seg.range_sum(segments[i].first, segments[i].second, part)) return false;
		total = (long long)((unsigned long long)total + (unsigned long long)part);
	}
	out = total;
	return true;
}

bool Ctree_hld::path_min(const tree_node *a, const tree_node *b, long long &out) const
{
	std::vector<std::pair<int, int> > segments;
	long long best = 0;
	bool have = false;
	size_t i;

	if (!hld_path_segments(this->index, this->parent, this->depth_value,
		this->head, this->position, a, b, segments)) return false;
	for (i = 0; i < segments.size(); ++i)
	{
		long long part = 0;

		if (!this->seg.range_min(segments[i].first, segments[i].second, part)) return false;
		if (!have || part < best)
		{
			best = part;
			have = true;
		}
	}
	if (!have) return false;
	out = best;
	return true;
}

bool Ctree_hld::path_max(const tree_node *a, const tree_node *b, long long &out) const
{
	std::vector<std::pair<int, int> > segments;
	long long best = 0;
	bool have = false;
	size_t i;

	if (!hld_path_segments(this->index, this->parent, this->depth_value,
		this->head, this->position, a, b, segments)) return false;
	for (i = 0; i < segments.size(); ++i)
	{
		long long part = 0;

		if (!this->seg.range_max(segments[i].first, segments[i].second, part)) return false;
		if (!have || part > best)
		{
			best = part;
			have = true;
		}
	}
	if (!have) return false;
	out = best;
	return true;
}

bool Ctree_hld::path_add(const tree_node *a, const tree_node *b, long long delta)
{
	std::vector<std::pair<int, int> > segments;
	size_t i;

	if (!hld_path_segments(this->index, this->parent, this->depth_value,
		this->head, this->position, a, b, segments)) return false;
	for (i = 0; i < segments.size(); ++i)
	{
		if (!this->seg.range_add(segments[i].first, segments[i].second, delta)) return false;
	}
	return true;
}

bool Ctree_hld::point_set(const tree_node *node, long long value)
{
	size_t idx;

	if (!hld_lookup(this->index, node, idx)) return false;
	return this->seg.point_set((int)this->position[idx], value);
}

bool Ctree_hld::point_add(const tree_node *node, long long delta)
{
	size_t idx;

	if (!hld_lookup(this->index, node, idx)) return false;
	return this->seg.point_add((int)this->position[idx], delta);
}

bool Ctree_hld::value_at(const tree_node *node, long long &out) const
{
	size_t idx;

	if (!hld_lookup(this->index, node, idx)) return false;
	return this->seg.value_at((int)this->position[idx], out);
}

bool Ctree_hld::subtree_sum(const tree_node *node, long long &out) const
{
	size_t idx;
	int left;
	int right;

	if (!hld_lookup(this->index, node, idx)) return false;
	left = (int)this->position[idx];
	right = (int)(this->position[idx] + this->subsize[idx] - 1);
	return this->seg.range_sum(left, right, out);
}

bool Ctree_hld::subtree_min(const tree_node *node, long long &out) const
{
	size_t idx;
	int left;
	int right;

	if (!hld_lookup(this->index, node, idx)) return false;
	left = (int)this->position[idx];
	right = (int)(this->position[idx] + this->subsize[idx] - 1);
	return this->seg.range_min(left, right, out);
}

bool Ctree_hld::subtree_max(const tree_node *node, long long &out) const
{
	size_t idx;
	int left;
	int right;

	if (!hld_lookup(this->index, node, idx)) return false;
	left = (int)this->position[idx];
	right = (int)(this->position[idx] + this->subsize[idx] - 1);
	return this->seg.range_max(left, right, out);
}

bool Ctree_hld::subtree_add(const tree_node *node, long long delta)
{
	size_t idx;
	int left;
	int right;

	if (!hld_lookup(this->index, node, idx)) return false;
	left = (int)this->position[idx];
	right = (int)(this->position[idx] + this->subsize[idx] - 1);
	return this->seg.range_add(left, right, delta);
}

#ifndef TREE_HLD_TEST
#define TREE_HLD_TEST 0//1
#endif

#if TREE_HLD_TEST
#include <iostream>
int main()
{
	Ctree_hld hld;
	tree_node root(1, "root");
	tree_node left(2, "left");
	tree_node right(3, "right");
	long long total = 0;

	root += &left;
	root += &right;
	hld.build(&root);
	hld.path_sum(&left, &right, total);
	std::cout << "Ctree_hld nodes=" << hld.size() << " path_sum=" << total << std::endl;
	return 0;
}
#endif
