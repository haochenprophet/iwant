#ifndef TREE_LEFTIST_H
#define TREE_LEFTIST_H

#include "object/object.h"

#include <vector>

namespace n_tree_leftist {

	// Meldable min-heap implemented as a leftist heap (duplicates allowed).
	//
	// Each node stores key, null-path-length dist (null=0, leaf=1) and subtree
	// size; leftist invariant: dist(left) >= dist(right), dist = dist(right)+1;
	// heap invariant: parent key <= child keys.  merge() is destructive: it moves
	// all nodes of the other heap into this heap and leaves the other empty
	// (self-merge is a no-op).  push/pop/merge are O(log n) worst case; top O(1).
	// Merge and all traversals (copy/clear/validate/to_vector/pop/merge) are
	// iterative, so even adversarial shapes do not overflow the stack.  The heap
	// owns its nodes; deep copy/assignment clone keys into an independent heap.
	class Ctree_leftist :public Object
	{
	public:
		Ctree_leftist();
		Ctree_leftist(const Ctree_leftist &other);
		Ctree_leftist &operator = (const Ctree_leftist &other);
		~Ctree_leftist();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_leftist); }

		bool push(long long value);//always true (kept for API symmetry)
		bool top(long long &out) const;//false when empty, out unchanged
		bool pop(long long &out);//false when empty, out unchanged
		// Destructive meld; other becomes empty; self-merge is a no-op (true).
		bool merge(Ctree_leftist &other);
		size_t size() const {return this->element_count; }
		bool empty() const {return this->root == nullptr; }
		void clear();
		// Preorder keys (size() entries); heap order is not sorted order.
		std::vector<long long> to_vector() const;
		// Checks heap order, leftist dist invariant, sizes, and acyclicity.
		bool validate() const;
	private:
		struct Node
		{
			long long key;
			int dist;
			size_t size;
			Node *left;
			Node *right;
			explicit Node(long long k);
		};
		Node *root;
		size_t element_count;
		static Node *merge_nodes(Node *a, Node *b);
		void copy_from(const Ctree_leftist &other);
	};
}

using namespace n_tree_leftist;

#endif
