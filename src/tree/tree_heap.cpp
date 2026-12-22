#include "tree_heap.h"

#include <utility>

Ctree_heap::Ctree_heap(bool is_min)
{
	this->min_mode = is_min;
	this->my_init();
}

Ctree_heap::Ctree_heap(Eheap_kind kind)
{
	this->min_mode = (kind == min_heap);
	this->my_init();
}

Ctree_heap::~Ctree_heap()
{
}

int Ctree_heap::my_init(void *p)
{
	this->name = "Ctree_heap";
	this->alias = "tree_heap";
	return 0;
}

// True when x must sit above y in the heap; equal values are unordered.
bool Ctree_heap::better(long long x, long long y) const
{
	if (this->min_mode) return x < y;
	return x > y;
}

void Ctree_heap::sift_up(size_t index)
{
	size_t parent;

	while (index > 0)
	{
		parent = (index - 1) / 2;
		if (!this->better(this->a[index], this->a[parent])) break;
		std::swap(this->a[index], this->a[parent]);
		index = parent;
	}
}

void Ctree_heap::sift_down(size_t index)
{
	size_t n = this->a.size();
	size_t left;
	size_t right;
	size_t best;

	while (index < n / 2)//only internal nodes have children
	{
		left = index * 2 + 1;
		best = left;
		right = left + 1;
		if (right < n && this->better(this->a[right], this->a[left])) best = right;
		if (!this->better(this->a[best], this->a[index])) break;
		std::swap(this->a[index], this->a[best]);
		index = best;
	}
}

// Floyd heapify: O(n), bottom-up over the internal nodes.
void Ctree_heap::heapify()
{
	size_t i;
	size_t n = this->a.size();

	for (i = n / 2; i > 0; i--)
	{
		this->sift_down(i - 1);
	}
}

void Ctree_heap::push(long long value)
{
	this->a.push_back(value);
	this->sift_up(this->a.size() - 1);
}

bool Ctree_heap::pop(long long &out)
{
	if (this->a.empty()) return false;
	out = this->a.front();
	this->a.front() = this->a.back();
	this->a.pop_back();
	this->sift_down(0);
	return true;
}

bool Ctree_heap::top(long long &out) const
{
	if (this->a.empty()) return false;
	out = this->a.front();
	return true;
}

void Ctree_heap::build(const std::vector<long long> &values)
{
	this->a = values;
	this->heapify();
}

bool Ctree_heap::validate() const
{
	size_t i;
	size_t parent;

	for (i = 1; i < this->a.size(); i++)
	{
		parent = (i - 1) / 2;
		if (this->better(this->a[i], this->a[parent])) return false;
	}
	return true;
}

std::vector<long long> Ctree_heap::heap_sort(const std::vector<long long> &values, bool ascending)
{
	Ctree_heap temp(ascending ? min_heap : max_heap);
	std::vector<long long> result;
	long long value;

	temp.build(values);
	result.reserve(values.size());
	while (temp.pop(value))
	{
		result.push_back(value);
	}
	return result;
}

#ifndef TREE_HEAP_TEST
#define TREE_HEAP_TEST 0//1
#endif

#if TREE_HEAP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
