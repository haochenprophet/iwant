#ifndef TREE_UNION_FIND_H
#define TREE_UNION_FIND_H

#include "object/object.h"

#include <vector>

namespace n_tree_union_find {

	// Disjoint-set union (union-find) over elements [0, n), with iterative path
	// compression and union by rank. Invalid indices return false/-1 and never
	// touch out-of-range storage.
	class Ctree_union_find :public Object
	{
	public:
		Ctree_union_find();
		explicit Ctree_union_find(int n);
		~Ctree_union_find();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_union_find); }

		bool init(int n);
		int find(int x);                 // representative, or -1 when invalid
		bool unite(int a, int b);        // false when invalid or already joined
		bool connected(int a, int b);
		int component_size(int x);       // size of x's set, or -1 when invalid
		int count() const { return this->components; }
		size_t size() const { return this->parent.size(); }
		bool valid(int x) const { return x >= 0 && (size_t)x < this->parent.size(); }
		void clear();
	private:
		std::vector<int> parent;
		std::vector<int> rank_;
		std::vector<int> comp_size;
		int components;
	};
}

using namespace n_tree_union_find;

#endif
