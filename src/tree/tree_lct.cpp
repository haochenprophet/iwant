#include "tree_lct.h"

#include <climits>
#include <map>
#include <vector>

namespace
{
	//Two's-complement wrap helpers: aggregate/lazy arithmetic is defined even at
	//LLONG_MIN/LLONG_MAX and matches Ctree_segment/Ctree_hld wrapping semantics.
	long long lct_add_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a + (unsigned long long)b);
	}

	long long lct_mul_wrap(long long a, long long b)
	{
		return (long long)((unsigned long long)a * (unsigned long long)b);
	}

	//True when adding delta to every value in [lo, hi] cannot wrap, so min/max
	//translate by delta and keep their order. False marks the node stale: its
	//exact min/max must be rebuilt from leaves (refresh_minmax).
	bool lct_add_safe(long long lo, long long hi, long long delta)
	{
		if (delta == 0) return true;
		if (delta > 0) return hi <= LLONG_MAX - delta;
		return lo >= LLONG_MIN - delta;
	}
}

Ctree_lct::Node::Node()
{
	this->ch[0] = -1;
	this->ch[1] = -1;
	this->fa = -1;
	this->rev = false;
	this->val = 0;
	this->sum = 0;
	this->mn = 0;
	this->mx = 0;
	this->lazy = 0;
	this->sz = 1;
	this->stale = false;
	this->ref = nullptr;
}

int Ctree_lct::my_init(void *p)
{
	this->name = "Ctree_lct";
	this->alias = "tree_lct";
	this->provider = nullptr;
	this->provider_ctx = nullptr;
	return 0;
}

Ctree_lct::Ctree_lct()
{
	this->my_init();
}

//The pool and index are copied, so the copy has independent preferred paths,
//lazy tags and stored values; both snapshots point at the same tree_node
//objects and neither owns or deletes them.
Ctree_lct::Ctree_lct(const Ctree_lct &other)
{
	this->my_init();
	this->pool = other.pool;
	this->index = other.index;
	this->provider = other.provider;
	this->provider_ctx = other.provider_ctx;
}

Ctree_lct &Ctree_lct::operator = (const Ctree_lct &other)
{
	if (this != &other)
	{
		this->my_init();
		this->pool = other.pool;
		this->index = other.index;
		this->provider = other.provider;
		this->provider_ctx = other.provider_ctx;
	}
	return *this;
}

//Only internal storage is released; caller tree_node objects stay alive and
//become unregistered.
Ctree_lct::~Ctree_lct()
{
	this->clear();
}

bool Ctree_lct::contains(const tree_node *node) const
{
	if (node == nullptr) return false;
	return this->index.count(node) != 0;
}

//Drop every registered node and its internal state; nothing is deleted.
//Later operations register a node again from its current node->value (or the
//configured weight provider); the provider itself is retained.
void Ctree_lct::clear()
{
	this->pool.clear();
	this->index.clear();
}

void Ctree_lct::set_weight_provider(tree_lct_weight_fn fn, void *ctx)
{
	this->provider = fn;
	this->provider_ctx = ctx;
}

//Join two different trees. a is everted and hung below b, so the combined
//tree is rooted at the old root of b's tree. Self links and already connected
//pairs are rejected without changing the represented root.
bool Ctree_lct::link(const tree_node *a, const tree_node *b)
{
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	if (a == b) return false;
	ia = this->ensure(a);
	ib = this->ensure(b);
	if (this->connected(a, b)) return false;
	this->make_root(a);
	this->pool[(size_t)(ia)].fa = ib;
	return true;
}

//Remove a direct edge. a is everted and b is accessed, exposing a..b; only a
//two-node path is a direct edge. A non-adjacent or disconnected pair returns
//false without touching any edge; the represented root is restored (preferred
//paths may have changed). A successful cut leaves a's side rooted at a and
//b's side rooted at b.
bool Ctree_lct::cut(const tree_node *a, const tree_node *b)
{
	tree_node *old_root;
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	if (a == b) return false;
	ia = this->ensure(a);
	ib = this->ensure(b);
	old_root = this->find_root(a);
	this->make_root(a);
	this->access(ib);
	this->push_down(ib);
	if (this->pool[(size_t)(ib)].ch[0] != ia)
	{
		this->make_root(old_root);
		return false;
	}
	this->push_down(ia);
	if (this->pool[(size_t)(ia)].ch[1] != -1)
	{
		this->make_root(old_root);
		return false;
	}
	this->pool[(size_t)(ib)].ch[0] = -1;
	this->pool[(size_t)(ia)].fa = -1;
	this->pull(ib);
	return true;
}

