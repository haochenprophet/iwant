#ifndef TREE_RMQ_H
#define TREE_RMQ_H

#include "object/object.h"
#include "tree_node.h"

#include <map>
#include <vector>

namespace n_tree_rmq {

	// Static LCA index using an Euler tour plus a sparse-table RMQ over Euler
	// depths: build(root) walks child links iteratively (rejects cycles, shared
	// nodes and null children), records the 2n-1 Euler sequence and builds an
	// O(n log n) sparse table, giving O(1) lca/distance queries after O(1) node
	// lookup (std::map O(log n)).  The index points to caller-owned nodes and
	// never deletes them; rebuild after changing tree topology (snapshot).
	// build(nullptr) yields an empty index; invalid input clears it.
	class Ctree_rmq :public Object
	{
	public:
		Ctree_rmq();
		explicit Ctree_rmq(tree_node *root);
		~Ctree_rmq();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_rmq); }

		bool build(tree_node *root);
		void clear();
		bool empty() const { return this->nodes.empty(); }
		size_t size() const { return this->nodes.size(); }
		size_t euler_size() const { return this->euler_nodes.size(); }
		tree_node *root() const { return this->root_node; }
		int max_depth() const { return this->max_depth_value; }
		bool contains(const tree_node *node) const;
		int depth(const tree_node *node) const;//-1 when unknown
		tree_node *lca(const tree_node *a, const tree_node *b) const;//nullptr unknown
		int distance(const tree_node *a, const tree_node *b) const;//-1 unknown
		// Euler node sequence (length 2n-1); out cleared first; false when empty.
		bool euler(std::vector<tree_node *> &out) const;
	private:
		tree_node *root_node;
		int max_depth_value;
		std::vector<tree_node *> nodes;
		std::vector<int> depth_value;
		std::vector<tree_node *> euler_nodes;
		std::vector<int> euler_depth;
		std::vector<size_t> first;//node index -> first Euler position
		std::vector<size_t> lg;//floor(log2(len)) for len 0..euler_size
		std::vector<std::vector<size_t> > st;//sparse table of Euler positions (min depth)
		std::map<const tree_node *, size_t> index;
	};
}

using namespace n_tree_rmq;

#endif
