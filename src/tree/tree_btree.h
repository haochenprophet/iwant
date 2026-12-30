#ifndef TREE_BTREE_H
#define TREE_BTREE_H

#include "object/object.h"

#include <vector>

namespace n_tree_btree {

	// B-tree with unique long long keys and configurable minimum degree t.
	// A node holds between t-1 and 2t-1 keys (root: 1..2t-1 keys when non-empty);
	// an internal node with k keys has exactly k+1 children; all leaves are at
	// the same depth. Order statistics (kth/rank) use per-subtree key counts.
	// Search/insert/erase/range are O(log_t n) node operations; deep copy is
	// supported (shared/cyclic corrupt children are copied once and sizes are
	// rebuilt, so copy/clear terminate safely). min_degree < 2 is clamped to 2;
	// values above INT_MAX/2 are clamped so 2*degree-1 and 2*degree stay in int
	// (O12).
	class Ctree_btree :public Object
	{
	public:
		struct Node
		{
			std::vector<long long> keys;
			std::vector<Node *> children;
			bool leaf;
			size_t size;//total keys in this subtree
			explicit Node(bool is_leaf);
		};
	public:
		Node *root;
	public:
		explicit Ctree_btree(int min_degree = 3);
		Ctree_btree(const Ctree_btree &other);
		Ctree_btree &operator = (const Ctree_btree &other);
		~Ctree_btree();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_btree); }

		int min_degree() const { return this->degree; }
		int max_keys() const { return 2 * this->degree - 1; }
		int max_children() const { return 2 * this->degree; }
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;//levels; empty=0, single leaf=1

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

		// Inclusive range query; appends keys in sorted order (out is cleared first).
		void range(long long low, long long high, std::vector<long long> &out) const;
		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;
		bool validate() const;
		void clear();
	private:
		int degree;
	};
}

using namespace n_tree_btree;

#endif
