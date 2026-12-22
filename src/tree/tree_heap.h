#ifndef TREE_HEAP_H
#define TREE_HEAP_H

#include "object/object.h"

#include <vector>

namespace n_tree_heap {

	// Binary heap (priority queue) over long long values.
	// Default is a min-heap; pass false or Eheap_kind::max_heap for a max-heap.
	class Ctree_heap :public Object
	{
	public:
		enum Eheap_kind
		{
			min_heap = 0,
			max_heap = 1
		};
	public:
		Ctree_heap(bool is_min = true);
		explicit Ctree_heap(Eheap_kind kind);
		~Ctree_heap();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_heap); }

		bool is_min() const { return this->min_mode; }
		bool empty() const { return this->a.empty(); }
		size_t size() const { return this->a.size(); }

		void push(long long value);
		bool pop(long long &out);           // false when empty
		bool top(long long &out) const;     // false when empty
		// Replace contents with values in O(n) (floyd heapify).
		void build(const std::vector<long long> &values);
		void clear() { this->a.clear(); }
		bool validate() const;
		std::vector<long long> to_vector() const { return this->a; }

		// Non-destructive heap sort; ascending=true gives smallest first.
		static std::vector<long long> heap_sort(const std::vector<long long> &values, bool ascending = true);
	private:
		std::vector<long long> a;
		bool min_mode;
		bool better(long long x, long long y) const;
		void sift_up(size_t index);
		void sift_down(size_t index);
		void heapify();
	};
}

using namespace n_tree_heap;

#endif
