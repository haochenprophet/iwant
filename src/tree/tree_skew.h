#ifndef TREE_SKEW_H
#define TREE_SKEW_H

#include "object/object.h"

#include <vector>

namespace n_tree_skew {

	// Meldable min-heap implemented as a skew heap (duplicates allowed).
	//
	// No rank field: merge always swaps the two children of every node on the
	// merge path (self-adjusting); amortized O(log n) per push/pop/merge, worst
	// case O(n) for one operation.  merge() is destructive: it moves all nodes of
	// the other heap into this heap and leaves the other empty (self-merge is a
	// no-op).  Merge, copy, clear, validate, to_vector and pop are iterative, so
	// deep or adversarial shapes never overflow the stack.  The heap owns its
	// nodes; deep copy/assignment clone keys into an independent heap.
	class Ctree_skew :public Object
	{
	public:
		Ctree_skew();
		Ctree_skew(const Ctree_skew &other);
		Ctree_skew &operator = (const Ctree_skew &other);
		~Ctree_skew();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_skew); }

		bool push(long long value);//always true (kept for API symmetry)
		bool top(long long &out) const;//false when empty, out unchanged
		bool pop(long long &out);//false when empty, out unchanged
		// Destructive meld; other becomes empty; self-merge is a no-op (true).
		bool merge(Ctree_skew &other);
		size_t size() const {return this->element_count; }
		bool empty() const {return this->root == nullptr; }
		void clear();
		// Preorder keys (size() entries); heap order is not sorted order.
		std::vector<long long> to_vector() const;
		// Checks heap order, sizes, and acyclicity.
		bool validate() const;
	private:
		struct Node
		{
			long long key;
			size_t size;
			Node *left;
			Node *right;
			explicit Node(long long k);
		};
		Node *root;
		size_t element_count;
		static Node *merge_nodes(Node *a, Node *b);
		void copy_from(const Ctree_skew &other);
	};
}

using namespace n_tree_skew;

#endif
