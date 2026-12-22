#include "tree_union_find.h"

// Disjoint-set union over elements [0, n).
//
// parent, rank_ and comp_size always have the same length; every public method
// validates its element indices before touching them, so an out-of-range
// element never indexes the vectors. find() compresses paths iteratively (no
// recursion, so a long chain cannot overflow the call stack) and unite() keeps
// the trees shallow with union by rank.

Ctree_union_find::Ctree_union_find()
{
	this->components = 0;
	this->my_init();
}

Ctree_union_find::Ctree_union_find(int n)
{
	this->components = 0;
	this->my_init();
	this->init(n);
}

Ctree_union_find::~Ctree_union_find()
{
	this->clear();
}

int Ctree_union_find::my_init(void *p)
{
	this->name = "Ctree_union_find";
	this->alias = "tree_union_find";
	return 0;
}

bool Ctree_union_find::init(int n)
{
	int i;

	if (n < 0) return false;//invalid size: leave the current sets untouched
	this->parent.resize((size_t)n);
	this->rank_.assign((size_t)n, 0);
	this->comp_size.assign((size_t)n, 1);
	for (i = 0; i < n; i++) this->parent[(size_t)i] = i;
	this->components = n;
	return true;
}

int Ctree_union_find::find(int x)
{
	int root;
	int next;

	if (!this->valid(x)) return -1;
	root = x;
	while (this->parent[(size_t)root] != root) root = this->parent[(size_t)root];
	while (this->parent[(size_t)x] != root)//compress every node on the walked path to the root
	{
		next = this->parent[(size_t)x];
		this->parent[(size_t)x] = root;
		x = next;
	}
	return root;
}

bool Ctree_union_find::unite(int a, int b)
{
	int ra;
	int rb;
	int temp;

	if (!this->valid(a) || !this->valid(b)) return false;//invalid element
	ra = this->find(a);
	rb = this->find(b);
	if (ra == rb) return false;//already joined
	if (this->rank_[(size_t)ra] < this->rank_[(size_t)rb])
	{
		temp = ra;
		ra = rb;
		rb = temp;
	}
	this->parent[(size_t)rb] = ra;
	if (this->rank_[(size_t)ra] == this->rank_[(size_t)rb]) this->rank_[(size_t)ra]++;
	this->comp_size[(size_t)ra] += this->comp_size[(size_t)rb];
	this->comp_size[(size_t)rb] = 0;
	this->components--;
	return true;
}

bool Ctree_union_find::connected(int a, int b)
{
	int ra;
	int rb;

	if (!this->valid(a) || !this->valid(b)) return false;
	ra = this->find(a);
	rb = this->find(b);
	return ra >= 0 && ra == rb;
}

int Ctree_union_find::component_size(int x)
{
	int root;

	if (!this->valid(x)) return -1;
	root = this->find(x);
	if (root < 0) return -1;//cannot happen after valid(), kept as a guard
	return this->comp_size[(size_t)root];
}

void Ctree_union_find::clear()
{
	std::vector<int>().swap(this->parent);
	std::vector<int>().swap(this->rank_);
	std::vector<int>().swap(this->comp_size);
	this->components = 0;
}

#ifndef TREE_UNION_FIND_TEST
#define TREE_UNION_FIND_TEST 0//1
#endif

#if TREE_UNION_FIND_TEST
#include <iostream>
int main()
{
	Ctree_union_find sets(5);

	sets.unite(0, 2);
	sets.unite(2, 4);
	std::cout << "Ctree_union_find components=" << sets.count()
		<< " size(4)=" << sets.component_size(4) << std::endl;
	return 0;
}
#endif
