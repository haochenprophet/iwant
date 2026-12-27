#ifndef TREE_TREAP_H
#define TREE_TREAP_H

#include "object/object.h"

#include <vector>

namespace n_tree_treap {

	// Randomized treap (Cartesian tree / heap-ordered BST) with unique long long
	// keys and subtree sizes. Min-heap on `priority`: parent->priority <= child.
	// Priorities come from a deterministic 64-bit PRNG seeded per tree; reseed()
	// only changes future priorities (existing tree layout is not rebuilt).
	// Expected O(log n) insert/erase/search/kth/rank; deep copy is supported.
	// split/merge are exposed as low-level helpers: they take/return raw nodes,
	// keep sizes valid, and the caller becomes owner of the returned subtrees.
	class Ctree_treap :public Object
	{
	public:
		struct Node
		{
			long long key;
			unsigned long long priority;
			Node *left;
			Node *right;
			size_t size;
			Node(long long key, unsigned long long priority);
		};
	public:
		Node *root;
	public:
		explicit Ctree_treap(unsigned long long seed = 0x9E3779B97F4A7C15ULL);
		Ctree_treap(const Ctree_treap &other);
		Ctree_treap &operator = (const Ctree_treap &other);
		~Ctree_treap();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_treap); }

		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;//nodes on longest path; empty=0, leaf=1
		void reseed(unsigned long long seed);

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

		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;
		bool validate() const;
		void clear();

		// Low-level treap operations on raw nodes:
		// split: left gets keys < key, right gets keys >= key (sizes updated).
		// merge: all keys in left must be < all keys in right; returns new root.
		static void split(Node *root, long long key, Node *&left, Node *&right);
		static Node *merge(Node *left, Node *right);
	private:
		unsigned long long rng_state;
		unsigned long long next_priority();
	};
}

using namespace n_tree_treap;

#endif
