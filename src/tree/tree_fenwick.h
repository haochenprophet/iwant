#ifndef TREE_FENWICK_H
#define TREE_FENWICK_H

#include "object/object.h"

#include <vector>

namespace n_tree_fenwick {

	// Fenwick tree (binary indexed tree) for prefix sums / range sums.
	// lower_bound() assumes all stored values are non-negative (standard BIT
	// order-statistics use); it returns the smallest 0-based index whose prefix
	// sum is >= target, or -1 when target <= 0 or target > total sum.
	class Ctree_fenwick :public Object
	{
	public:
		Ctree_fenwick();
		~Ctree_fenwick();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_fenwick); }

		void build(const std::vector<long long> &values);
		void reset(size_t size);
		bool add(int index, long long delta);
		bool prefix_sum(int index, long long &out) const; // sum [0..index]
		bool range_sum(int left, int right, long long &out) const; // sum [left..right]
		int lower_bound(long long target) const;
		bool empty() const { return this->n == 0; }
		size_t size() const { return this->n; }
		void clear();
	private:
		size_t n;
		std::vector<long long> bit;
	};
}

using namespace n_tree_fenwick;

#endif