//Connectivity check through find_root, which only changes preferred paths and
//never the represented root.
bool Ctree_lct::connected(const tree_node *a, const tree_node *b)
{
	tree_node *ra;
	tree_node *rb;

	if (a == nullptr || b == nullptr) return false;
	this->ensure(a);
	this->ensure(b);
	if (a == b) return true;
	ra = this->find_root(a);
	rb = this->find_root(b);
	return ra == rb;
}

//Represented root of node's tree. The root-to-node path is exposed and its
//leftmost node is the root; splaying that node leaves the root unchanged.
tree_node *Ctree_lct::find_root(const tree_node *node)
{
	int x;
	int cur;
	int next;

	if (node == nullptr) return nullptr;
	x = this->ensure(node);
	this->access(x);
	cur = x;
	for (;;)
	{
		this->push_down(cur);
		next = this->pool[(size_t)(cur)].ch[0];
		if (next == -1) break;
		cur = next;
	}
	this->splay(cur);
	return this->pool[(size_t)(cur)].ref;
}

//Evert node's tree: expose root..node and reverse it, making node the
//represented root.
bool Ctree_lct::make_root(const tree_node *node)
{
	int x;

	if (node == nullptr) return false;
	x = this->ensure(node);
	this->access(x);
	this->apply_rev(x);
	return true;
}

//LCA under the current represented root. After access(a) the root-to-a path
//is one preferred path, so access(b) stops switching preferred edges at the
//LCA and returns it as its last visited node. Disconnected or null endpoints
//have no LCA.
tree_node *Ctree_lct::lca(const tree_node *a, const tree_node *b)
{
	tree_node *ra;
	int ia;
	int ib;
	int l;

	if (a == nullptr || b == nullptr) return nullptr;
	ia = this->ensure(a);
	ib = this->ensure(b);
	ra = this->find_root(a);
	if (ra != this->find_root(b)) return nullptr;
	this->access(ia);
	l = this->access(ib);
	if (l < 0 || (size_t)l >= this->pool.size()) return nullptr;//defensive
	return this->pool[(size_t)(l)].ref;
}

//Path queries and path updates expose a..b with split(), which everts a, and
//then restore the previous represented root with make_root(old_root). A path
//query therefore never changes find_root/lca semantics; only a successful
//link, a successful cut and make_root change the represented root.
bool Ctree_lct::path_sum(const tree_node *a, const tree_node *b, long long &out)
{
	tree_node *old_root;
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	old_root = this->find_root(a);
	if (old_root != this->find_root(b)) return false;
	this->split(a, b, ia, ib);
	out = this->pool[(size_t)(ib)].sum;
	this->make_root(old_root);
	return true;
}

bool Ctree_lct::path_min(const tree_node *a, const tree_node *b, long long &out)
{
	tree_node *old_root;
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	old_root = this->find_root(a);
	if (old_root != this->find_root(b)) return false;
	this->split(a, b, ia, ib);
	if (this->pool[(size_t)(ib)].stale) this->refresh_minmax(ib);
	out = this->pool[(size_t)(ib)].mn;
	this->make_root(old_root);
	return true;
}

bool Ctree_lct::path_max(const tree_node *a, const tree_node *b, long long &out)
{
	tree_node *old_root;
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	old_root = this->find_root(a);
	if (old_root != this->find_root(b)) return false;
	this->split(a, b, ia, ib);
	if (this->pool[(size_t)(ib)].stale) this->refresh_minmax(ib);
	out = this->pool[(size_t)(ib)].mx;
	this->make_root(old_root);
	return true;
}

bool Ctree_lct::path_add(const tree_node *a, const tree_node *b, long long delta)
{
	tree_node *old_root;
	int ia;
	int ib;

	if (a == nullptr || b == nullptr) return false;
	old_root = this->find_root(a);
	if (old_root != this->find_root(b)) return false;
	this->split(a, b, ia, ib);
	this->apply_add(ib, delta);
	this->make_root(old_root);
	return true;
}

