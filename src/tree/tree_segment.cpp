#include "tree_segment.h"

#include <algorithm>
#include <climits>

// Segment tree over long long values.
//
// Storage: node 1 is the root covering [0, n-1], the children of node k are
// 2k and 2k+1, and all four arrays hold 4n+4 slots.
//
// Lazy contract: lazy[k] is an addition that is already folded into the
// sum/mn/mx of node k but not yet folded into its children. Const queries carry
// that pending delta down with a parameter instead of pushing it, so a const
// query never mutates the tree.
//
// Overflow: all arithmetic is native long long; a sum or value that leaves the
// long long range wraps around (two's complement), the documented behavior for
// this class. The wrap helpers below express that wrapping through unsigned
// arithmetic so the result is defined rather than signed-overflow undefined.
// min/max are the exact min/max of the wrapped values: a range add that cannot
// wrap any value translates mn/mx in O(1); if a value may wrap, the node is
// marked stale and min/max queries descend to exact leaves (sum/point queries
// stay O(log n)); O(1) amortized for non-wrapping workloads.

namespace
{
	// Two's complement wrap for long long additions.
	long long segment_add_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a + (unsigned long long)b);
	}

	// Two's complement wrap for long long multiplication.
	long long segment_mul_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a * (unsigned long long)b);
	}

	//True when adding delta to every value in [lo, hi] cannot wrap any value, so
	//min/max translate by delta and keep their order. False means the wrapped
	//range may straddle the boundary and min/max must come from exact leaves.
	bool segment_add_safe(long long lo, long long hi, long long delta)
	{
		if (delta == 0) return true;
		if (delta > 0) return hi <= LLONG_MAX - delta;
		return lo >= LLONG_MIN - delta;
	}
}

Ctree_segment::Ctree_segment()
{
	this->n = 0;
	this->my_init();
}

Ctree_segment::~Ctree_segment()
{
}

int Ctree_segment::my_init(void *p)
{
	this->name = "Ctree_segment";
	this->alias = "tree_segment";
	return 0;
}

void Ctree_segment::build(const std::vector<long long> &values)
{
	size_t count = values.size();
	size_t capacity;

	//Empty, not addressable with an int index, or 4n+4 would wrap size_t.
	if (count == 0 || count > (size_t)INT_MAX || count > ((size_t)-1 - 4) / 4)
	{
		this->clear();
		return;
	}
	this->n = (int)count;
	capacity = count * 4 + 4;//four arrays of 4n slots for nodes [1, 4n]
	this->sum.assign(capacity, 0);
	this->mn.assign(capacity, 0);
	this->mx.assign(capacity, 0);
	this->lazy.assign(capacity, 0);
	this->stale.assign(capacity, 0);
	this->build_rec(1, 0, this->n - 1, values);
}

void Ctree_segment::build_rec(int node, int left, int right, const std::vector<long long> &values)
{
	int middle;
	long long value;
	size_t index = (size_t)node;

	if (left == right)
	{
		value = values[(size_t)left];
		this->sum[index] = value;
		this->mn[index] = value;
		this->mx[index] = value;
		this->lazy[index] = 0;
		this->stale[index] = 0;
		return;
	}
	middle = left + (right - left) / 2;
	this->build_rec(node * 2, left, middle, values);
	this->build_rec(node * 2 + 1, middle + 1, right, values);
	this->pull(node);
	this->lazy[index] = 0;
	this->stale[index] = 0;
}

void Ctree_segment::apply(int node, int left, int right, long long delta)
{
	size_t index = (size_t)node;
	long long length = (long long)(right - left + 1);

	if (delta == 0) return;
	this->sum[index] = segment_add_wrap(this->sum[index], segment_mul_wrap(delta, length));
	if (left == right)
	{
		//A leaf has one value: wrap it exactly and clear any stale marker.
		this->mn[index] = segment_add_wrap(this->mn[index], delta);
		this->mx[index] = this->mn[index];
		this->lazy[index] = 0;
		this->stale[index] = 0;
		return;
	}
	if (!this->stale[index] &&
		segment_add_safe(this->mn[index], this->mx[index], delta))
	{
		this->mn[index] = segment_add_wrap(this->mn[index], delta);
		this->mx[index] = segment_add_wrap(this->mx[index], delta);
	}
	else
	{
		//Some value in this range may have wrapped; exact min/max now needs the
		//leaves. The pending addition still propagates lazily for sum updates.
		this->stale[index] = 1;
	}
	this->lazy[index] = segment_add_wrap(this->lazy[index], delta);
}

void Ctree_segment::push(int node, int left, int right)
{
	int middle;
	long long delta;

	if (left == right) return;//a leaf has no children to receive the tag
	delta = this->lazy[(size_t)node];
	if (delta == 0) return;
	middle = left + (right - left) / 2;
	this->apply(node * 2, left, middle, delta);
	this->apply(node * 2 + 1, middle + 1, right, delta);
	this->lazy[(size_t)node] = 0;
}

void Ctree_segment::pull(int node)
{
	size_t index = (size_t)node;
	size_t left_node = index * 2;
	size_t right_node = left_node + 1;

	this->sum[index] = segment_add_wrap(this->sum[left_node], this->sum[right_node]);
	if (this->stale[left_node] != 0 || this->stale[right_node] != 0)
	{
		this->stale[index] = 1;
		return;
	}
	this->mn[index] = std::min(this->mn[left_node], this->mn[right_node]);
	this->mx[index] = std::max(this->mx[left_node], this->mx[right_node]);
	this->stale[index] = 0;
}

