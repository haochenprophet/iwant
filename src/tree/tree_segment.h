#ifndef TREE_SEGMENT_H
#define TREE_SEGMENT_H

#include "object/object.h"

#include <vector>

namespace n_tree_segment {

	// Segment tree over long long values; supports point set/add, range add
	// (lazy propagation), and range sum/min/max. Ranges are inclusive and
	// validated: an invalid range returns false without modifying out.
	// Overflow (O11): sums and values wrap in 64-bit two's-complement; min/max
	// are exact min/max of the wrapped values (wrapping range adds mark affected
	// nodes stale and min/max queries then descend to exact leaves; sum/point
	// operations remain O(log n)).
	class Ctree_segment :public Object
	{
	public:
		Ctree_segment();
		~Ctree_segment();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_segment); }

		void build(const std::vector<long long> &values);
		bool point_set(int index, long long value);
		bool point_add(int index, long long delta);
		bool range_add(int left, int right, long long delta);
		bool range_sum(int left, int right, long long &out) const;
		bool range_min(int left, int right, long long &out) const;
		bool range_max(int left, int right, long long &out) const;
		bool value_at(int index, long long &out) const;
		size_t size() const { return (size_t)this->n; }
		bool empty() const { return this->n <= 0; }
		void clear();
	private:
		int n;
		std::vector<long long> sum;
		std::vector<long long> mn;
		std::vector<long long> mx;
		std::vector<long long> lazy;
		//1 when mn/mx of this node cannot be translated through a wrapping add;
		//queries then descend to exact leaves (sum stays exact via wrapping).
		std::vector<unsigned char> stale;
		void build_rec(int node, int left, int right, const std::vector<long long> &values);
		void apply(int node, int left, int right, long long delta);
		void push(int node, int left, int right);
		void pull(int node);
		void point_set_rec(int node, int left, int right, int index, long long value);
		void range_add_rec(int node, int left, int right, int ql, int qr, long long delta);
		void query_sum_rec(int node, int left, int right, int ql, int qr, long long carry,
			long long &s) const;
		void query_minmax_rec(int node, int left, int right, int ql, int qr, long long carry,
			long long &lo, long long &hi) const;
		bool index_ok(int index) const { return index >= 0 && index < this->n; }
		bool range_ok(int left, int right) const { return left >= 0 && left <= right && right < this->n; }
	};
}

using namespace n_tree_segment;

#endif
