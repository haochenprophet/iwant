#ifndef TREE_LCA_H
#define TREE_LCA_H

#include "object/object.h"
#include "tree_node.h"

#include <map>
#include <vector>

namespace n_tree_lca {

	// Static binary-lifting LCA index over a rooted tree_node tree.
	// build(root) walks child links (does not require parent pointers), rejects
	// cycles/shared nodes, and stores depth plus binary-lifting ancestors:
	// preprocessing O(n log n), each lca/kth_ancestor/distance/path query O(log n)
	// (path_kth O(log n), path construction O(path length)). The index points to
	// caller-owned nodes and never deletes them; root/node changes after build
	// require rebuild. build(nullptr) yields a valid empty index.
	class Ctree_lca :public Object
	{
	public:
		Ctree_lca();
		explicit Ctree_lca(tree_node *root);
		~Ctree_lca();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_lca); }

		// Rebuild the index. Returns false (and clears the index) when the
		// reachable structure contains a cycle, a shared node, or a null child.
		bool build(tree_node *root);
		void clear();
		bool empty() const { return this->nodes.empty(); }
		size_t size() const { return this->nodes.size(); }
		tree_node *root() const { return this->root_node; }
		int max_depth() const { return this->max_depth_value; }//empty=-1, root-only=0
		bool contains(const tree_node *node) const;
		int depth(const tree_node *node) const;//-1 when unknown

		// LCA of two nodes in the indexed tree; nullptr when either is unknown.
		tree_node *lca(const tree_node *a, const tree_node *b) const;
		// Edge distance; -1 when either node is unknown.
		int distance(const tree_node *a, const tree_node *b) const;
		// k-th ancestor (k=0 returns node); nullptr when unknown or k>depth.
		tree_node *kth_ancestor(const tree_node *node, size_t k) const;
		// Ancestor of node at target_depth (root depth=0); nullptr when invalid.
		tree_node *node_at_depth(const tree_node *node, int target_depth) const;
		// Path from a to b inclusive; out is cleared first. false when unknown.
		bool path(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out) const;
		// 0-based k-th node along the path a->b (k=0 is a, k=distance is b).
		tree_node *path_kth(const tree_node *a, const tree_node *b, size_t k) const;
		// True iff x lies on the simple path a..b (endpoints included).
		bool on_path(const tree_node *x, const tree_node *a, const tree_node *b) const;
	private:
		tree_node *root_node;
		int max_depth_value;
		std::vector<tree_node *> nodes;
		std::vector<int> depth_value;
		std::vector<std::vector<size_t> > up;
		std::map<const tree_node *, size_t> index;
	};
}

using namespace n_tree_lca;

#endif
