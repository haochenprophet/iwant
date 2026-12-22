#include "tree_fenwick.h"

#include <climits>

// Fenwick tree (binary indexed tree) over long long values.
//
// 1-based layout: bit[i] holds the sum of values in (i - lowbit(i), i]; index 0
// is unused. build() fills bit[] in O(n) and add()/prefix_sum() run in O(log n).
// lower_bound() is the standard binary lifting over bit[] in O(log n); it
// assumes every stored value is non-negative so that prefix sums are monotone.
//
// Overflow: long long sums wrap around (two's complement), the documented
// behavior for this class. The wrap helpers express that through unsigned
// arithmetic so the result is defined instead of signed-overflow undefined.
// lower_bound() also assumes the total sum fits in long long.

namespace
{
	// Two's complement wrap for long long additions.
	long long fenwick_add_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a + (unsigned long long)b);
	}

	// Two's complement wrap for long long subtraction.
	long long fenwick_sub_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a - (unsigned long long)b);
	}

	// Lowest set bit of a positive 1-based index.
	size_t fenwick_lowbit(size_t i)
	{
		return i & (~i + 1);
	}
}

Ctree_fenwick::Ctree_fenwick()
{
	this->n = 0;
	this->my_init();
}

Ctree_fenwick::~Ctree_fenwick()
{
}

int Ctree_fenwick::my_init(void *p)
{
	this->name = "Ctree_fenwick";
	this->alias = "tree_fenwick";
	return 0;
}

void Ctree_fenwick::build(const std::vector<long long> &values)
{
	size_t count = values.size();
	size_t i;
	size_t parent;

	if (count == 0 || count == (size_t)-1)//empty, or n + 1 would wrap
	{
		this->clear();
		return;
	}
	this->n = count;
	this->bit.assign(count + 1, 0);
	for (i = 1; i <= count; i++)//O(n): add values[i-1], then push bit[i] to its parent
	{
		this->bit[i] = fenwick_add_wrap(this->bit[i], values[i - 1]);
		parent = i + fenwick_lowbit(i);
		if (parent <= count) this->bit[parent] = fenwick_add_wrap(this->bit[parent], this->bit[i]);
	}
}

void Ctree_fenwick::reset(size_t size)
{
	if (size == (size_t)-1)//n + 1 would wrap: no such tree can exist
	{
		this->clear();
		return;
	}
	this->n = size;
	this->bit.assign(size + 1, 0);
}

bool Ctree_fenwick::add(int index, long long delta)
{
	size_t i;

	if (index < 0 || (size_t)index >= this->n) return false;
	i = (size_t)index + 1;
	while (i <= this->n)
	{
		this->bit[i] = fenwick_add_wrap(this->bit[i], delta);
		i += fenwick_lowbit(i);
	}
	return true;
}

bool Ctree_fenwick::prefix_sum(int index, long long &out) const
{
	size_t i;
	long long result = 0;

	if (index < 0 || (size_t)index >= this->n) return false;
	i = (size_t)index + 1;
	while (i > 0)
	{
		result = fenwick_add_wrap(result, this->bit[i]);
		i -= fenwick_lowbit(i);
	}
	out = result;
	return true;
}

bool Ctree_fenwick::range_sum(int left, int right, long long &out) const
{
	size_t i;
	long long prefix_right = 0;
	long long prefix_left = 0;

	if (left < 0 || right < left || (size_t)right >= this->n) return false;
	i = (size_t)right + 1;
	while (i > 0)
	{
		prefix_right = fenwick_add_wrap(prefix_right, this->bit[i]);
		i -= fenwick_lowbit(i);
	}
	i = (size_t)left;
	while (i > 0)//prefix of [0, left-1]
	{
		prefix_left = fenwick_add_wrap(prefix_left, this->bit[i]);
		i -= fenwick_lowbit(i);
	}
	out = fenwick_sub_wrap(prefix_right, prefix_left);
	return true;
}

int Ctree_fenwick::lower_bound(long long target) const
{
	size_t step = 1;
	size_t pos = 0;
	long long accumulated = 0;
	long long candidate;

	if (target <= 0 || this->n == 0) return -1;
	while (step <= this->n / 2) step <<= 1;//largest power of two <= n
	for (; step > 0; step >>= 1)
	{
		if (step <= this->n - pos)
		{
			candidate = fenwick_add_wrap(accumulated, this->bit[pos + step]);
			if (candidate < target)//prefix(pos + step) is still below target: jump forward
			{
				pos += step;
				accumulated = candidate;
			}
		}
	}
	if (pos >= this->n) return -1;//target is larger than the total sum
	if (pos > (size_t)INT_MAX) return -1;//not representable in the int result
	return (int)pos;
}

void Ctree_fenwick::clear()
{
	this->n = 0;
	std::vector<long long>().swap(this->bit);
}

#ifndef TREE_FENWICK_TEST
#define TREE_FENWICK_TEST 0//1
#endif

#if TREE_FENWICK_TEST
#include <iostream>
int main()
{
	Ctree_fenwick fenwick;
	long long out = 0;

	fenwick.build(std::vector<long long>{2, 3, 5});
	fenwick.prefix_sum(2, out);
	std::cout << "Ctree_fenwick total=" << out << " lower_bound(4)=" << fenwick.lower_bound(4) << std::endl;
	return 0;
}
#endif