//List the inclusive path a..b in order. out is cleared first and stays empty
//on failure. b's splay tree holds exactly the path, so an iterative in-order
//walk yields a..b; push_down before descending materialises pending reversals
//and lazy tags. The walk is iterative, so a deep chain uses no call stack.
bool Ctree_lct::path_nodes(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out)
{
	tree_node *old_root;
	std::vector<int> stack;
	int ia;
	int ib;
	int cur;

	out.clear();
	if (a == nullptr || b == nullptr) return false;
	old_root = this->find_root(a);
	if (old_root != this->find_root(b)) return false;
	this->split(a, b, ia, ib);
	cur = ib;
	while (cur != -1 || !stack.empty())
	{
		while (cur != -1)
		{
			this->push_down(cur);
			stack.push_back(cur);
			cur = this->pool[(size_t)(cur)].ch[0];
		}
		cur = stack.back();
		stack.pop_back();
		out.push_back(this->pool[(size_t)(cur)].ref);
		cur = this->pool[(size_t)(cur)].ch[1];
	}
	this->make_root(old_root);
	return true;
}

//Point updates use access() only, so the represented root is unchanged and
//the stored value is the only thing modified (node->value is never written).
bool Ctree_lct::point_set(const tree_node *node, long long value)
{
	int x;

	if (node == nullptr) return false;
	x = this->ensure(node);
	this->access(x);
	this->pool[(size_t)(x)].val = value;
	this->pull(x);
	return true;
}

bool Ctree_lct::point_add(const tree_node *node, long long delta)
{
	int x;

	if (node == nullptr) return false;
	x = this->ensure(node);
	this->access(x);
	this->pool[(size_t)(x)].val = lct_add_wrap(this->pool[(size_t)(x)].val, delta);
	this->pull(x);
	return true;
}

//access() pushes pending lazy tags down to node, so the read sees point and
//path updates alike.
bool Ctree_lct::value_at(const tree_node *node, long long &out)
{
	int x;

	if (node == nullptr) return false;
	x = this->ensure(node);
	this->access(x);
	out = this->pool[(size_t)(x)].val;
	return true;
}

//Register node on first use: the new slot is an isolated node whose value is
//taken from the weight provider when set, otherwise node->value. A null node is
//rejected with -1.
int Ctree_lct::ensure(const tree_node *node)
{
	std::map<const tree_node *, int>::const_iterator it;
	Node fresh;
	int idx;

	if (node == nullptr) return -1;
	it = this->index.find(node);
	if (it != this->index.end()) return it->second;
	idx = (int)this->pool.size();
	fresh.ch[0] = -1;
	fresh.ch[1] = -1;
	fresh.fa = -1;
	fresh.rev = false;
	fresh.val = (this->provider != nullptr) ? this->provider(this->provider_ctx, node) : node->value;
	fresh.sum = fresh.val;
	fresh.mn = fresh.val;
	fresh.mx = fresh.val;
	fresh.lazy = 0;
	fresh.sz = 1;
	fresh.stale = false;
	fresh.ref = const_cast<tree_node *>(node);
	this->pool.push_back(fresh);
	this->index[node] = idx;
	return idx;
}

//An auxiliary root is either the root of its splay tree (fa == -1) or linked
//to a path-parent that does not list it as a child.
bool Ctree_lct::is_root(int x) const
{
	int fa;

	if (x < 0 || (size_t)x >= this->pool.size()) return true;
	fa = this->pool[(size_t)(x)].fa;
	if (fa == -1) return true;
	if (fa < 0 || (size_t)fa >= this->pool.size()) return true;
	return this->pool[(size_t)(fa)].ch[0] != x && this->pool[(size_t)(fa)].ch[1] != x;
}

//Recompute size/sum/min/max from the node value and both splay children.
//Aggregates are order independent, so pending rev tags on children do not
//need to be pushed first.
void Ctree_lct::pull(int x)
{
	Node *node;
	int left;
	int right;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	node = &this->pool[(size_t)(x)];
	node->sz = 1;
	node->sum = node->val;
	node->mn = node->val;
	node->mx = node->val;
	node->stale = false;
	left = node->ch[0];
	if (left != -1)
	{
		node->sz += this->pool[(size_t)(left)].sz;
		node->sum = lct_add_wrap(node->sum, this->pool[(size_t)(left)].sum);
		if (this->pool[(size_t)(left)].stale) node->stale = true;
		else
		{
			if (this->pool[(size_t)(left)].mn < node->mn) node->mn = this->pool[(size_t)(left)].mn;
			if (this->pool[(size_t)(left)].mx > node->mx) node->mx = this->pool[(size_t)(left)].mx;
		}
	}
	right = node->ch[1];
	if (right != -1)
	{
		node->sz += this->pool[(size_t)(right)].sz;
		node->sum = lct_add_wrap(node->sum, this->pool[(size_t)(right)].sum);
		if (this->pool[(size_t)(right)].stale) node->stale = true;
		else
		{
			if (this->pool[(size_t)(right)].mn < node->mn) node->mn = this->pool[(size_t)(right)].mn;
			if (this->pool[(size_t)(right)].mx > node->mx) node->mx = this->pool[(size_t)(right)].mx;
		}
	}
}

