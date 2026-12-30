#ifndef TREE_BST_H
#define TREE_BST_H

#include "object/object.h"

#include <vector>

namespace n_tree_bst {

	// Unbalanced binary search tree with unique long long keys.
	// Each node keeps its subtree size so rank()/kth() are O(height).
	// No parent pointers; insert/search/erase/rank/kth are iterative, so a
	// degenerate (sorted-insert) tree does not overflow the call stack.
	// Deep copy recomputes subtree sizes for the cloned shape; copy/clear skip
	// already-seen nodes, so corrupt shared/cyclic links terminate safely (O12).
	class Ctree_bst :public Object
	{
	public:
		struct Node
		{
			long long key;
			Node *left;
			Node *right;
			size_t size;
			explicit Node(long long key);
		};
	public:
		Node *root;
	public:
		Ctree_bst();
		Ctree_bst(const Ctree_bst &other);
		Ctree_bst &operator = (const Ctree_bst &other);
		~Ctree_bst();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_bst); }

		// Insert a unique key; returns false when key already exists.
		bool insert(long long key);
		// Remove key; returns false when key is absent.
		bool erase(long long key);
		bool contains(long long key) const;
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;

		// Out-parameters are written only on success.
		bool min(long long &out) const;
		bool max(long long &out) const;
		// Greatest key <= key / smallest key >= key.
		bool floor(long long key, long long &out) const;
		bool ceil(long long key, long long &out) const;
		// Strict predecessor (< key) / successor (> key).
		bool predecessor(long long key, long long &out) const;
		bool successor(long long key, long long &out) const;
		// 0-based k-th smallest key.
		bool kth(size_t k, long long &out) const;
		// Number of keys strictly smaller than key.
		size_t rank(long long key) const;

		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;
		// Structural check: BST ordering, no cycles, subtree sizes, height.
		bool validate() const;
		void clear();
	};
}

using namespace n_tree_bst;

#endif
