#ifndef TREE_BPLUS_H
#define TREE_BPLUS_H

#include "object/object.h"

#include <vector>

namespace n_tree_bplus {

	// B+ tree with unique long long keys and configurable minimum degree t.
	// Keys live in leaves; internal nodes store separator keys (the minimum key
	// of the child to their right) and child pointers. All leaves are linked in
	// ascending key order via next/prev, so range/inorder scans are linear in the
	// reported keys. Leaves hold t-1..2t-1 keys (root leaf: 1..2t-1); internal
	// non-root nodes hold t-1..2t-1 keys and t..2t children; root internal holds
	// 1..2t-1 keys. Per-node size = total leaf keys in the subtree (order stats).
	// min_degree < 2 is clamped to 2; values above INT_MAX/2 are clamped so
	// 2*degree-1, 2*degree and occupancy checks stay in int (O12). Deep copy is
	// supported and rebuilds leaf links/sizes even from corrupt shared/cyclic
	// links.
	class Ctree_bplus :public Object
	{
	public:
		struct Node
		{
			std::vector<long long> keys;
			std::vector<Node *> children;//internal nodes: keys.size()+1 children; leaves empty
			bool leaf;
			Node *next;//leaf list next (nullptr for internal and last leaf)
			Node *prev;//leaf list prev (nullptr for internal and first leaf)
			size_t size;//total leaf keys in this subtree
			explicit Node(bool is_leaf);
		};
	public:
		Node *root;
	public:
		explicit Ctree_bplus(int min_degree = 3);
		Ctree_bplus(const Ctree_bplus &other);
		Ctree_bplus &operator = (const Ctree_bplus &other);
		~Ctree_bplus();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_bplus); }

		int min_degree() const { return this->degree; }
		int max_keys() const { return 2 * this->degree - 1; }
		int max_children() const { return 2 * this->degree; }
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;//levels; empty=0, root leaf=1
		Node *first_leaf() const;//leftmost leaf; nullptr for empty tree

		bool insert(long long key);
		bool erase(long long key);
		bool contains(long long key) const;
		bool min(long long &out) const;
		bool max(long long &out) const;
		bool floor(long long key, long long &out) const;
		bool ceil(long long key, long long &out) const;
		bool predecessor(long long key, long long &out) const;
		bool successor(long long key, long long &out) const;
		bool kth(size_t k, long long &out) const;//0-based
		size_t rank(long long key) const;//number of keys strictly less than key

		// Inclusive range query; out is cleared, then keys are appended in order
		// by following the leaf next links from the lower-bound leaf.
		void range(long long low, long long high, std::vector<long long> &out) const;
		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;//node keys in BFS order
		bool validate() const;//structure, separators, occupancy, leaf links, sizes, cycles
		void clear();
	private:
		int degree;
	};
}

using namespace n_tree_bplus;

#endif