//Rebuild exact min/max after a wrapping lazy add marked the splay subtree
//stale. Pushes every pending tag in the subtree, then recomputes size/sum/mn/mx
//bottom-up; O(subtree size), only paid when range/path min/max actually saw a
//wrap (normal queries remain O(1) after split).
void Ctree_lct::refresh_minmax(int root)
{
	std::vector<int> order;
	std::vector<int> stack;
	size_t i;

	if (root < 0 || (size_t)root >= this->pool.size()) return;
	stack.push_back(root);
	while (!stack.empty())
	{
		int u = stack.back();
		int c;
		Node *node;

		stack.pop_back();
		if (u < 0 || (size_t)u >= this->pool.size()) continue;
		this->push_down(u);
		node = &this->pool[(size_t)(u)];
		order.push_back(u);
		c = node->ch[0];
		if (c != -1) stack.push_back(c);
		c = node->ch[1];
		if (c != -1) stack.push_back(c);
	}
	for (i = order.size(); i > 0; --i)
	{
		int u = order[i - 1];
		Node *node = &this->pool[(size_t)(u)];
		int c;
		bool bad = false;

		node->sz = 1;
		node->sum = node->val;
		node->mn = node->val;
		node->mx = node->val;
		c = node->ch[0];
		if (c != -1)
		{
			node->sz += this->pool[(size_t)(c)].sz;
			node->sum = lct_add_wrap(node->sum, this->pool[(size_t)(c)].sum);
			if (this->pool[(size_t)(c)].stale) bad = true;
			else
			{
				if (this->pool[(size_t)(c)].mn < node->mn) node->mn = this->pool[(size_t)(c)].mn;
				if (this->pool[(size_t)(c)].mx > node->mx) node->mx = this->pool[(size_t)(c)].mx;
			}
		}
		c = node->ch[1];
		if (c != -1)
		{
			node->sz += this->pool[(size_t)(c)].sz;
			node->sum = lct_add_wrap(node->sum, this->pool[(size_t)(c)].sum);
			if (this->pool[(size_t)(c)].stale) bad = true;
			else
			{
				if (this->pool[(size_t)(c)].mn < node->mn) node->mn = this->pool[(size_t)(c)].mn;
				if (this->pool[(size_t)(c)].mx > node->mx) node->mx = this->pool[(size_t)(c)].mx;
			}
		}
		node->stale = bad;
	}
}

//Lazy reversal: swap both children and mark the subtree for later push_down.
//sum/min/max/size are unaffected by order.
void Ctree_lct::apply_rev(int x)
{
	int tmp;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	tmp = this->pool[(size_t)(x)].ch[0];
	this->pool[(size_t)(x)].ch[0] = this->pool[(size_t)(x)].ch[1];
	this->pool[(size_t)(x)].ch[1] = tmp;
	this->pool[(size_t)(x)].rev = !this->pool[(size_t)(x)].rev;
}

//Lazy addition to every node in the splay subtree: aggregates move by
//delta * size and the tag is passed on later.
void Ctree_lct::apply_add(int x, long long delta)
{
	Node *node;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	if (delta == 0) return;
	node = &this->pool[(size_t)(x)];
	node->val = lct_add_wrap(node->val, delta);
	if (node->ch[0] == -1 && node->ch[1] == -1)
	{
		node->sum = node->val;
		node->mn = node->val;
		node->mx = node->val;
		node->stale = false;
	}
	else
	{
		node->sum = lct_add_wrap(node->sum, lct_mul_wrap(delta, (long long)node->sz));
		if (!node->stale && lct_add_safe(node->mn, node->mx, delta))
		{
			node->mn = lct_add_wrap(node->mn, delta);
			node->mx = lct_add_wrap(node->mx, delta);
		}
		else
		{
			node->stale = true;//min/max now require exact leaf refresh
		}
	}
	node->lazy = lct_add_wrap(node->lazy, delta);
}