void Ctree_segment::point_set_rec(int node, int left, int right, int index, long long value)
{
	int middle;

	if (left == right)
	{
		this->sum[(size_t)node] = value;
		this->mn[(size_t)node] = value;
		this->mx[(size_t)node] = value;
		this->lazy[(size_t)node] = 0;
		this->stale[(size_t)node] = 0;
		return;
	}
	this->push(node, left, right);
	middle = left + (right - left) / 2;
	if (index <= middle) this->point_set_rec(node * 2, left, middle, index, value);
	else this->point_set_rec(node * 2 + 1, middle + 1, right, index, value);
	this->pull(node);
}

void Ctree_segment::range_add_rec(int node, int left, int right, int ql, int qr, long long delta)
{
	int middle;

	if (ql <= left && right <= qr)
	{
		this->apply(node, left, right, delta);
		return;
	}
	this->push(node, left, right);
	middle = left + (right - left) / 2;
	if (ql <= middle) this->range_add_rec(node * 2, left, middle, ql, qr, delta);
	if (qr > middle) this->range_add_rec(node * 2 + 1, middle + 1, right, ql, qr, delta);
	this->pull(node);
}

void Ctree_segment::query_sum_rec(int node, int left, int right, int ql, int qr,
	long long carry, long long &s) const
{
	int middle;
	long long next_carry;
	long long length;

	if (ql <= left && right <= qr)//the whole node is inside the query
	{
		length = (long long)(right - left + 1);
		s = segment_add_wrap(s, segment_add_wrap(this->sum[(size_t)node], segment_mul_wrap(carry, length)));
		return;
	}
	middle = left + (right - left) / 2;
	next_carry = segment_add_wrap(carry, this->lazy[(size_t)node]);//carry pending ancestor tags down
	if (ql <= middle) this->query_sum_rec(node * 2, left, middle, ql, qr, next_carry, s);
	if (qr > middle) this->query_sum_rec(node * 2 + 1, middle + 1, right, ql, qr, next_carry, s);
}

//Exact min/max of the wrapped values. A clean node with a carry that cannot wrap
//any value in it translates its stored mn/mx; otherwise descend (including any
//node marked stale by a wrapping range add) until the values are known exactly.
void Ctree_segment::query_minmax_rec(int node, int left, int right, int ql, int qr,
	long long carry, long long &lo, long long &hi) const
{
	size_t index = (size_t)node;
	int middle;
	long long next_carry;
	long long value;

	if (ql <= left && right <= qr)//the whole node is inside the query
	{
		if (this->stale[index] == 0 &&
			segment_add_safe(this->mn[index], this->mx[index], carry))
		{
			value = segment_add_wrap(this->mn[index], carry);
			if (value < lo) lo = value;
			value = segment_add_wrap(this->mx[index], carry);
			if (value > hi) hi = value;
			return;
		}
		if (left == right)
		{
			value = segment_add_wrap(this->mn[index], carry);
			if (value < lo) lo = value;
			if (value > hi) hi = value;
			return;
		}
	}
	middle = left + (right - left) / 2;
	next_carry = segment_add_wrap(carry, this->lazy[index]);
	if (ql <= middle) this->query_minmax_rec(node * 2, left, middle, ql, qr, next_carry, lo, hi);
	if (qr > middle) this->query_minmax_rec(node * 2 + 1, middle + 1, right, ql, qr, next_carry, lo, hi);
}

bool Ctree_segment::point_set(int index, long long value)
{
	if (!this->index_ok(index)) return false;
	this->point_set_rec(1, 0, this->n - 1, index, value);
	return true;
}

bool Ctree_segment::point_add(int index, long long delta)
{
	if (!this->index_ok(index)) return false;
	this->range_add_rec(1, 0, this->n - 1, index, index, delta);//single point add = range add of [index,index]
	return true;
}

bool Ctree_segment::range_add(int left, int right, long long delta)
{
	if (!this->range_ok(left, right)) return false;
	this->range_add_rec(1, 0, this->n - 1, left, right, delta);
	return true;
}

bool Ctree_segment::range_sum(int left, int right, long long &out) const
{
	long long s = 0;

	if (!this->range_ok(left, right)) return false;
	this->query_sum_rec(1, 0, this->n - 1, left, right, 0, s);
	out = s;
	return true;
}

bool Ctree_segment::range_min(int left, int right, long long &out) const
{
	long long lo = LLONG_MAX;
	long long hi = LLONG_MIN;

	if (!this->range_ok(left, right)) return false;
	this->query_minmax_rec(1, 0, this->n - 1, left, right, 0, lo, hi);
	out = lo;
	return true;
}

bool Ctree_segment::range_max(int left, int right, long long &out) const
{
	long long lo = LLONG_MAX;
	long long hi = LLONG_MIN;

	if (!this->range_ok(left, right)) return false;
	this->query_minmax_rec(1, 0, this->n - 1, left, right, 0, lo, hi);
	out = hi;
	return true;
}

bool Ctree_segment::value_at(int index, long long &out) const
{
	long long s = 0;

	if (!this->index_ok(index)) return false;
	this->query_sum_rec(1, 0, this->n - 1, index, index, 0, s);
	out = s;
	return true;
}

void Ctree_segment::clear()
{
	this->n = 0;
	std::vector<long long>().swap(this->sum);
	std::vector<long long>().swap(this->mn);
	std::vector<long long>().swap(this->mx);
	std::vector<long long>().swap(this->lazy);
}

#ifndef TREE_SEGMENT_TEST
#define TREE_SEGMENT_TEST 0//1
#endif

#if TREE_SEGMENT_TEST
#include <iostream>
int main()
{
	Ctree_segment segment;
	long long out = 0;

	segment.build(std::vector<long long>{1, 2, 3, 4});
	segment.range_add(1, 2, 10);
	segment.range_sum(0, 3, out);
	std::cout << "Ctree_segment sum=" << out << std::endl;
	return 0;
}
#endif
