#ifndef TREE_HLD_H
#define TREE_HLD_H

#include "object/object.h"
#include "tree_node.h"
#include "tree_segment.h"

#include <map>
#include <vector>

namespace n_tree_hld {

	// Optional weight projection used by the payload-aware build overload (G5):
	// initial node weight = weight(ctx, node); when null, node->value is used.
	typedef long long (*tree_hld_weight_fn)(void *ctx, const tree_node *node);

	// Static heavy-light decomposition over a rooted tree_node tree with node
	// values (initial value = node->value, or weight(ctx,node) for the provider
	// overload). build(root) walks child links
	// iteratively (rejects cycles/shared nodes/null children) and assigns
	// parent/depth/subtree-size/heavy-child/head/position (heavy-first DFS order,
	// so every subtree is a contiguous position range). An internal lazy segment
	// tree stores values in position order: path sum/min/max/add are O(log^2 n),
	// point/subtree operations O(log n), lca/kth_ancestor/kth_on_path O(log n)
	// (number of light edges). The index is a snapshot pointing to caller-owned
	// nodes; it never deletes them; rebuild after changing tree topology.
	// Node values after build live in the HLD segment tree (node->value is not
	// modified by point/path/subtree updates). build(nullptr) gives empty index.
	class Ctree_hld :public Object
	{
	public:
		Ctree_hld();
		explicit Ctree_hld(tree_node *root);
		~Ctree_hld();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_hld); }

		// Returns false (and clears the index) on cycle, shared node or null child.
		bool build(tree_node *root);
		// Payload-aware build: initial value of each node is weight(ctx, node);
		// a null weight falls back to node->value (equivalent to build(root));
		// structural semantics are identical.
		bool build(tree_node *root, tree_hld_weight_fn weight, void *ctx);
		void clear();
		bool empty() const { return this->nodes.empty(); }
		size_t size() const { return this->nodes.size(); }
		tree_node *root() const { return this->root_node; }
		int max_depth() const { return this->max_depth_value; }//empty=-1, root-only=0
		bool contains(const tree_node *node) const;
		int depth(const tree_node *node) const;//-1 when unknown
		size_t subtree_size(const tree_node *node) const;//0 when unknown

		tree_node *lca(const tree_node *a, const tree_node *b) const;
		int distance(const tree_node *a, const tree_node *b) const;//edges, -1 unknown
		// 0-based k-th node on path a->b; nullptr when unknown or out of range.
		tree_node *kth_on_path(const tree_node *a, const tree_node *b, size_t k) const;
		// k-th ancestor (k=0 returns node); nullptr when unknown or k>depth.
		tree_node *kth_ancestor(const tree_node *node, size_t k) const;
		// Path a..b inclusive; out is cleared first; false when unknown.
		bool path_nodes(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out) const;
		bool on_path(const tree_node *x, const tree_node *a, const tree_node *b) const;

		// Path aggregates; out is written only on success (unknown nodes -> false).
		bool path_sum(const tree_node *a, const tree_node *b, long long &out) const;
		bool path_min(const tree_node *a, const tree_node *b, long long &out) const;
		bool path_max(const tree_node *a, const tree_node *b, long long &out) const;
		// Add delta to every node on the path (lazy range add per chain segment).
		bool path_add(const tree_node *a, const tree_node *b, long long delta);

		// Single-node value operations (segment-tree value, not node->value).
		bool point_set(const tree_node *node, long long value);
		bool point_add(const tree_node *node, long long delta);
		bool value_at(const tree_node *node, long long &out) const;

		// Subtree aggregates/updates use the contiguous [pos, pos+size-1] range.
		bool subtree_sum(const tree_node *node, long long &out) const;
		bool subtree_min(const tree_node *node, long long &out) const;
		bool subtree_max(const tree_node *node, long long &out) const;
		bool subtree_add(const tree_node *node, long long delta);
	private:
		tree_node *root_node;
		int max_depth_value;
		std::vector<tree_node *> nodes;//index -> node
		std::vector<tree_node *> parent;//index -> parent node (root: nullptr)
		std::vector<int> depth_value;
		std::vector<size_t> subsize;
		std::vector<size_t> heavy;//index -> heavy child index (SIZE_MAX if none)
		std::vector<size_t> head;//index -> chain head index
		std::vector<size_t> position;//index -> HLD position [0,n)
		std::vector<tree_node *> order;//position -> node
		std::map<const tree_node *, size_t> index;
		Ctree_segment seg;
		size_t kth_ancestor_index(size_t idx, size_t k) const;
	};
}

using namespace n_tree_hld;

#endif