//Push reversal first, then pending addition, to both children (no-ops for
//missing children). Both tags are cleared on x.
void Ctree_lct::push_down(int x)
{
	Node *node;
	long long lazy;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	node = &this->pool[(size_t)(x)];
	if (node->rev)
	{
		this->apply_rev(node->ch[0]);
		this->apply_rev(node->ch[1]);
		node->rev = false;
	}
	lazy = node->lazy;
	if (lazy != 0)
	{
		this->apply_add(node->ch[0], lazy);
		this->apply_add(node->ch[1], lazy);
		node->lazy = 0;
	}
}

//Standard splay rotation around x over its parent y. If y was an auxiliary
//root, x inherits y's path-parent as fa and stays an auxiliary root;
//otherwise z gets x as its child. The middle subtree moves from x to y.
void Ctree_lct::rotate(int x)
{
	int y;
	int z;
	int k;
	int middle;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	y = this->pool[(size_t)(x)].fa;
	if (y < 0 || (size_t)y >= this->pool.size()) return;
	z = this->pool[(size_t)(y)].fa;
	k = (this->pool[(size_t)(y)].ch[1] == x) ? 1 : 0;
	middle = this->pool[(size_t)(x)].ch[k ^ 1];
	if (!this->is_root(y))
	{
		if (this->pool[(size_t)(z)].ch[0] == y) this->pool[(size_t)(z)].ch[0] = x;
		else this->pool[(size_t)(z)].ch[1] = x;
	}
	this->pool[(size_t)(x)].fa = z;
	this->pool[(size_t)(x)].ch[k ^ 1] = y;
	this->pool[(size_t)(y)].fa = x;
	this->pool[(size_t)(y)].ch[k] = middle;
	if (middle != -1) this->pool[(size_t)(middle)].fa = y;
	this->pull(y);
	this->pull(x);
}

//Iterative splay: collect the auxiliary path from x to its splay root,
//push it down top-down (so rev/lazy tags are materialised before any rotation
//reads children), then run zig / zig-zig / zig-zag rotations.
void Ctree_lct::splay(int x)
{
	std::vector<int> stack;
	int y;
	int p;
	int g;
	size_t i;

	if (x < 0 || (size_t)x >= this->pool.size()) return;
	for (y = x; y != -1; y = this->pool[(size_t)(y)].fa)
	{
		stack.push_back(y);
		if (this->is_root(y)) break;
	}
	for (i = stack.size(); i > 0; --i) this->push_down(stack[i - 1]);
	while (!this->is_root(x))
	{
		p = this->pool[(size_t)(x)].fa;
		g = this->pool[(size_t)(p)].fa;
		if (this->is_root(p))
		{
			this->rotate(x);
		}
		else if ((this->pool[(size_t)(p)].ch[0] == x) == (this->pool[(size_t)(g)].ch[0] == p))
		{
			this->rotate(p);
			this->rotate(x);
		}
		else
		{
			this->rotate(x);
			this->rotate(x);
		}
	}
	this->pull(x);
}

//Expose the preferred path from the represented root to x. The old right
//child of each visited node becomes a separate auxiliary tree whose fa is its
//path-parent. The returned value is the last visited node: the represented
//root on a plain access, or the LCA when called right after another access.
//last already has y as its fa, so only y's new right child is assigned.
int Ctree_lct::access(int x)
{
	int last = -1;
	int y;

	if (x < 0 || (size_t)x >= this->pool.size()) return -1;
	for (y = x; y != -1; y = this->pool[(size_t)(y)].fa)
	{
		this->splay(y);
		this->pool[(size_t)(y)].ch[1] = last;
		this->pull(y);
		last = y;
	}
	this->splay(x);
	return last;
}

//Expose a..b: evert a, then access b, so b's splay tree contains exactly the
//path a..b in in-order. The represented root becomes a; query callers save
//the old root first and restore it afterwards. a and b must be non-null
//(callers check that before calling); ia/ib receive the pool handles.
void Ctree_lct::split(const tree_node *a, const tree_node *b, int &ia, int &ib)
{
	ia = -1;
	ib = -1;
	if (a == nullptr || b == nullptr) return;
	ia = this->ensure(a);
	ib = this->ensure(b);
	this->make_root(a);
	this->access(ib);
}

#ifndef TREE_LCT_TEST
#define TREE_LCT_TEST 0//1
#endif

#if TREE_LCT_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_LCT_TEST\n\n";

	return 0;
}
#endif
