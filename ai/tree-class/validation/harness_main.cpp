// ai/tree-class/validation/harness_main.cpp
// Behavioral validation for the generic tree data structure and the
// underlying tree algorithm library in src/tree.
#include "tree.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &name)
{
	if (ok)
	{
		++g_pass;
		return;
	}
	++g_fail;
	std::printf("FAIL: %s\n", name.c_str());
}

static std::vector<long long> values_of(const std::vector<tree_node *> &nodes)
{
	std::vector<long long> out;

	for (size_t i = 0; i < nodes.size(); ++i) out.push_back(nodes[i]->value);
	return out;
}

static bool vec_eq(const std::vector<long long> &a, const std::vector<long long> &b)
{
	return a == b;
}

// ---------------------------------------------------------------------
// Legacy tree_node / Ctree API compatibility and core container behavior
// ---------------------------------------------------------------------

class CountVisitor : public Ctree_func
{
public:
	int visits;
	CountVisitor() : visits(0) {}
	virtual int runme(void *node)
	{
		if (node != nullptr) ++this->visits;
		return 0;
	}
};

static void test_legacy_node_api()
{
	tree_node root(1, "root");
	tree_node a(2, "a");
	tree_node b(3, "b");
	tree_node c(4, "c");

	check(root.is_root() && root.is_leaf(), "legacy: fresh node parentless/leaf");
	root += &a;
	root += &b;
	a += &c;
	check(root.sub_node_count() == 2 && a.sub_node_count() == 1, "legacy: children count");
	check(a.parent == &root && c.parent == &a, "legacy: parent links maintained");
	check(root.is_ancestor_of(&c) && a.is_ancestor_of(&c) && !c.is_ancestor_of(&a),
		"legacy: ancestor relation");
	check(c.depth() == 2 && c.root() == &root, "legacy: depth/root");
	check(root.child(0) == &a && root.child(1) == &b && root.child(2) == nullptr, "legacy: child(index)");
	check(c.traversal(&root, nullptr) == 4, "legacy: recursion fixed (4 nodes)");
	{
		CountVisitor v;
		Ctree t;
		t += &root;
		check(t.traversal(&t, &v) == 4 && v.visits == 4, "legacy: Ctree traversal count");
	}
	check(!root.add_sub_node(&root), "legacy: self attach rejected");
	check(!c.add_sub_node(&root), "legacy: ancestor cycle rejected");
	check(!root.add_sub_node(&a), "legacy: duplicate child rejected");
	//reparent b under a: detaches from root first
	check(a.add_sub_node(&b), "legacy: reparent accepted");
	check(b.parent == &a && root.sub_node_count() == 1 && a.sub_node_count() == 2,
		"legacy: reparent moved node");
	b.detach();
	check(b.parent == nullptr && a.sub_node_count() == 1, "legacy: detach clears parent");
	check(root.remove_sub_node(&a), "legacy: remove child");
	check(a.parent == nullptr && root.sub_node_count() == 0, "legacy: remove child clears parent");
	check(!root.remove_sub_node(&a), "legacy: remove absent child false");
	//legacy operator+=(void*) with a tree_node pointer
	tree_node d(5, "d");
	root += (void *)&d;
	check(root.sub_node_count() == 1 && d.parent == &root, "legacy: +=(void*) works");
	root.clear_sub_nodes();
	check(root.sub_node_count() == 0 && d.parent == nullptr, "legacy: clear_sub_nodes");
	(void)b;
}

static void test_core_ctree()
{
	Ctree t;

	check(t.empty() && t.size() == 0 && t.height() == 0 && t.root_count() == 0, "core: empty tree");
	tree_node *r = t.new_root(1, "r");
	tree_node *a = t.new_child(r, 2, "a");
	t.new_child(r, 3, "b");
	tree_node *c = t.new_child(a, 4, "c");
	check(t.size() == 4 && t.root_count() == 1 && t.root() == r && t.height() == 3, "core: size/height/root");
	check(t.contains(r) && t.contains(c) && !t.contains(nullptr), "core: contains");
	check(t.new_child(nullptr, 9, "x") == nullptr, "core: new_child null parent");
	check(t.new_child(r, 5, "d") != nullptr && r->sub_node_count() == 3, "core: new_child appends");
	check(t.remove_node(c, true), "core: remove owned leaf");
	check(t.size() == 4 && a->sub_node_count() == 0, "core: remove owned reduces size");
	check(t.remove_root(r, false), "core: remove_root non-destroy");
	check(t.empty() && r->parent == nullptr && t.owned_nodes.size() == 4,
		"core: removed owned root stays tracked");
	t.clear();
	check(t.owned_nodes.empty(), "core: clear releases owned");
	//legacy external node is not owned/deleted
	{
		Ctree ext;
		tree_node stack_root(10, "s");
		tree_node stack_child(11, "sc");
		stack_root += &stack_child;
		ext += &stack_root;
		check(ext.size() == 2 && ext.owned_nodes.empty(), "core: legacy add non-owning");
		check(ext.remove_root(&stack_root, true), "core: remove external root");
		check(ext.empty(), "core: remove external root detaches");
		check(stack_root.parent == nullptr && stack_child.parent == &stack_root, "core: external nodes intact");
	}
	//owned node attached under an external parent stays safe when the owner clears
	{
		Ctree mixed;
		tree_node ext(20, "ext");
		mixed.new_child(&ext, 21, "owned-child");
		check(ext.sub_node_count() == 1 && mixed.owned_nodes.size() == 1, "core: mixed ownership attach");
		mixed.clear();
		check(ext.sub_node_count() == 0 && mixed.owned_nodes.empty(), "core: mixed ownership clear detaches");
	}
	//copy ctor / assignment are deep and independent
	{
		Ctree src;
		tree_node *sr = src.new_root(7, "sr");
		tree_node *sc = src.new_child(sr, 8, "sc");
		Ctree copy(src);
		Ctree assigned;
		assigned = src;
		check(copy.size() == 2 && copy.height() == 2 && copy.root() != sr, "core: copy ctor deep");
		check(assigned.size() == 2 && assigned.root() != sr, "core: assignment deep");
		check(Ctree_algo::equal(src.root(), copy.root()), "core: copy equal structurally");
		copy.root()->value = 99;
		check(src.root()->value == 7, "core: copy independent");
		tree_node *cc = copy.root()->child(0);
		check(cc != nullptr && cc->parent == copy.root() && cc->value == sc->value, "core: copy parent links");
		copy.clear();
		check(copy.empty(), "core: copied tree clear");
	}
	//multi-root forest traversals
	{
		Ctree forest;
		tree_node *r1 = forest.new_root(1, "r1");
		tree_node *r2 = forest.new_root(2, "r2");
		forest.new_child(r1, 3, "r1c");
		forest.new_child(r2, 4, "r2c");
		check(forest.root_count() == 2 && forest.root(0) == r1 && forest.root(1) == r2 &&
			forest.root(2) == nullptr, "core: forest roots");
		check(forest.size() == 4 && forest.height() == 2, "core: forest size/height");
		std::vector<long long> pre = values_of(forest.preorder());
		std::vector<long long> post = values_of(forest.postorder());
		std::vector<long long> lvl = values_of(forest.level_order());
		check(vec_eq(pre, std::vector<long long>{1, 3, 2, 4}), "core: forest preorder");
		check(vec_eq(post, std::vector<long long>{3, 1, 4, 2}), "core: forest postorder");
		check(vec_eq(lvl, std::vector<long long>{1, 2, 3, 4}), "core: forest level order");
	}
}

// ---------------------------------------------------------------------
// Generic tree algorithms
// ---------------------------------------------------------------------

static void build_generic(Ctree &t, tree_node *&r, tree_node *&a, tree_node *&b,
	tree_node *&c, tree_node *&d, tree_node *&e, tree_node *&f, tree_node *&g)
{
	r = t.new_root(1, "r");
	a = t.new_child(r, 2, "a");
	b = t.new_child(r, 3, "b");
	c = t.new_child(r, 4, "c");
	d = t.new_child(a, 5, "d");
	e = t.new_child(a, 6, "e");
	f = t.new_child(c, 7, "f");
	g = t.new_child(e, 8, "g");
}

static void test_generic_algorithms()
{
	Ctree t;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(t, r, a, b, c, d, e, f, g);

	check(Ctree_algo::size(r) == 8 && Ctree_algo::height(r) == 4, "algo: size/height");
	check(Ctree_algo::leaves(r) == 4, "algo: leaves");
	check(Ctree_algo::degree(r) == 3 && Ctree_algo::degree(a) == 2 && Ctree_algo::degree(d) == 0,
		"algo: degree");
	check(Ctree_algo::depth(r) == 0 && Ctree_algo::depth(a) == 1 && Ctree_algo::depth(g) == 3,
		"algo: depth");
	check(Ctree_algo::max_width(r) == 3, "algo: max width");
	check(Ctree_algo::sum_depths(r) == 12, "algo: sum of depths");
	check(Ctree_algo::subtree_size(a) == 4 && Ctree_algo::subtree_size(b) == 1, "algo: subtree size");

	{
		std::vector<tree_node *> pre, post, lvl, in;
		std::vector<tree_node *> rpre, rpost, rin;
		Ctree_algo::preorder(r, pre);
		Ctree_algo::postorder(r, post);
		Ctree_algo::level_order(r, lvl);
		Ctree_algo::preorder_recursive(r, rpre);
		Ctree_algo::postorder_recursive(r, rpost);
		check(vec_eq(values_of(pre), std::vector<long long>{1, 2, 5, 6, 8, 3, 4, 7}), "algo: preorder");
		check(vec_eq(values_of(post), std::vector<long long>{5, 8, 6, 2, 3, 7, 4, 1}),
			"algo: postorder");
		check(vec_eq(values_of(lvl), std::vector<long long>{1, 2, 3, 4, 5, 6, 7, 8}), "algo: level order");
		check(values_of(pre) == values_of(rpre) && values_of(post) == values_of(rpost),
			"algo: recursive variants match iterative");
		check(in.empty(), "algo: inorder output cleared");
	}
	{
		std::vector<tree_node *> empty_pre;
		Ctree_algo::preorder(nullptr, empty_pre);
		check(empty_pre.empty(), "algo: null preorder");
		check(Ctree_algo::size(nullptr) == 0 && Ctree_algo::height(nullptr) == 0 &&
			Ctree_algo::leaves(nullptr) == 0 && Ctree_algo::max_width(nullptr) == 0 &&
			Ctree_algo::sum_depths(nullptr) == 0 && Ctree_algo::diameter(nullptr) == 0 &&
			Ctree_algo::center(nullptr) == nullptr && Ctree_algo::centroid(nullptr) == nullptr,
			"algo: null/empty measurements");
		check(Ctree_algo::lca(nullptr, r) == nullptr && Ctree_algo::distance(nullptr, r) == -1,
			"algo: null LCA/distance");
		check(Ctree_algo::is_balanced(nullptr) && Ctree_algo::is_full(nullptr) &&
			Ctree_algo::is_complete(nullptr) && Ctree_algo::is_perfect(nullptr) &&
			Ctree_algo::is_bst(nullptr) && Ctree_algo::is_symmetric(nullptr),
			"algo: empty binary predicates");
	}

	check(Ctree_algo::lca(d, f) == r && Ctree_algo::lca(e, g) == e &&
		Ctree_algo::lca(a, b) == r && Ctree_algo::lca(g, g) == g, "algo: LCA");
	check(Ctree_algo::distance(d, f) == 4 && Ctree_algo::distance(e, g) == 1 &&
		Ctree_algo::distance(g, g) == 0, "algo: distance");
	{
		std::vector<tree_node *> path;
		check(Ctree_algo::path_between(d, g, path) && path.size() == 4 &&
			path[0] == d && path[1] == a && path[2] == e && path[3] == g, "algo: path d->g");
		check(Ctree_algo::path_between(g, d, path) && path.size() == 4 && path[0] == g && path[3] == d,
			"algo: path g->d");
		check(!Ctree_algo::path_between(nullptr, r, path) && path.empty(), "algo: null path");
	}
	{
		std::vector<tree_node *> anc;
		Ctree_algo::ancestors(g, anc);
		check(vec_eq(values_of(anc), std::vector<long long>{6, 2, 1}), "algo: ancestors nearest first");
		anc.clear();
		Ctree_algo::ancestors(r, anc);
		check(anc.empty(), "algo: root has no strict ancestors");
		check(Ctree_algo::is_ancestor(r, g) && Ctree_algo::is_ancestor(a, d) &&
			!Ctree_algo::is_ancestor(d, a) && !Ctree_algo::is_ancestor(r, r), "algo: is_ancestor");
	}
	{
		std::vector<tree_node *> dp;
		int diam = Ctree_algo::diameter(r, &dp);
		check(diam == 5 && dp.size() == 6, "algo: diameter and path");
		check((dp.front() == f && dp.back() == g) || (dp.front() == g && dp.back() == f),
			"algo: diameter endpoints");
		check(Ctree_algo::diameter(r, nullptr) == 5, "algo: diameter without path");
		//edge cases
		Ctree one;
		tree_node *only = one.new_root(11, "only");
		int d0 = Ctree_algo::diameter(only, &dp);
		check(d0 == 0 && dp.size() == 1 && dp[0] == only, "algo: single-node diameter");
	}
	{
		std::vector<tree_node *> cs;
		Ctree_algo::centers(r, cs);
		check(cs.size() == 2 && ((cs[0] == r && cs[1] == a) || (cs[0] == a && cs[1] == r)),
			"algo: two centers");
		check(Ctree_algo::center(r) == cs[0], "algo: center returns first of centers");
		Ctree chain;
		tree_node *p = chain.new_root(1, "0");
		for (int i = 1; i < 5; ++i) p = chain.new_child(p, i + 1, "n");
		Ctree_algo::centers(chain.root(), cs);
		check(cs.size() == 1 && cs[0]->value == 3, "algo: one center (odd diameter path)");
		check(Ctree_algo::centroid(r) == r, "algo: centroid");
		Ctree small;
		tree_node *s0 = small.new_root(1, "s0");
		tree_node *s1 = small.new_child(s0, 2, "s1");
		tree_node *s2 = small.new_child(s0, 3, "s2");
		s1 = small.new_child(s1, 4, "s3");//s0 subtree: s1->s3; s2 leaf
		(void)s1;
		(void)s2;
		tree_node *s4 = small.new_child(small.root(), 5, "s4");
		(void)s4;
		//s0 children: s1 (with s3), s2, s4 -> centroid is s0
		check(Ctree_algo::centroid(small.root()) == s0, "algo: centroid on branched tree");
	}
	check(Ctree_algo::max_path_sum(r) == 28, "algo: max path sum");
	{
		Ctree neg;
		tree_node *nr = neg.new_root(-5, "n");
		neg.new_child(nr, -2, "c");
		check(Ctree_algo::max_path_sum(nr) == -2, "algo: max path sum negative values");
		check(Ctree_algo::max_path_sum(nullptr) == 0, "algo: max path sum empty");
		check(Ctree_algo::tree_max_independent_set(nullptr) == 0, "algo: MWIS empty");
		check(Ctree_algo::tree_max_independent_set(nr) == 0, "algo: MWIS negative => empty set");
	}
	{
		Ctree star;
		tree_node *sr = star.new_root(10, "s");
		star.new_child(sr, 1, "a");
		star.new_child(sr, 1, "b");
		star.new_child(sr, 1, "c");
		check(Ctree_algo::tree_max_independent_set(sr) == 10, "algo: MWIS star");
		Ctree path;
		tree_node *p0 = path.new_root(1, "p0");
		tree_node *p1 = path.new_child(p0, 2, "p1");
		tree_node *p2 = path.new_child(p1, 3, "p2");
		path.new_child(p2, 4, "p3");
		check(Ctree_algo::tree_max_independent_set(p0) == 6, "algo: MWIS path 1-2-3-4");
		check(Ctree_algo::max_path_sum(p0) == 10, "algo: max path sum chain");
	}
	check(Ctree_algo::find(r, 7) == f && Ctree_algo::find(r, 99) == nullptr, "algo: find");
	check(Ctree_algo::equal(r, a->parent) && !Ctree_algo::equal(r, a), "algo: equal");
	{
		std::vector<tree_node *> mir;
		Ctree_algo::mirror(a);
		Ctree_algo::preorder(a, mir);
		check(vec_eq(values_of(mir), std::vector<long long>{2, 6, 8, 5}), "algo: mirror reverses children");
		Ctree_algo::mirror(a);
	}
	check(!Ctree_algo::has_cycle(r), "algo: has_cycle false on valid tree");
	//structure corruption detection (non-owning raw nodes)
	{
		tree_node x(1, "x");
		tree_node y(2, "y");
		x += &y;
		check(!Ctree_algo::has_cycle(&x), "algo: has_cycle valid raw pair");
		y.parent = nullptr;
		check(Ctree_algo::has_cycle(&x), "algo: broken parent link detected");
		y.parent = &x;
		//root->parent pointing back into its own subtree counts as a cycle
		x.parent = &y;
		check(Ctree_algo::has_cycle(&x), "algo: root parent re-entering subtree detected");
		x.parent = nullptr;
		y.parent = &x;
	}
	{
		Ctree ds;
		tree_node *dr = ds.new_root(1, "dr");
		tree_node *dc = ds.new_child(dr, 2, "dc");
		dc->parent = nullptr;
		check(Ctree_algo::has_cycle(dr), "algo: has_cycle degraded tree");
	}
}

static void build_binary(Ctree &t, const std::vector<long long> &values,
	std::vector<tree_node *> &nodes, tree_node *&root)
{
	nodes.clear();
	root = nullptr;
	if (values.empty()) return;
	root = t.new_root(values[0], "b");
	nodes.push_back(root);
	for (size_t i = 1; i < values.size(); ++i)
	{
		tree_node *n = t.new_child(nodes[(i - 1) / 2], values[i], "b");
		nodes.push_back(n);
	}
}

static void test_binary_algorithms()
{
	//complete perfect tree 1..7
	{
		Ctree t;
		std::vector<tree_node *> nodes;
		tree_node *root;
		build_binary(t, std::vector<long long>{1, 2, 3, 4, 5, 6, 7}, nodes, root);
		check(Ctree_algo::is_balanced(root) && Ctree_algo::is_full(root) &&
			Ctree_algo::is_complete(root) && Ctree_algo::is_perfect(root),
			"binary: perfect/complete/full/balanced flags");
		check(!Ctree_algo::is_symmetric(root), "binary: 1..7 tree is not symmetric");
		check(!Ctree_algo::is_bst(root), "binary: heap-order values are not BST");
		std::vector<tree_node *> pre = t.preorder();
		check(vec_eq(values_of(pre), std::vector<long long>{1, 2, 4, 5, 3, 6, 7}), "binary: preorder");
		std::vector<tree_node *> in;
		Ctree_algo::inorder(root, in);
		check(vec_eq(values_of(in), std::vector<long long>{4, 2, 5, 1, 6, 3, 7}), "binary: inorder");
		Ctree_algo::inorder_recursive(root, in);
		check(vec_eq(values_of(in), std::vector<long long>{4, 2, 5, 1, 6, 3, 7}), "binary: recursive inorder");
		check(Ctree_algo::diameter(root) == 4, "binary: perfect diameter");
	}
	//BST-shaped complete tree values 4,2,6,1,3,5,7
	{
		Ctree t;
		std::vector<tree_node *> nodes;
		tree_node *root;
		build_binary(t, std::vector<long long>{4, 2, 6, 1, 3, 5, 7}, nodes, root);
		check(Ctree_algo::is_bst(root), "binary: BST validation");
		check(Ctree_algo::is_balanced(root) && Ctree_algo::is_perfect(root), "binary: BST shape");
		nodes[3]->value = 9;//1 -> 9 : breaks ordering
		check(!Ctree_algo::is_bst(root), "binary: BST detects disorder");
		nodes[3]->value = 1;
		nodes[1]->value = 4;//duplicate root key
		check(!Ctree_algo::is_bst(root), "binary: BST rejects duplicates");
	}
	//symmetric tree with equal values
	{
		Ctree t;
		tree_node *r = t.new_root(1, "r");
		tree_node *l = t.new_child(r, 2, "l");
		tree_node *rr = t.new_child(r, 2, "r");
		t.new_child(l, 3, "ll");
		t.new_child(l, 4, "lr");
		t.new_child(rr, 4, "rl");
		t.new_child(rr, 3, "rr");
		check(Ctree_algo::is_symmetric(r), "binary: symmetric true");
		check(!Ctree_algo::is_bst(r), "binary: symmetric duplicates not BST");
		Ctree_algo::mirror(r);
		check(Ctree_algo::is_symmetric(r), "binary: mirror keeps symmetric");
		check(Ctree_algo::equal(r, r), "binary: equal self");
	}
	//incomplete / unbalanced / non-full shapes
	{
		Ctree t;
		tree_node *r = t.new_root(1, "r");
		tree_node *l = t.new_child(r, 2, "l");
		tree_node *rr = t.new_child(r, 3, "r");
		t.new_child(l, 4, "ll");//root left+right; left has left only -> complete
		check(Ctree_algo::is_complete(r), "binary: complete with last-level left child");
		check(!Ctree_algo::is_full(r), "binary: not full (one child)");
		check(!Ctree_algo::is_perfect(r), "binary: not perfect");
		check(Ctree_algo::is_balanced(r), "binary: balanced with one child");
		Ctree u;
		tree_node *ur = u.new_root(1, "ur");
		tree_node *ul = u.new_child(ur, 2, "ul");
		u.new_child(ul, 3, "ull");
		check(!Ctree_algo::is_balanced(ur), "binary: unbalanced chain");
		check(!Ctree_algo::is_complete(ur), "binary: chain with left children is not complete? (root->left->left)");
		(void)rr;
	}
	//non-binary nodes invalidate binary helpers
	{
		Ctree t;
		tree_node *r = t.new_root(1, "r");
		t.new_child(r, 2, "a");
		t.new_child(r, 3, "b");
		t.new_child(r, 4, "c");
		check(!Ctree_algo::is_balanced(r) && !Ctree_algo::is_full(r) &&
			!Ctree_algo::is_complete(r) && !Ctree_algo::is_perfect(r) &&
			!Ctree_algo::is_bst(r) && !Ctree_algo::is_symmetric(r), "binary: n-ary rejected");
	}
}

static void test_deep_tree()
{
	Ctree t;
	const int n = 5001;
	tree_node *root = t.new_root(0, "root");
	tree_node *p = root;
	for (int i = 1; i < n; ++i) p = t.new_child(p, i, "n");
	check(t.size() == (size_t)n && t.height() == n, "deep: container size/height iterative");
	check(Ctree_algo::size(root) == (size_t)n && Ctree_algo::height(root) == n, "deep: algo size/height");
	check(Ctree_algo::leaves(root) == 1 && Ctree_algo::max_width(root) == 1, "deep: leaves/width");
	std::vector<tree_node *> pre, post, lvl;
	Ctree_algo::preorder(root, pre);
	Ctree_algo::postorder(root, post);
	Ctree_algo::level_order(root, lvl);
	check(pre.size() == (size_t)n && post.size() == (size_t)n && lvl.size() == (size_t)n,
		"deep: iterative traversals");
	check(pre.front()->value == 0 && pre.back()->value == n - 1 && post.front()->value == n - 1 &&
		post.back()->value == 0, "deep: traversal endpoints");
	check(Ctree_algo::diameter(root) == n - 1, "deep: diameter");
	check(Ctree_algo::centroid(root) == pre[2500], "deep: centroid at n/2");
	check(!Ctree_algo::is_balanced(root), "deep: chain not balanced");
	check(Ctree_algo::tree_max_independent_set(root) > 0, "deep: MWIS iterative");
	check(Ctree_algo::max_path_sum(root) == (long long)(n - 1) * n / 2, "deep: max path sum iterative");
	check(Ctree_algo::distance(pre.front(), pre.back()) == n - 1, "deep: distance");
	std::vector<tree_node *> anc;
	Ctree_algo::ancestors(pre.back(), anc);
	check(anc.size() == (size_t)(n - 1), "deep: ancestors iterative");
}

// ---------------------------------------------------------------------
// Specialized data structures
// ---------------------------------------------------------------------

static void test_bst()
{
	Ctree_bst bst;
	long long out = -999;

	check(bst.empty() && bst.size() == 0 && bst.height() == 0 && bst.validate(), "bst: empty");
	check(!bst.min(out) && out == -999 && !bst.max(out) && !bst.kth(0, out), "bst: empty queries");
	long long keys[] = {50, 30, 70, 20, 40, 60, 80};
	for (int i = 0; i < 7; ++i) check(bst.insert(keys[i]), "bst: insert new");
	check(!bst.insert(30), "bst: duplicate insert false");
	check(bst.size() == 7 && bst.height() == 3 && bst.validate(), "bst: shape/validate");
	check(bst.contains(50) && bst.contains(20) && bst.contains(80) && !bst.contains(99), "bst: contains");
	check(bst.min(out) && out == 20 && bst.max(out) && out == 80, "bst: min/max");
	check(bst.floor(45, out) && out == 40 && bst.floor(20, out) && out == 20 &&
		!bst.floor(19, out) && out == 20, "bst: floor");
	check(bst.ceil(45, out) && out == 50 && bst.ceil(80, out) && out == 80 &&
		!bst.ceil(81, out) && out == 80, "bst: ceil");
	check(bst.predecessor(50, out) && out == 40 && bst.predecessor(60, out) && out == 50 &&
		!bst.predecessor(20, out), "bst: predecessor");
	check(bst.successor(50, out) && out == 60 && bst.successor(60, out) && out == 70 &&
		!bst.successor(80, out), "bst: successor");
	check(bst.kth(0, out) && out == 20 && bst.kth(3, out) && out == 50 && bst.kth(6, out) && out == 80 &&
		!bst.kth(7, out), "bst: kth");
	check(bst.rank(20) == 0 && bst.rank(50) == 3 && bst.rank(60) == 4 && bst.rank(81) == 7 &&
		bst.rank(19) == 0, "bst: rank");
	{
		std::vector<long long> in, lvl;
		bst.inorder(in);
		bst.level_order(lvl);
		check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "bst: inorder sorted");
		check(vec_eq(lvl, std::vector<long long>{50, 30, 70, 20, 40, 60, 80}), "bst: level order");
	}
	check(bst.erase(20) && bst.erase(30) && bst.erase(50) && bst.erase(80), "bst: erase variants");
	check(!bst.erase(50) && !bst.erase(9999), "bst: erase absent");
	check(bst.size() == 3 && bst.validate() && bst.contains(40) && bst.contains(60) &&
		bst.contains(70) && !bst.contains(50), "bst: after erase");
	check(bst.erase(40) && bst.erase(60) && bst.erase(70) && bst.empty() && bst.validate(),
		"bst: erase to empty");
	bst.insert(5);
	bst.insert(3);
	check(bst.validate() && bst.size() == 2, "bst: reuse after clear");
	//deep copy / assignment
	{
		Ctree_bst src;
		src.insert(4);
		src.insert(2);
		src.insert(6);
		src.insert(1);
		src.insert(3);
		Ctree_bst copy(src);
		Ctree_bst assigned;
		assigned = src;
		std::vector<long long> in, in2;
		copy.inorder(in);
		assigned.inorder(in2);
		check(copy.validate() && copy.size() == 5 && copy.height() == 3 &&
			vec_eq(in, std::vector<long long>{1, 2, 3, 4, 6}), "bst: copy ctor");
		check(assigned.validate() && in2 == in, "bst: assignment");
		check(copy.root != src.root && copy.root->left != src.root->left, "bst: copy nodes distinct");
		copy.erase(4);
		copy.insert(9);
		check(src.contains(4) && !src.contains(9) && src.size() == 5, "bst: copy independent");
		check(copy.validate() && copy.size() == 5, "bst: copy mutated valid");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == 5, "bst: self assignment");
	}

	//deep sorted insert must stay iterative
	{
		Ctree_bst deep;
		for (int i = 0; i < 3000; ++i) check(deep.insert(i), "bst: deep insert");
		check(deep.size() == 3000 && deep.height() == 3000 && deep.validate(), "bst: deep height");
		check(deep.kth(2999, out) && out == 2999 && deep.rank(2999) == 2999, "bst: deep kth/rank");
		check(deep.erase(1500) && deep.size() == 2999 && deep.validate(), "bst: deep erase");
		deep.clear();
		check(deep.empty(), "bst: clear");
	}
	//random differential against std::set
	{
		Ctree_bst rnd;
		std::set<long long> ref;
		unsigned int seed = 123456789u;
		for (int step = 0; step < 1200; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			long long key = (long long)((seed >> 8) % 200) - 50;
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 3);
			if (op == 0) check(rnd.insert(key) == ref.insert(key).second, "bst: random insert");
			else if (op == 1) check(rnd.erase(key) == (ref.erase(key) != 0), "bst: random erase");
			else check(rnd.contains(key) == (ref.count(key) != 0), "bst: random contains");
			if (step % 50 == 0)
			{
				bool ok = rnd.size() == ref.size() && rnd.validate();
				std::vector<long long> got, want(ref.begin(), ref.end());
				rnd.inorder(got);
				ok = ok && got == want;
				check(ok, "bst: random check");
			}
		}
	}
}

static void test_avl()
{
	Ctree_avl avl;
	long long out = 0;

	check(avl.empty() && avl.size() == 0 && avl.height() == 0 && avl.validate(), "avl: empty");
	check(!avl.min(out) && !avl.max(out) && !avl.contains(1), "avl: empty queries");
	for (int i = 1; i <= 2000; ++i) check(avl.insert(i), "avl: sorted insert");
	check(avl.size() == 2000 && avl.validate(), "avl: sorted validate");
	check(avl.height() <= 16, "avl: sorted height bounded");
	check(avl.min(out) && out == 1 && avl.max(out) && out == 2000, "avl: min/max");
	check(!avl.insert(1000), "avl: duplicate insert false");
	check(avl.contains(1) && avl.contains(1000) && avl.contains(2000) && !avl.contains(2001),
		"avl: contains");
	check(avl.kth(0, out) && out == 1 && avl.kth(1999, out) && out == 2000 &&
		!avl.kth(2000, out), "avl: kth");
	check(avl.rank(1000) == 999 && avl.rank(1) == 0 && avl.rank(2001) == 2000, "avl: rank");
	check(avl.floor(1000, out) && out == 1000 && avl.floor(1001, out) && out == 1001 &&
		avl.ceil(999, out) && out == 999 && avl.ceil(0, out) && out == 1, "avl: floor/ceil");
	check(avl.predecessor(1000, out) && out == 999 && avl.successor(1000, out) && out == 1001 &&
		!avl.predecessor(1, out) && !avl.successor(2000, out), "avl: pred/succ");
	{
		std::vector<long long> in;
		avl.inorder(in);
		bool sorted = in.size() == 2000;
		for (size_t i = 0; i < in.size(); ++i) if (in[i] != (long long)i + 1) sorted = false;
		check(sorted, "avl: inorder sorted");
	}
	for (int i = 2; i <= 2000; i += 2) check(avl.erase(i), "avl: erase evens");
	check(avl.size() == 1000 && avl.validate(), "avl: after erase validate");
	for (int i = 2; i <= 2000; i += 2) check(!avl.erase(i), "avl: erase missing false");
	check(avl.erase(1) && avl.erase(1999) && avl.validate(), "avl: erase boundaries");
	avl.clear();
	check(avl.empty() && avl.validate(), "avl: clear");
	avl.insert(5);
	avl.insert(3);
	check(avl.validate() && avl.size() == 2, "avl: reuse");
	//deep copy / assignment
	{
		Ctree_avl src;
		for (int i = 1; i <= 20; ++i) src.insert(i);
		Ctree_avl copy(src);
		Ctree_avl assigned;
		assigned = src;
		std::vector<long long> a, b;
		copy.inorder(a);
		assigned.inorder(b);
		check(copy.validate() && copy.size() == 20 && copy.height() == src.height() &&
			a == b && a.front() == 1 && a.back() == 20, "avl: copy ctor");
		check(assigned.validate() && assigned.height() == src.height(), "avl: assignment");
		check(copy.root != src.root, "avl: copy nodes distinct");
		for (int i = 1; i <= 10; ++i) copy.erase(i);
		check(src.contains(1) && src.size() == 20 && copy.size() == 10 && copy.validate(),
			"avl: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == 20, "avl: self assignment");
	}

	//random differential against std::set
	{
		Ctree_avl rnd;
		std::set<long long> ref;
		unsigned int seed = 987654321u;
		for (int step = 0; step < 1500; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			long long key = (long long)((seed >> 8) % 300) - 150;
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 3);
			if (op == 0) check(rnd.insert(key) == ref.insert(key).second, "avl: random insert");
			else if (op == 1) check(rnd.erase(key) == (ref.erase(key) != 0), "avl: random erase");
			else check(rnd.contains(key) == (ref.count(key) != 0), "avl: random contains");
			if (step % 40 == 0)
			{
				std::vector<long long> got, want(ref.begin(), ref.end());
				rnd.inorder(got);
				check(rnd.size() == ref.size() && rnd.validate() && got == want,
					"avl: random check");
			}
		}
	}
}

static void test_rb()
{
	Ctree_rb rb;
	long long out = -4321;

	check(rb.empty() && rb.size() == 0 && rb.height() == 0 && rb.black_height() == 0 &&
		rb.root == nullptr && rb.validate(), "rb: empty");
	check(!rb.min(out) && out == -4321 && !rb.max(out) && !rb.kth(0, out) &&
		!rb.contains(1) && rb.rank(1) == 0, "rb: empty queries");
	long long keys[] = {50, 30, 70, 20, 40, 60, 80};
	for (int i = 0; i < 7; ++i) check(rb.insert(keys[i]), "rb: insert new");
	check(!rb.insert(30), "rb: duplicate insert false");
	check(rb.size() == 7 && rb.validate() && rb.black_height() >= 1, "rb: shape/validate");
	check(rb.contains(50) && rb.contains(20) && rb.contains(80) && !rb.contains(99), "rb: contains");
	check(rb.min(out) && out == 20 && rb.max(out) && out == 80, "rb: min/max");
	check(rb.floor(45, out) && out == 40 && rb.floor(20, out) && out == 20 &&
		!rb.floor(19, out) && out == 20, "rb: floor");
	check(rb.ceil(45, out) && out == 50 && rb.ceil(80, out) && out == 80 &&
		!rb.ceil(81, out) && out == 80, "rb: ceil");
	check(rb.predecessor(50, out) && out == 40 && rb.predecessor(60, out) && out == 50 &&
		!rb.predecessor(20, out), "rb: predecessor");
	check(rb.successor(50, out) && out == 60 && rb.successor(60, out) && out == 70 &&
		!rb.successor(80, out), "rb: successor");
	check(rb.kth(0, out) && out == 20 && rb.kth(3, out) && out == 50 && rb.kth(6, out) && out == 80 &&
		!rb.kth(7, out), "rb: kth");
	check(rb.rank(20) == 0 && rb.rank(50) == 3 && rb.rank(60) == 4 && rb.rank(81) == 7,
		"rb: rank");
	{
		std::vector<long long> in, lvl;
		rb.inorder(in);
		rb.level_order(lvl);
		check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "rb: inorder");
		check(lvl.size() == 7 && lvl[0] == 50, "rb: level order root");
	}
	check(rb.erase(20) && rb.erase(30) && rb.erase(50) && rb.erase(80), "rb: erase variants");
	check(!rb.erase(50) && !rb.erase(9999), "rb: erase absent");
	check(rb.size() == 3 && rb.validate() && rb.contains(40) && rb.contains(60) &&
		rb.contains(70) && !rb.contains(50), "rb: after erase");
	check(rb.erase(40) && rb.erase(60) && rb.erase(70) && rb.empty() && rb.root == nullptr &&
		rb.black_height() == 0 && rb.validate(), "rb: erase to empty");
	rb.insert(5);
	rb.insert(3);
	check(rb.validate() && rb.size() == 2 && rb.root != nullptr, "rb: reuse");

	//sorted insert / erase must stay logarithmic and valid
	{
		Ctree_rb deep;
		const int n = 3000;
		for (int i = 1; i <= n; ++i) check(deep.insert(i), "rb: sorted insert");
		check(deep.size() == (size_t)n && deep.validate(), "rb: sorted validate");
		check(deep.height() <= (int)(2.0 * std::log2((double)(n + 1))) + 2, "rb: height O(log n)");
		check(deep.kth(0, out) && out == 1 && deep.kth((size_t)n - 1, out) && out == n &&
			deep.rank(n) == (size_t)n - 1 && deep.rank(n + 1) == (size_t)n &&
			deep.rank(1) == 0, "rb: kth/rank sorted");
		for (int i = 2; i <= n; i += 2) check(deep.erase(i), "rb: erase evens");
		check(deep.size() == (size_t)(n / 2) && deep.validate(), "rb: erase evens validate");
		check(deep.erase(1) && deep.erase(n - 1) && deep.validate(), "rb: erase boundaries");
		deep.clear();
		check(deep.empty() && deep.root == nullptr && deep.validate(), "rb: clear");
	}
	//deep copy / assignment
	{
		Ctree_rb src;
		for (int i = 1; i <= 50; ++i) src.insert((i * 37) % 101);
		Ctree_rb copy(src);
		Ctree_rb assigned;
		assigned = src;
		std::vector<long long> a, b;
		copy.inorder(a);
		assigned.inorder(b);
		check(copy.validate() && assigned.validate() && copy.size() == src.size() &&
			a == b, "rb: copy/assignment validate");
		check(copy.root != src.root, "rb: copy nodes distinct");
		{
			long long mn = 0;
			if (copy.min(mn)) copy.erase(mn);
		}
		copy.insert(1000);
		check(src.contains(1000) == false && copy.contains(1000) == true &&
			copy.validate() && src.validate(), "rb: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == src.size(), "rb: self assignment");
	}
	//random differential against std::set
	{
		Ctree_rb rnd;
		std::set<long long> ref;
		unsigned int seed = 314159265u;
		for (int step = 0; step < 1800; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			long long key = (long long)((seed >> 8) % 400) - 200;
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 3);
			if (op == 0) check(rnd.insert(key) == ref.insert(key).second, "rb: random insert");
			else if (op == 1) check(rnd.erase(key) == (ref.erase(key) != 0), "rb: random erase");
			else check(rnd.contains(key) == (ref.count(key) != 0), "rb: random contains");
			if (step % 50 == 0)
			{
				std::vector<long long> got, want(ref.begin(), ref.end());
				rnd.inorder(got);
				bool ok = rnd.size() == ref.size() && rnd.validate() && got == want;
				ok = ok && rnd.height() <= (int)(2.0 * std::log2((double)(ref.size() + 1))) + 2;
				check(ok, "rb: random check");
			}
		}
	}
}

static void test_btree()
{
	{
		Ctree_btree clamp(-5);
		check(clamp.min_degree() == 2 && clamp.max_keys() == 3 && clamp.max_children() == 4,
			"btree: min degree clamp");
	}
	{
		Ctree_btree bt;
		long long out = -777;

		check(bt.min_degree() == 3 && bt.max_keys() == 5 && bt.max_children() == 6,
			"btree: default degree");
		check(bt.empty() && bt.size() == 0 && bt.height() == 0 && bt.root == nullptr &&
			bt.validate(), "btree: empty");
		check(!bt.min(out) && out == -777 && !bt.max(out) && !bt.kth(0, out) &&
			!bt.contains(1) && bt.rank(1) == 0, "btree: empty queries");
		long long keys[] = {50, 30, 70, 20, 40, 60, 80};
		for (int i = 0; i < 7; ++i) check(bt.insert(keys[i]), "btree: insert new");
		check(!bt.insert(30), "btree: duplicate insert false");
		check(bt.size() == 7 && bt.height() == 2 && bt.validate(), "btree: shape/validate");
		check(bt.contains(50) && bt.contains(20) && bt.contains(80) && !bt.contains(99),
			"btree: contains");
		check(bt.min(out) && out == 20 && bt.max(out) && out == 80, "btree: min/max");
		check(bt.floor(45, out) && out == 40 && bt.floor(20, out) && out == 20 &&
			!bt.floor(19, out) && out == 20, "btree: floor");
		check(bt.ceil(45, out) && out == 50 && bt.ceil(80, out) && out == 80 &&
			!bt.ceil(81, out) && out == 80, "btree: ceil");
		check(bt.predecessor(50, out) && out == 40 && bt.predecessor(60, out) && out == 50 &&
			!bt.predecessor(20, out), "btree: predecessor");
		check(bt.successor(50, out) && out == 60 && bt.successor(60, out) && out == 70 &&
			!bt.successor(80, out), "btree: successor");
		check(bt.kth(0, out) && out == 20 && bt.kth(3, out) && out == 50 && bt.kth(6, out) && out == 80 &&
			!bt.kth(7, out), "btree: kth");
		check(bt.rank(20) == 0 && bt.rank(50) == 3 && bt.rank(60) == 4 && bt.rank(81) == 7,
			"btree: rank");
		{
			std::vector<long long> in, lvl, rng;
			bt.inorder(in);
			bt.level_order(lvl);
			bt.range(30, 60, rng);
			check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "btree: inorder");
			check(lvl.size() == 7, "btree: level order count");
			check(vec_eq(rng, std::vector<long long>{30, 40, 50, 60}), "btree: range inclusive");
			bt.range(60, 30, rng);
			check(rng.empty(), "btree: range low>high clears");
			bt.range(0, 100, rng);
			check(vec_eq(rng, in), "btree: range full");
		}
		check(bt.erase(20) && bt.erase(30) && bt.erase(50) && bt.erase(80), "btree: erase variants");
		check(!bt.erase(50) && !bt.erase(9999), "btree: erase absent");
		check(bt.size() == 3 && bt.validate() && bt.contains(40) && bt.contains(60) &&
			bt.contains(70) && !bt.contains(50), "btree: after erase");
		check(bt.erase(40) && bt.erase(60) && bt.erase(70) && bt.empty() && bt.root == nullptr &&
			bt.validate(), "btree: erase to empty");
		bt.insert(5);
		bt.insert(3);
		check(bt.validate() && bt.size() == 2 && bt.root != nullptr, "btree: reuse");
	}
	//degrees 2..5: bulk insert / erase / range / kth / rank
	{
		for (int t = 2; t <= 5; ++t)
		{
			Ctree_btree bt(t);
			long long out = 0;
			const int n = 300;
			for (int i = 1; i <= n; ++i) check(bt.insert(i * 3), "btree: bulk insert");
			check(bt.size() == (size_t)n && bt.validate(), "btree: bulk validate");
			check(bt.height() <= (int)(std::log((double)(n + 1) * 0.5) / std::log((double)t)) + 2,
				"btree: height bound");
			check(bt.kth(0, out) && out == 3 && bt.kth((size_t)n - 1, out) && out == n * 3 &&
				bt.rank(3) == 0 && bt.rank(n * 3) == (size_t)n - 1 &&
				bt.rank(n * 3 + 1) == (size_t)n, "btree: kth/rank bulk");
			{
				std::vector<long long> rng;
				bt.range(30, 60, rng);
				check(rng.size() == 11 && rng.front() == 30 && rng.back() == 60 &&
					rng[10] == 60, "btree: range bulk");
			}
			for (int i = 2; i <= n; i += 2) check(bt.erase(i * 3), "btree: bulk erase evens");
			check(bt.validate() && bt.size() == (size_t)(n / 2), "btree: bulk erase validate");
			check(bt.kth(0, out) && out == 3 && bt.kth((size_t)(n / 2) - 1, out) && out == (n - 1) * 3,
				"btree: kth after erase");
			for (int i = 1; i <= n; i += 2) check(bt.erase(i * 3), "btree: bulk erase odds");
			check(bt.empty() && bt.root == nullptr && bt.validate(), "btree: bulk erased empty");
		}
	}
	//deep copy / assignment
	{
		Ctree_btree src(4);
		for (int i = 1; i <= 100; ++i) src.insert((i * 37) % 211);
		Ctree_btree copy(src);
		Ctree_btree assigned(2);
		assigned = src;
		check(copy.validate() && assigned.validate() && copy.size() == src.size() &&
			assigned.size() == src.size() && copy.min_degree() == 4 &&
			assigned.min_degree() == 4, "btree: copy/assignment validate");
		check(copy.root != src.root, "btree: copy nodes distinct");
		{
			long long mn = 0;
			if (copy.min(mn)) copy.erase(mn);
		}
		copy.insert(1000);
		check(!src.contains(1000) && copy.contains(1000) && copy.validate() && src.validate(),
			"btree: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == src.size(), "btree: self assignment");
	}
	//random differential per degree against std::set
	{
		for (int t = 2; t <= 5; ++t)
		{
			Ctree_btree rnd(t);
			std::set<long long> ref;
			unsigned int seed = 271828182u + (unsigned int)t * 17u;
			for (int step = 0; step < 1200; ++step)
			{
				seed = seed * 1103515245u + 12345u;
				long long key = (long long)((seed >> 8) % 250) - 125;
				seed = seed * 1103515245u + 12345u;
				int op = (int)((seed >> 8) % 5);
				if (op == 0 || op == 1) check(rnd.insert(key) == ref.insert(key).second, "btree: random insert");
				else if (op == 2) check(rnd.erase(key) == (ref.erase(key) != 0), "btree: random erase");
				else if (op == 3) check(rnd.contains(key) == (ref.count(key) != 0), "btree: random contains");
				else
				{
					long long out = 0;
					bool ok = rnd.size() == ref.size();
					if (!ref.empty())
					{
						ok = ok && rnd.min(out) && out == *ref.begin();
						ok = ok && rnd.max(out) && out == *ref.rbegin();
						size_t k = (size_t)((seed >> 16) % ref.size());
						std::set<long long>::const_iterator it = ref.begin();
						for (size_t i = 0; i < k; ++i) ++it;
						ok = ok && rnd.kth(k, out) && out == *it;
					}
					check(ok, "btree: random queries");
				}
				if (step % 50 == 0)
				{
					std::vector<long long> got, want(ref.begin(), ref.end());
					rnd.inorder(got);
					bool ok = rnd.size() == ref.size() && rnd.validate() && got == want;
					ok = ok && rnd.height() <= (int)(std::log((double)(ref.size() + 1) * 0.5) / std::log((double)t)) + 3;
					check(ok, "btree: random check");
				}
			}
			//drain in random order
			std::vector<long long> rem(ref.begin(), ref.end());
			for (size_t i = 0; i < rem.size(); ++i)
			{
				size_t j = (i + 7) % rem.size();
				std::swap(rem[i], rem[j]);
			}
			for (size_t i = 0; i < rem.size(); ++i) check(rnd.erase(rem[i]), "btree: drain erase");
			check(rnd.empty() && rnd.validate(), "btree: drain empty");
		}
	}
}

static void test_bplus()
{
	{
		Ctree_bplus clamp(-5);
		check(clamp.min_degree() == 2 && clamp.max_keys() == 3 && clamp.max_children() == 4,
			"bplus: min degree clamp");
	}
	{
		Ctree_bplus bp;
		long long out = -999;

		check(bp.min_degree() == 3 && bp.max_keys() == 5 && bp.max_children() == 6,
			"bplus: default degree");
		check(bp.empty() && bp.size() == 0 && bp.height() == 0 && bp.root == nullptr &&
			bp.first_leaf() == nullptr && bp.validate(), "bplus: empty");
		check(!bp.min(out) && out == -999 && !bp.max(out) && !bp.kth(0, out) &&
			!bp.contains(1) && bp.rank(1) == 0, "bplus: empty queries");
		long long keys[] = {50, 30, 70, 20, 40, 60, 80};
		for (int i = 0; i < 7; ++i) check(bp.insert(keys[i]), "bplus: insert new");
		check(!bp.insert(30), "bplus: duplicate insert false");
		check(bp.size() == 7 && bp.height() == 2 && bp.validate() &&
			bp.first_leaf() != nullptr, "bplus: shape/validate");
		check(bp.first_leaf()->keys.size() == 3 && bp.first_leaf()->keys[0] == 20 &&
			bp.first_leaf()->prev == nullptr, "bplus: first leaf");
		check(bp.root != nullptr && !bp.root->leaf && bp.root->keys.size() == 1 &&
			bp.root->keys[0] == 50, "bplus: root separator");
		check(bp.contains(50) && bp.contains(20) && bp.contains(80) && !bp.contains(99),
			"bplus: contains");
		check(bp.min(out) && out == 20 && bp.max(out) && out == 80, "bplus: min/max");
		check(bp.floor(45, out) && out == 40 && bp.floor(20, out) && out == 20 &&
			!bp.floor(19, out) && out == 20, "bplus: floor");
		check(bp.ceil(45, out) && out == 50 && bp.ceil(80, out) && out == 80 &&
			!bp.ceil(81, out) && out == 80, "bplus: ceil");
		check(bp.predecessor(50, out) && out == 40 && bp.predecessor(60, out) && out == 50 &&
			!bp.predecessor(20, out), "bplus: predecessor");
		check(bp.successor(50, out) && out == 60 && bp.successor(60, out) && out == 70 &&
			!bp.successor(80, out), "bplus: successor");
		check(bp.kth(0, out) && out == 20 && bp.kth(3, out) && out == 50 && bp.kth(6, out) && out == 80 &&
			!bp.kth(7, out), "bplus: kth");
		check(bp.rank(20) == 0 && bp.rank(50) == 3 && bp.rank(60) == 4 && bp.rank(81) == 7,
			"bplus: rank");
		{
			std::vector<long long> in, lvl, rng, walk;
			bp.inorder(in);
			bp.level_order(lvl);
			bp.range(30, 60, rng);
			check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "bplus: inorder");
			check(lvl.size() == 8 && lvl[0] == 50, "bplus: level order");
			check(vec_eq(rng, std::vector<long long>{30, 40, 50, 60}), "bplus: range inclusive");
			bp.range(60, 30, rng);
			check(rng.empty(), "bplus: range low>high clears");
			bp.range(0, 100, rng);
			check(vec_eq(rng, in), "bplus: range full");
			bp.range(70, 200, rng);
			check(vec_eq(rng, std::vector<long long>{70, 80}), "bplus: range suffix");
			for (Ctree_bplus::Node *lf = bp.first_leaf(); lf != nullptr; lf = lf->next)
			{
				for (size_t i = 0; i < lf->keys.size(); ++i) walk.push_back(lf->keys[i]);
				if (lf->next != nullptr) check(lf->next->prev == lf, "bplus: leaf prev link");
			}
			check(walk == in, "bplus: leaf linked list order");
		}
		check(bp.erase(20) && bp.erase(30) && bp.erase(50) && bp.erase(80), "bplus: erase variants");
		check(!bp.erase(50) && !bp.erase(9999), "bplus: erase absent");
		check(bp.size() == 3 && bp.validate() && bp.contains(40) && bp.contains(60) &&
			bp.contains(70) && !bp.contains(50), "bplus: after erase");
		check(bp.root != nullptr && bp.root->leaf && bp.height() == 1, "bplus: root shrunk to leaf");
		check(bp.erase(40) && bp.erase(60) && bp.erase(70) && bp.empty() &&
			bp.root == nullptr && bp.first_leaf() == nullptr && bp.validate(), "bplus: erase to empty");
		bp.insert(5);
		bp.insert(3);
		check(bp.validate() && bp.size() == 2 && bp.root != nullptr && bp.root->leaf &&
			bp.first_leaf() == bp.root, "bplus: reuse");
	}
	//degrees 2..5: bulk insert/erase/range/kth/rank/leaf links
	{
		for (int t = 2; t <= 5; ++t)
		{
			Ctree_bplus bp(t);
			long long out = 0;
			const int n = 300;
			for (int i = 1; i <= n; ++i) check(bp.insert(i * 3), "bplus: bulk insert");
			check(bp.size() == (size_t)n && bp.validate(), "bplus: bulk validate");
			check(bp.height() <= (int)(std::log((double)(n + 1) * 0.5) / std::log((double)t)) + 3,
				"bplus: height bound");
			check(bp.kth(0, out) && out == 3 && bp.kth((size_t)n - 1, out) && out == n * 3 &&
				bp.rank(3) == 0 && bp.rank(n * 3) == (size_t)n - 1 &&
				bp.rank(n * 3 + 1) == (size_t)n, "bplus: kth/rank bulk");
			{
				std::vector<long long> rng, in;
				bp.range(30, 60, rng);
				bp.inorder(in);
				check(rng.size() == 11 && rng.front() == 30 && rng.back() == 60, "bplus: range bulk");
				check(in.size() == (size_t)n, "bplus: inorder bulk");
				Ctree_bplus::Node *lf = bp.first_leaf();
				size_t total = 0;
				size_t leaf_count = 0;
				while (lf != nullptr)
				{
					check(lf->keys.size() >= (size_t)(t - 1) && lf->keys.size() <= (size_t)(2 * t - 1),
						"bplus: leaf occupancy");
					total += lf->keys.size();
					++leaf_count;
					lf = lf->next;
				}
				check(total == (size_t)n && leaf_count >= 1, "bplus: leaf chain total");
			}
			for (int i = 2; i <= n; i += 2) check(bp.erase(i * 3), "bplus: bulk erase evens");
			check(bp.validate() && bp.size() == (size_t)(n / 2), "bplus: bulk erase validate");
			check(bp.kth(0, out) && out == 3 && bp.kth((size_t)(n / 2) - 1, out) && out == (n - 1) * 3,
				"bplus: kth after erase");
			for (int i = 1; i <= n; i += 2) check(bp.erase(i * 3), "bplus: bulk erase odds");
			check(bp.empty() && bp.root == nullptr && bp.first_leaf() == nullptr && bp.validate(),
				"bplus: bulk erased empty");
		}
	}
	//deep copy / assignment / empty copy
	{
		Ctree_bplus src(4);
		for (int i = 1; i <= 100; ++i) src.insert((i * 37) % 211);
		Ctree_bplus copy(src);
		Ctree_bplus assigned(2);
		assigned = src;
		Ctree_bplus empty_src(3);
		Ctree_bplus empty_copy(empty_src);
		Ctree_bplus empty_assigned(5);
		empty_assigned = empty_src;
		check(copy.validate() && assigned.validate() && copy.size() == src.size() &&
			assigned.size() == src.size() && copy.min_degree() == 4 &&
			assigned.min_degree() == 4, "bplus: copy/assignment validate");
		check(copy.root != src.root && copy.first_leaf() != src.first_leaf(),
			"bplus: copy nodes distinct");
		check(empty_copy.validate() && empty_copy.empty() && empty_assigned.validate() &&
			empty_assigned.empty() && empty_assigned.min_degree() == 3, "bplus: empty copy");
		{
			long long mn = 0;
			if (copy.min(mn)) copy.erase(mn);
		}
		copy.insert(1000);
		check(!src.contains(1000) && copy.contains(1000) && copy.validate() && src.validate(),
			"bplus: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == src.size(), "bplus: self assignment");
	}
	//random differential per degree against std::set
	{
		for (int t = 2; t <= 5; ++t)
		{
			Ctree_bplus rnd(t);
			std::set<long long> ref;
			unsigned int seed = 161803398u + (unsigned int)t * 29u;
			for (int step = 0; step < 1200; ++step)
			{
				seed = seed * 1103515245u + 12345u;
				long long key = (long long)((seed >> 8) % 250) - 125;
				seed = seed * 1103515245u + 12345u;
				int op = (int)((seed >> 8) % 5);
				if (op == 0 || op == 1) check(rnd.insert(key) == ref.insert(key).second, "bplus: random insert");
				else if (op == 2) check(rnd.erase(key) == (ref.erase(key) != 0), "bplus: random erase");
				else if (op == 3) check(rnd.contains(key) == (ref.count(key) != 0), "bplus: random contains");
				else
				{
					long long out = 0;
					bool ok = rnd.size() == ref.size();
					if (!ref.empty())
					{
						ok = ok && rnd.min(out) && out == *ref.begin();
						ok = ok && rnd.max(out) && out == *ref.rbegin();
						size_t k = (size_t)((seed >> 16) % ref.size());
						std::set<long long>::const_iterator it = ref.begin();
						for (size_t i = 0; i < k; ++i) ++it;
						ok = ok && rnd.kth(k, out) && out == *it;
						long long low = key - 20, high = key + 20;
						std::vector<long long> got, want;
						rnd.range(low, high, got);
						for (std::set<long long>::const_iterator rit = ref.lower_bound(low);
							rit != ref.end() && *rit <= high; ++rit) want.push_back(*rit);
						ok = ok && got == want;
					}
					check(ok, "bplus: random queries");
				}
				if (step % 50 == 0)
				{
					std::vector<long long> got, want(ref.begin(), ref.end());
					rnd.inorder(got);
					bool ok = rnd.size() == ref.size() && rnd.validate() && got == want;
					ok = ok && rnd.height() <= (int)(std::log((double)(ref.size() + 1) * 0.5) / std::log((double)t)) + 3;
					check(ok, "bplus: random check");
				}
			}
			std::vector<long long> rem(ref.begin(), ref.end());
			for (size_t i = 0; i < rem.size(); ++i)
			{
				size_t j = (i + 5) % rem.size();
				std::swap(rem[i], rem[j]);
			}
			for (size_t i = 0; i < rem.size(); ++i) check(rnd.erase(rem[i]), "bplus: drain erase");
			check(rnd.empty() && rnd.root == nullptr && rnd.first_leaf() == nullptr && rnd.validate(),
				"bplus: drain empty");
		}
	}
}

static void treap_inorder(const Ctree_treap::Node *root, std::vector<long long> &out)
{
	std::vector<const Ctree_treap::Node *> stack;
	const Ctree_treap::Node *cur = root;

	out.clear();
	while (cur != nullptr || !stack.empty())
	{
		while (cur != nullptr)
		{
			stack.push_back(cur);
			cur = cur->left;
		}
		cur = stack.back();
		stack.pop_back();
		out.push_back(cur->key);
		cur = cur->right;
	}
}

static void test_treap()
{
	{
		Ctree_treap tr;
		long long out = -888;

		check(tr.empty() && tr.size() == 0 && tr.height() == 0 && tr.root == nullptr &&
			tr.validate(), "treap: empty");
		check(!tr.min(out) && out == -888 && !tr.max(out) && !tr.kth(0, out) &&
			!tr.contains(1) && tr.rank(1) == 0, "treap: empty queries");
		long long keys[] = {50, 30, 70, 20, 40, 60, 80};
		for (int i = 0; i < 7; ++i) check(tr.insert(keys[i]), "treap: insert new");
		check(!tr.insert(30), "treap: duplicate insert false");
		check(tr.size() == 7 && tr.height() >= 3 && tr.height() <= 7 && tr.validate(),
			"treap: shape/validate");
		check(tr.contains(50) && tr.contains(20) && tr.contains(80) && !tr.contains(99),
			"treap: contains");
		check(tr.min(out) && out == 20 && tr.max(out) && out == 80, "treap: min/max");
		check(tr.floor(45, out) && out == 40 && tr.floor(20, out) && out == 20 &&
			!tr.floor(19, out) && out == 20, "treap: floor");
		check(tr.ceil(45, out) && out == 50 && tr.ceil(80, out) && out == 80 &&
			!tr.ceil(81, out) && out == 80, "treap: ceil");
		check(tr.predecessor(50, out) && out == 40 && tr.predecessor(60, out) && out == 50 &&
			!tr.predecessor(20, out), "treap: predecessor");
		check(tr.successor(50, out) && out == 60 && tr.successor(60, out) && out == 70 &&
			!tr.successor(80, out), "treap: successor");
		check(tr.kth(0, out) && out == 20 && tr.kth(3, out) && out == 50 && tr.kth(6, out) && out == 80 &&
			!tr.kth(7, out), "treap: kth");
		check(tr.rank(20) == 0 && tr.rank(50) == 3 && tr.rank(60) == 4 && tr.rank(81) == 7,
			"treap: rank");
		{
			std::vector<long long> in, lvl;
			tr.inorder(in);
			tr.level_order(lvl);
			check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "treap: inorder");
			check(lvl.size() == 7 && lvl[0] == tr.root->key, "treap: level order root");
		}
		check(tr.erase(20) && tr.erase(30) && tr.erase(50) && tr.erase(80), "treap: erase variants");
		check(!tr.erase(50) && !tr.erase(9999), "treap: erase absent");
		check(tr.size() == 3 && tr.validate() && tr.contains(40) && tr.contains(60) &&
			tr.contains(70) && !tr.contains(50), "treap: after erase");
		check(tr.erase(40) && tr.erase(60) && tr.erase(70) && tr.empty() && tr.root == nullptr &&
			tr.validate(), "treap: erase to empty");
		tr.insert(5);
		tr.insert(3);
		check(tr.validate() && tr.size() == 2 && tr.root != nullptr, "treap: reuse");
	}
	//low-level split / merge invariants
	{
		Ctree_treap tr;
		for (int i = 1; i <= 20; ++i) tr.insert(i);
		check(tr.validate() && tr.size() == 20, "treap: split prep");
		{
			Ctree_treap::Node *left = nullptr;
			Ctree_treap::Node *right = nullptr;
			std::vector<long long> in;
			Ctree_treap::split(tr.root, 10, left, right);
			tr.root = left;
			check(tr.validate() && tr.size() == 9, "treap: split left validate");
			treap_inorder(left, in);
			check(vec_eq(in, std::vector<long long>{1, 2, 3, 4, 5, 6, 7, 8, 9}), "treap: split left keys");
			tr.root = right;
			check(tr.validate() && tr.size() == 11, "treap: split right validate");
			treap_inorder(right, in);
			check(vec_eq(in, std::vector<long long>{10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20}),
				"treap: split right keys");
			tr.root = Ctree_treap::merge(left, right);
			check(tr.validate() && tr.size() == 20, "treap: merge back validate");
			treap_inorder(tr.root, in);
			check(in.size() == 20 && in.front() == 1 && in.back() == 20, "treap: merge back keys");
		}
		//split below min / above max, merge with null
		{
			Ctree_treap::Node *left = nullptr;
			Ctree_treap::Node *right = nullptr;
			Ctree_treap::split(tr.root, 1, left, right);
			check(left == nullptr && right != nullptr, "treap: split below min");
			tr.root = Ctree_treap::merge(left, right);
			check(tr.validate() && tr.size() == 20, "treap: merge empty left");
			left = nullptr;
			right = nullptr;
			Ctree_treap::split(tr.root, 21, left, right);
			check(right == nullptr && left != nullptr, "treap: split above max");
			tr.root = Ctree_treap::merge(left, right);
			check(tr.validate() && tr.size() == 20, "treap: merge empty right");
			tr.root = Ctree_treap::merge(tr.root, nullptr);
			check(tr.validate() && tr.size() == 20, "treap: merge null right direct");
		}
		//repeated split/merge at various keys
		for (int cut = 2; cut <= 19; cut += 3)
		{
			Ctree_treap::Node *left = nullptr;
			Ctree_treap::Node *right = nullptr;
			Ctree_treap::split(tr.root, cut, left, right);
			tr.root = Ctree_treap::merge(left, right);
			check(tr.validate() && tr.size() == 20, "treap: repeated split/merge");
		}
	}
	//deep copy / assignment
	{
		Ctree_treap src(12345ULL);
		for (int i = 1; i <= 100; ++i) src.insert((i * 37) % 211);
		Ctree_treap copy(src);
		Ctree_treap assigned(999ULL);
		assigned = src;
		std::vector<long long> a, b, c;
		src.inorder(a);
		copy.inorder(b);
		assigned.inorder(c);
		check(copy.validate() && assigned.validate() && a == b && a == c &&
			copy.size() == src.size(), "treap: copy/assignment validate");
		check(copy.root != src.root && copy.root->priority == src.root->priority,
			"treap: copy nodes distinct, priorities preserved");
		{
			long long mn = 0;
			if (copy.min(mn)) copy.erase(mn);
		}
		copy.insert(1000);
		check(!src.contains(1000) && copy.contains(1000) && copy.validate() && src.validate(),
			"treap: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == src.size(), "treap: self assignment");
		Ctree_treap empty_src;
		Ctree_treap empty_copy(empty_src);
		check(empty_copy.empty() && empty_copy.validate(), "treap: empty copy");
	}
	//sorted insert height and reseed
	{
		Ctree_treap deep(777ULL);
		const int n = 5000;
		for (int i = 1; i <= n; ++i) check(deep.insert(i), "treap: sorted insert");
		check(deep.size() == (size_t)n && deep.validate(), "treap: sorted validate");
		check(deep.height() < 80, "treap: sorted height expected O(log n)");
		long long out = 0;
		check(deep.kth(0, out) && out == 1 && deep.kth((size_t)n - 1, out) && out == n &&
			deep.rank(n) == (size_t)n - 1 && deep.rank(1) == 0, "treap: sorted kth/rank");
		deep.reseed(424242ULL);
		check(deep.validate() && deep.size() == (size_t)n, "treap: reseed keeps tree");
		check(deep.insert(n + 1) && deep.validate(), "treap: insert after reseed");
		for (int i = 2; i <= n; i += 2) check(deep.erase(i), "treap: erase evens");
		check(deep.validate() && deep.size() == (size_t)(n / 2 + 1), "treap: erase evens validate");
		for (int i = 1; i <= n + 1; i += 2) check(deep.erase(i), "treap: erase odds");
		check(deep.empty() && deep.root == nullptr && deep.validate(), "treap: drain empty");
	}
	//random differential for several seeds
	{
		unsigned long long seeds[] = {1ULL, 0x123456789ABCDEFULL, 0xDEADBEEFCAFEBABEULL};
		for (int si = 0; si < 3; ++si)
		{
			Ctree_treap rnd(seeds[si]);
			std::set<long long> ref;
			unsigned int seed = 1000003u + (unsigned int)si * 7919u;
			for (int step = 0; step < 1500; ++step)
			{
				seed = seed * 1103515245u + 12345u;
				long long key = (long long)((seed >> 8) % 400) - 200;
				seed = seed * 1103515245u + 12345u;
				int op = (int)((seed >> 8) % 3);
				if (op == 0) check(rnd.insert(key) == ref.insert(key).second, "treap: random insert");
				else if (op == 1) check(rnd.erase(key) == (ref.erase(key) != 0), "treap: random erase");
				else check(rnd.contains(key) == (ref.count(key) != 0), "treap: random contains");
				if (step % 60 == 0)
				{
					std::vector<long long> got, want(ref.begin(), ref.end());
					rnd.inorder(got);
					bool ok = rnd.size() == ref.size() && rnd.validate() && got == want;
					ok = ok && rnd.height() <= (int)(8.0 * std::log2((double)(ref.size() + 1))) + 16;
					check(ok, "treap: random check");
				}
			}
			//query differential at the end
			if (!ref.empty())
			{
				long long out = 0;
				std::set<long long>::const_iterator it = ref.begin();
				size_t k = ref.size() / 2;
				for (size_t i = 0; i < k; ++i) ++it;
				check(rnd.kth(k, out) && out == *it, "treap: random kth");
				check(rnd.rank(*it) == k, "treap: random rank");
				check(rnd.min(out) && out == *ref.begin() && rnd.max(out) && out == *ref.rbegin(),
					"treap: random min/max");
			}
			std::vector<long long> rem(ref.begin(), ref.end());
			for (size_t i = 0; i < rem.size(); ++i)
			{
				size_t j = (i + 11) % rem.size();
				std::swap(rem[i], rem[j]);
			}
			for (size_t i = 0; i < rem.size(); ++i) check(rnd.erase(rem[i]), "treap: drain erase");
			check(rnd.empty() && rnd.validate(), "treap: drain empty");
		}
	}
}

static void test_splay()
{
	{
		Ctree_splay sp;
		long long out = -555;

		check(sp.empty() && sp.size() == 0 && sp.height() == 0 && sp.root == nullptr &&
			sp.validate(), "splay: empty");
		check(!sp.contains(1) && !sp.min(out) && out == -555 && !sp.max(out) &&
			!sp.kth(0, out) && sp.rank(1) == 0, "splay: empty queries");
		long long keys[] = {50, 30, 70, 20, 40, 60, 80};
		for (int i = 0; i < 7; ++i) check(sp.insert(keys[i]), "splay: insert new");
		check(sp.root != nullptr && sp.root->key == 80, "splay: last insert splayed to root");
		check(!sp.insert(30), "splay: duplicate insert false");
		check(sp.root != nullptr && sp.root->key == 30, "splay: duplicate splayed");
		check(sp.size() == 7 && sp.validate(), "splay: shape/validate");
		check(sp.contains(50) && sp.root->key == 50, "splay: contains splays");
		check(!sp.contains(99) && sp.validate(), "splay: missing contains keeps valid");
		check(sp.contains(20) && sp.root->key == 20, "splay: contains 20");
		check(sp.contains(80) && sp.root->key == 80, "splay: contains 80");
		check(sp.min(out) && out == 20 && sp.root->key == 20, "splay: min splayed");
		check(sp.max(out) && out == 80 && sp.root->key == 80, "splay: max splayed");
		check(sp.floor(45, out) && out == 40 && sp.root->key == 40, "splay: floor splayed");
		check(sp.ceil(45, out) && out == 50 && sp.root->key == 50, "splay: ceil splayed");
		check(sp.predecessor(50, out) && out == 40 && sp.root->key == 40, "splay: predecessor splayed");
		check(sp.successor(50, out) && out == 60 && sp.root->key == 60, "splay: successor splayed");
		check(sp.floor(20, out) && out == 20 && sp.ceil(80, out) && out == 80, "splay: inclusive floor/ceil");
		out = -444;
		check(!sp.floor(19, out) && out == -444 && !sp.ceil(81, out) && out == -444 &&
			!sp.predecessor(20, out) && !sp.successor(80, out), "splay: query failures keep out");
		check(sp.kth(0, out) && out == 20 && sp.root->key == 20, "splay: kth 0 splayed");
		check(sp.kth(3, out) && out == 50 && sp.root->key == 50, "splay: kth 3 splayed");
		check(sp.kth(6, out) && out == 80 && sp.root->key == 80, "splay: kth 6 splayed");
		check(!sp.kth(7, out) && out == 80, "splay: kth out of range keeps out");
		check(sp.rank(20) == 0 && sp.rank(50) == 3 && sp.rank(60) == 4 && sp.rank(81) == 7 &&
			sp.rank(19) == 0, "splay: rank");
		check(sp.validate(), "splay: validate after queries");
		{
			std::vector<long long> in, lvl;
			sp.inorder(in);
			sp.level_order(lvl);
			check(vec_eq(in, std::vector<long long>{20, 30, 40, 50, 60, 70, 80}), "splay: inorder");
			check(lvl.size() == 7 && lvl[0] == sp.root->key, "splay: level order root");
		}
		check(sp.erase(20) && sp.validate(), "splay: erase 20");
		check(sp.erase(30) && sp.erase(50) && sp.erase(80) && sp.validate(), "splay: erase variants");
		check(!sp.erase(50) && !sp.erase(9999) && sp.validate(), "splay: erase absent");
		check(sp.size() == 3 && sp.contains(40) && sp.contains(60) && sp.contains(70) &&
			!sp.contains(50), "splay: after erase");
		check(sp.erase(40) && sp.erase(60) && sp.erase(70) && sp.empty() && sp.root == nullptr &&
			sp.validate(), "splay: erase to empty");
		sp.insert(5);
		sp.insert(3);
		check(sp.validate() && sp.size() == 2 && sp.root != nullptr && sp.root->key == 3,
			"splay: reuse");
	}
	//sorted inserts + sequential access + deletes
	{
		Ctree_splay sp;
		const int n = 3000;
		for (int i = 1; i <= n; ++i) check(sp.insert(i), "splay: sorted insert");
		check(sp.size() == (size_t)n && sp.root->key == n && sp.validate(), "splay: sorted validate");
		for (int i = 1; i <= n; ++i)
		{
			check(sp.contains(i), "splay: sequential contains");
			if (i % 500 == 0) check(sp.validate(), "splay: sequential validate");
		}
		check(sp.size() == (size_t)n && sp.validate(), "splay: after sequential access");
		long long out = 0;
		check(sp.kth(0, out) && out == 1 && sp.kth((size_t)n - 1, out) && out == n &&
			sp.rank(n) == (size_t)n - 1 && sp.rank(1) == 0, "splay: sorted kth/rank");
		for (int i = 2; i <= n; i += 2) check(sp.erase(i), "splay: erase evens");
		check(sp.validate() && sp.size() == (size_t)(n / 2), "splay: erase evens validate");
		for (int i = 1; i <= n; i += 2) check(sp.erase(i), "splay: erase odds");
		check(sp.empty() && sp.root == nullptr && sp.validate(), "splay: drain empty");
	}
	//deep copy / assignment
	{
		Ctree_splay src;
		for (int i = 1; i <= 100; ++i) src.insert((i * 37) % 211);
		Ctree_splay copy(src);
		Ctree_splay assigned;
		assigned = src;
		std::vector<long long> a, b, c;
		src.inorder(a);
		copy.inorder(b);
		assigned.inorder(c);
		check(copy.validate() && assigned.validate() && a == b && a == c &&
			copy.size() == src.size() && copy.root != src.root, "splay: copy/assignment validate");
		{
			long long mn = 0;
			if (copy.min(mn)) copy.erase(mn);
		}
		copy.insert(1000);
		check(!src.contains(1000) && copy.contains(1000) && copy.validate() && src.validate(),
			"splay: copy independent");
		assigned = assigned;
		check(assigned.validate() && assigned.size() == src.size(), "splay: self assignment");
		Ctree_splay empty_src;
		Ctree_splay empty_copy(empty_src);
		check(empty_copy.empty() && empty_copy.validate(), "splay: empty copy");
	}
	//random differential for several seeds
	{
		unsigned long long seeds[] = {1ULL, 42ULL, 0xCAFEBABEULL};
		for (int si = 0; si < 3; ++si)
		{
			(void)seeds[si];
			Ctree_splay rnd;
			std::set<long long> ref;
			unsigned int seed = 777001u + (unsigned int)si * 104729u;
			for (int step = 0; step < 1500; ++step)
			{
				seed = seed * 1103515245u + 12345u;
				long long key = (long long)((seed >> 8) % 400) - 200;
				seed = seed * 1103515245u + 12345u;
				int op = (int)((seed >> 8) % 6);
				if (op == 0) check(rnd.insert(key) == ref.insert(key).second, "splay: random insert");
				else if (op == 1) check(rnd.erase(key) == (ref.erase(key) != 0), "splay: random erase");
				else if (op == 2) check(rnd.contains(key) == (ref.count(key) != 0), "splay: random contains");
				else if (op == 3)
				{
					long long out = 0;
					bool ok = rnd.size() == ref.size();
					if (!ref.empty())
					{
						ok = ok && rnd.min(out) && out == *ref.begin();
						ok = ok && rnd.max(out) && out == *ref.rbegin();
						size_t k = (size_t)((seed >> 16) % ref.size());
						std::set<long long>::const_iterator it = ref.begin();
						for (size_t i = 0; i < k; ++i) ++it;
						ok = ok && rnd.kth(k, out) && out == *it;
					}
					check(ok, "splay: random order stats");
				}
				else if (op == 4)
				{
					long long out = 0;
					bool ok = rnd.size() == ref.size();
					std::set<long long>::const_iterator lb = ref.lower_bound(key);
					if (lb != ref.end()) ok = ok && rnd.ceil(key, out) && out == *lb;
					else ok = ok && !rnd.ceil(key, out);
					check(ok, "splay: random ceil");
				}
				else
				{
					bool ok = rnd.size() == ref.size();
					if (!ref.empty())
					{
						std::set<long long>::const_iterator lb = ref.lower_bound(key);
						size_t want = (size_t)std::distance(ref.begin(), lb);
						ok = ok && rnd.rank(key) == want;
					}
					check(ok, "splay: random rank");
				}
				if (step % 50 == 0)
				{
					std::vector<long long> got, want(ref.begin(), ref.end());
					rnd.inorder(got);
					bool ok = rnd.size() == ref.size() && rnd.validate() && got == want;
					ok = ok && rnd.height() <= (int)(16.0 * std::log2((double)(ref.size() + 1))) + 40;
					check(ok, "splay: random check");
				}
				if (step % 400 == 399) check(rnd.validate(), "splay: periodic validate");
			}
			std::vector<long long> rem(ref.begin(), ref.end());
			for (size_t i = 0; i < rem.size(); ++i)
			{
				size_t j = (i + 13) % rem.size();
				std::swap(rem[i], rem[j]);
			}
			for (size_t i = 0; i < rem.size(); ++i) check(rnd.erase(rem[i]), "splay: drain erase");
			check(rnd.empty() && rnd.validate(), "splay: drain empty");
		}
	}
}

static void test_lca()
{
	Ctree_lca empty;
	check(empty.empty() && empty.size() == 0 && empty.root() == nullptr && empty.max_depth() == -1,
		"lca: empty index");
	check(empty.lca(nullptr, nullptr) == nullptr && empty.distance(nullptr, nullptr) == -1 &&
		empty.kth_ancestor(nullptr, 0) == nullptr && empty.node_at_depth(nullptr, 0) == nullptr &&
		empty.path_kth(nullptr, nullptr, 0) == nullptr && !empty.on_path(nullptr, nullptr, nullptr) &&
		empty.depth(nullptr) == -1 && !empty.contains(nullptr), "lca: empty queries");
	check(empty.build(nullptr) && empty.empty(), "lca: build nullptr empty ok");

	Ctree tree;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(tree, r, a, b, c, d, e, f, g);
	{
		Ctree_lca idx(r);
		check(!idx.empty() && idx.size() == 8 && idx.root() == r && idx.max_depth() == 3 &&
			idx.contains(r) && idx.contains(g) && !idx.contains(nullptr), "lca: build/size/root");
		check(idx.depth(r) == 0 && idx.depth(a) == 1 && idx.depth(g) == 3 && idx.depth(nullptr) == -1,
			"lca: depth");
		check(idx.lca(d, f) == r && idx.lca(e, g) == e && idx.lca(a, b) == r &&
			idx.lca(g, g) == g && idx.lca(nullptr, g) == nullptr, "lca: basic LCA");
		check(idx.distance(d, f) == 4 && idx.distance(e, g) == 1 && idx.distance(g, g) == 0 &&
			idx.distance(nullptr, g) == -1, "lca: distance");
		check(idx.kth_ancestor(g, 0) == g && idx.kth_ancestor(g, 1) == e &&
			idx.kth_ancestor(g, 2) == a && idx.kth_ancestor(g, 3) == r &&
			idx.kth_ancestor(g, 4) == nullptr && idx.kth_ancestor(r, 0) == r &&
			idx.kth_ancestor(r, 1) == nullptr && idx.kth_ancestor(nullptr, 0) == nullptr,
			"lca: kth_ancestor");
		check(idx.node_at_depth(g, 0) == r && idx.node_at_depth(g, 1) == a &&
			idx.node_at_depth(g, 2) == e && idx.node_at_depth(g, 3) == g &&
			idx.node_at_depth(g, 4) == nullptr && idx.node_at_depth(g, -1) == nullptr &&
			idx.node_at_depth(e, 3) == nullptr, "lca: node_at_depth");
		{
			std::vector<tree_node *> path;
			check(idx.path(d, g, path) && path.size() == 4 && path[0] == d && path[1] == a &&
				path[2] == e && path[3] == g, "lca: path d->g");
			check(idx.path(g, d, path) && path.size() == 4 && path[0] == g && path[3] == d,
				"lca: path g->d");
			check(idx.path_kth(d, g, 0) == d && idx.path_kth(d, g, 1) == a &&
				idx.path_kth(d, g, 2) == e && idx.path_kth(d, g, 3) == g &&
				idx.path_kth(d, g, 4) == nullptr, "lca: path_kth d->g");
			check(idx.path_kth(g, d, 0) == g && idx.path_kth(g, d, 1) == e &&
				idx.path_kth(g, d, 2) == a && idx.path_kth(g, d, 3) == d, "lca: path_kth g->d");
			check(idx.path_kth(e, e, 0) == e && idx.path_kth(e, e, 1) == nullptr &&
				idx.path_kth(nullptr, e, 0) == nullptr, "lca: path_kth edge");
			path.push_back(nullptr);
			check(idx.path(e, e, path) && path.size() == 1 && path[0] == e, "lca: path same node clears");
			check(idx.on_path(a, d, g) && idx.on_path(d, d, g) && idx.on_path(g, d, g) &&
				idx.on_path(r, d, f) && !idx.on_path(b, d, g) && !idx.on_path(c, e, g) &&
				!idx.on_path(nullptr, d, g), "lca: on_path");
		}
		check(idx.contains(f) && idx.depth(f) == 2, "lca: query other node");
		//compare all pairs with Ctree_algo
		std::vector<tree_node *> all = tree.preorder();
		bool all_ok = true;
		for (size_t i = 0; i < all.size(); ++i)
		{
			for (size_t j = 0; j < all.size(); ++j)
			{
				tree_node *want = Ctree_algo::lca(all[i], all[j]);
				tree_node *got = idx.lca(all[i], all[j]);
				int wd = Ctree_algo::distance(all[i], all[j]);
				int gd = idx.distance(all[i], all[j]);
				std::vector<tree_node *> wp;
				Ctree_algo::path_between(all[i], all[j], wp);
				if (got != want || gd != wd) all_ok = false;
				if ((int)wp.size() != gd + 1) all_ok = false;
				for (size_t k = 0; k < wp.size(); ++k)
				{
					if (idx.path_kth(all[i], all[j], k) != wp[k]) all_ok = false;
				}
			}
		}
		check(all_ok, "lca: all pairs vs Ctree_algo");
		//copy / assignment
		Ctree_lca copy(idx);
		Ctree_lca assigned;
		assigned = idx;
		check(copy.size() == idx.size() && copy.lca(d, f) == r && copy.distance(d, f) == 4 &&
			assigned.lca(e, g) == e && assigned.kth_ancestor(g, 2) == a,
			"lca: copy/assignment");
		assigned = assigned;
		check(assigned.size() == idx.size() && assigned.lca(d, g) == a, "lca: self assignment");
		idx.clear();
		check(idx.empty() && idx.root() == nullptr && idx.max_depth() == -1 &&
			idx.lca(d, f) == nullptr && idx.depth(g) == -1, "lca: clear");
	}
	//unknown / cross-tree nodes
	{
		Ctree other;
		tree_node *o1 = other.new_root(100, "o1");
		tree_node *o2 = other.new_child(o1, 101, "o2");
		Ctree_lca idx(r);
		check(!idx.contains(o1) && idx.depth(o1) == -1 && idx.lca(o1, g) == nullptr &&
			idx.distance(o1, g) == -1 && idx.kth_ancestor(o1, 0) == nullptr &&
			idx.node_at_depth(o1, 0) == nullptr && idx.path_kth(o1, g, 0) == nullptr &&
			!idx.on_path(o1, r, g), "lca: unknown node rejected");
		std::vector<tree_node *> p;
		check(!idx.path(o1, o2, p) && p.empty(), "lca: cross-tree path false");
		tree_node stack_node(9, "stack");
		check(!idx.contains(&stack_node) && idx.lca(&stack_node, &stack_node) == nullptr,
			"lca: stack node unknown");
	}
	//single node and deep chain
	{
		Ctree one;
		tree_node *only = one.new_root(7, "only");
		Ctree_lca idx(only);
		check(idx.size() == 1 && idx.max_depth() == 0 && idx.depth(only) == 0 &&
			idx.lca(only, only) == only && idx.distance(only, only) == 0 &&
			idx.kth_ancestor(only, 0) == only && idx.kth_ancestor(only, 1) == nullptr &&
			idx.node_at_depth(only, 0) == only && idx.node_at_depth(only, 1) == nullptr &&
			idx.path_kth(only, only, 0) == only && idx.path_kth(only, only, 1) == nullptr &&
			idx.on_path(only, only, only), "lca: single node");
	}
	{
		Ctree chain;
		const int n = 5000;
		tree_node *root = chain.new_root(0, "c0");
		tree_node *p = root;
		for (int i = 1; i < n; ++i) p = chain.new_child(p, i, "c");
		Ctree_lca idx(root);
		check(idx.size() == (size_t)n && idx.max_depth() == n - 1 && idx.depth(p) == n - 1,
			"lca: deep chain build");
		check(idx.lca(root, p) == root && idx.distance(root, p) == n - 1 &&
			idx.lca(p, p) == p, "lca: deep chain LCA");
		check(idx.kth_ancestor(p, 0) == p && idx.kth_ancestor(p, 1) == p->parent &&
			idx.kth_ancestor(p, (size_t)(n - 1)) == root &&
			idx.kth_ancestor(p, (size_t)n) == nullptr, "lca: deep kth ancestor");
		check(idx.node_at_depth(p, 0) == root && idx.node_at_depth(p, n / 2) != nullptr &&
			idx.node_at_depth(p, n / 2)->value == n / 2, "lca: deep node_at_depth");
		check(idx.path_kth(root, p, 0) == root && idx.path_kth(root, p, (size_t)(n - 1)) == p &&
			idx.path_kth(root, p, 2500)->value == 2500, "lca: deep path_kth");
		std::vector<tree_node *> path;
		check(idx.path(root, p, path) && path.size() == (size_t)n && path.front() == root &&
			path.back() == p, "lca: deep path");
		check(idx.on_path(path[1234], root, p) && !idx.on_path(p, root, path[100]),
			"lca: deep on_path");
	}
	//random tree differential against Ctree_algo
	{
		Ctree rnd;
		const int n = 300;
		std::vector<tree_node *> nodes;
		nodes.push_back(rnd.new_root(0, "r0"));
		unsigned int seed = 20261227u;
		for (int i = 1; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			int par = (int)((seed >> 8) % (unsigned int)i);
			nodes.push_back(rnd.new_child(nodes[(size_t)par], i, "rn"));
		}
		Ctree_lca idx(rnd.root());
		check(idx.size() == (size_t)n, "lca: random build");
		bool ok = true;
		for (int step = 0; step < 500; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int ia = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int ib = (int)((seed >> 8) % (unsigned int)n);
			tree_node *x = nodes[(size_t)ia];
			tree_node *y = nodes[(size_t)ib];
			if (idx.lca(x, y) != Ctree_algo::lca(x, y)) ok = false;
			if (idx.distance(x, y) != Ctree_algo::distance(x, y)) ok = false;
			std::vector<tree_node *> wp;
			Ctree_algo::path_between(x, y, wp);
			if (idx.path_kth(x, y, 0) != wp.front() ||
				idx.path_kth(x, y, wp.size() - 1) != wp.back()) ok = false;
			size_t mid = wp.size() / 2;
			if (idx.path_kth(x, y, mid) != wp[mid]) ok = false;
			for (size_t k = 0; k < wp.size(); ++k)
			{
				if (!idx.on_path(wp[k], x, y)) ok = false;
			}
			//kth ancestor vs Ctree_algo::ancestors
			std::vector<tree_node *> anc;
			Ctree_algo::ancestors(x, anc);
			if (idx.kth_ancestor(x, 0) != x) ok = false;
			for (size_t k = 0; k < anc.size(); ++k)
			{
				if (idx.kth_ancestor(x, k + 1) != anc[k]) ok = false;
			}
			if (idx.kth_ancestor(x, anc.size() + 1) != nullptr) ok = false;
			std::vector<tree_node *> right;
			Ctree_algo::path_between(x, y, right);
			for (size_t k = 0; k < right.size(); ++k)
			{
				tree_node *got = idx.path_kth(x, y, k);
				if (got != right[k]) ok = false;
				if (got != nullptr && !idx.on_path(got, x, y)) ok = false;
			}
		}
		check(ok, "lca: random differential vs Ctree_algo");
	}
	//build rejects cycle / shared / null child, then recovers
	{
		Ctree_lca bad;
		tree_node x(1, "x");
		tree_node y(2, "y");
		tree_node z(3, "z");
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		check(!bad.build(&x) && bad.empty() && bad.root() == nullptr && bad.max_depth() == -1,
			"lca: cycle build rejected");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&z);//shared z
		check(!bad.build(&x) && bad.empty(), "lca: shared build rejected");
		y.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!bad.build(&x) && bad.empty(), "lca: null child build rejected");
		x.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		check(bad.build(&x) && bad.size() == 2 && bad.depth(&y) == 1 && bad.lca(&x, &y) == &x,
			"lca: rebuild valid after failures");
	}
}

static void test_hld()
{
	{
		Ctree_hld empty;
		long long out = -333;
		check(empty.empty() && empty.size() == 0 && empty.root() == nullptr && empty.max_depth() == -1,
			"hld: empty index");
		check(empty.depth(nullptr) == -1 && empty.subtree_size(nullptr) == 0 &&
			empty.lca(nullptr, nullptr) == nullptr && empty.distance(nullptr, nullptr) == -1 &&
			empty.kth_ancestor(nullptr, 0) == nullptr && empty.kth_on_path(nullptr, nullptr, 0) == nullptr &&
			!empty.on_path(nullptr, nullptr, nullptr), "hld: empty node queries");
		check(!empty.path_sum(nullptr, nullptr, out) && out == -333 &&
			!empty.path_min(nullptr, nullptr, out) && !empty.path_max(nullptr, nullptr, out) &&
			!empty.point_set(nullptr, 1) && !empty.point_add(nullptr, 1) &&
			!empty.value_at(nullptr, out) && !empty.subtree_sum(nullptr, out) &&
			!empty.subtree_min(nullptr, out) && !empty.subtree_max(nullptr, out) &&
			!empty.subtree_add(nullptr, 1), "hld: empty aggregate queries");
		check(empty.build(nullptr) && empty.empty(), "hld: build nullptr ok");
	}
	Ctree tree;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(tree, r, a, b, c, d, e, f, g);
	{
		Ctree_hld hld(r);
		long long out = 0;
		check(!hld.empty() && hld.size() == 8 && hld.root() == r && hld.max_depth() == 3,
			"hld: build/size/root");
		check(hld.depth(r) == 0 && hld.depth(a) == 1 && hld.depth(g) == 3 && hld.depth(nullptr) == -1,
			"hld: depth");
		check(hld.subtree_size(r) == 8 && hld.subtree_size(a) == 4 && hld.subtree_size(b) == 1 &&
			hld.subtree_size(c) == 2 && hld.subtree_size(g) == 1 && hld.subtree_size(nullptr) == 0,
			"hld: subtree_size");
		check(hld.lca(d, f) == r && hld.lca(e, g) == e && hld.lca(g, g) == g &&
			hld.distance(d, f) == 4 && hld.distance(e, g) == 1, "hld: lca/distance");
		check(hld.kth_ancestor(g, 0) == g && hld.kth_ancestor(g, 1) == e &&
			hld.kth_ancestor(g, 2) == a && hld.kth_ancestor(g, 3) == r &&
			hld.kth_ancestor(g, 4) == nullptr && hld.kth_ancestor(r, 1) == nullptr,
			"hld: kth_ancestor");
		check(hld.kth_on_path(d, g, 0) == d && hld.kth_on_path(d, g, 1) == a &&
			hld.kth_on_path(d, g, 2) == e && hld.kth_on_path(d, g, 3) == g &&
			hld.kth_on_path(d, g, 4) == nullptr && hld.kth_on_path(g, d, 0) == g &&
			hld.kth_on_path(g, d, 3) == d, "hld: kth_on_path");
		{
			std::vector<tree_node *> path;
			path.push_back(nullptr);
			check(hld.path_nodes(d, g, path) && path.size() == 4 && path[0] == d &&
				path[1] == a && path[2] == e && path[3] == g, "hld: path_nodes d->g");
			check(hld.path_nodes(g, d, path) && path.size() == 4 && path[0] == g && path[3] == d,
				"hld: path_nodes g->d");
			check(hld.path_nodes(e, e, path) && path.size() == 1 && path[0] == e, "hld: path_nodes same");
			check(!hld.path_nodes(nullptr, g, path) && path.empty(), "hld: path_nodes unknown clears");
		}
		check(hld.on_path(a, d, g) && hld.on_path(d, d, g) && hld.on_path(g, d, g) &&
			hld.on_path(r, d, f) && !hld.on_path(b, d, g) && !hld.on_path(c, e, g),
			"hld: on_path");
		//initial values: 1..8
		check(hld.path_sum(d, g, out) && out == 21 && hld.path_min(d, g, out) && out == 2 &&
			hld.path_max(d, g, out) && out == 8, "hld: path d->g aggregates");
		check(hld.path_sum(b, f, out) && out == 15 && hld.path_min(b, f, out) && out == 1 &&
			hld.path_max(b, f, out) && out == 7, "hld: path b->f aggregates");
		check(hld.path_sum(a, a, out) && out == 2 && hld.path_min(e, e, out) && out == 6 &&
			hld.path_max(e, e, out) && out == 6, "hld: single-node path");
		check(hld.subtree_sum(a, out) && out == 21 && hld.subtree_min(a, out) && out == 2 &&
			hld.subtree_max(a, out) && out == 8, "hld: subtree a aggregates");
		check(hld.subtree_sum(c, out) && out == 11 && hld.subtree_min(c, out) && out == 4 &&
			hld.subtree_max(c, out) && out == 7, "hld: subtree c aggregates");
		check(hld.value_at(f, out) && out == 7 && hld.value_at(nullptr, out) == false,
			"hld: value_at");
		check(hld.point_set(a, 20) && hld.value_at(a, out) && out == 20, "hld: point_set");
		check(hld.path_sum(d, g, out) && out == 39 && hld.path_min(d, g, out) && out == 5,
			"hld: path after point_set");
		check(hld.point_add(e, -10) && hld.value_at(e, out) && out == -4, "hld: point_add");
		check(hld.path_sum(d, g, out) && out == 29 && hld.path_min(d, g, out) && out == -4 &&
			hld.path_max(d, g, out) && out == 20, "hld: path after point_add");
		check(hld.path_add(d, g, 5) && hld.path_sum(d, g, out) && out == 49 &&
			hld.path_min(d, g, out) && out == 1 && hld.path_max(d, g, out) && out == 25,
			"hld: path_add");
		check(hld.value_at(r, out) && out == 1 && hld.value_at(a, out) && out == 25,
			"hld: path_add only touches path nodes");
		check(hld.subtree_add(a, 2) && hld.subtree_sum(a, out) && out == 57 &&
			hld.subtree_min(a, out) && out == 3 && hld.subtree_max(a, out) && out == 27,
			"hld: subtree_add");
		check(hld.path_sum(b, f, out) && out == 15, "hld: other branch unchanged");
		check(hld.depth(g) == 3 && hld.subtree_size(a) == 4 && hld.lca(d, f) == r, "hld: topology stable");
		//copy / assignment
		Ctree_hld copy(hld);
		Ctree_hld assigned;
		assigned = hld;
		check(copy.size() == hld.size() && copy.path_sum(d, g, out) && out == 57 &&
			copy.subtree_sum(a, out) && out == 57, "hld: copy ctor");
		check(assigned.path_sum(d, g, out) && out == 57 && assigned.lca(d, f) == r,
			"hld: assignment");
		check(copy.point_set(r, 100) && copy.value_at(r, out) && out == 100 &&
			copy.path_sum(d, g, out) && out == 57, "hld: copy update");
		check(hld.value_at(r, out) && out == 1 && hld.path_sum(d, g, out) && out == 57,
			"hld: copy independent");
		assigned = assigned;
		check(assigned.path_sum(d, g, out) && out == 57, "hld: self assignment");
		Ctree_hld empty_src;
		Ctree_hld empty_copy(empty_src);
		check(empty_copy.empty(), "hld: empty copy");
		hld.clear();
		check(hld.empty() && hld.root() == nullptr && hld.max_depth() == -1 &&
			hld.lca(d, f) == nullptr, "hld: clear");
	}
	//check brute helper consistency and path sum after root/point updates:
	//(dedicated sample small check that expected values are right is covered by random differential)
	//unknown / cross-tree / single node
	{
		Ctree other;
		tree_node *o1 = other.new_root(100, "o1");
		Ctree_hld hld(r);
		check(!hld.contains(o1) && hld.depth(o1) == -1 && hld.subtree_size(o1) == 0 &&
			hld.lca(o1, g) == nullptr && hld.distance(o1, g) == -1 &&
			hld.kth_ancestor(o1, 0) == nullptr && hld.kth_on_path(o1, g, 0) == nullptr &&
			!hld.on_path(o1, r, g), "hld: unknown rejected");
		long long out = 0;
		check(!hld.path_sum(o1, g, out) && !hld.subtree_sum(o1, out) && !hld.point_set(o1, 1) &&
			!hld.point_add(o1, 1) && !hld.value_at(o1, out) && !hld.subtree_add(o1, 1) &&
			!hld.path_add(o1, g, 1), "hld: unknown ops false");
		Ctree one;
		tree_node *only = one.new_root(7, "only");
		Ctree_hld h1(only);
		check(h1.size() == 1 && h1.max_depth() == 0 && h1.depth(only) == 0 &&
			h1.subtree_size(only) == 1 && h1.path_sum(only, only, out) && out == 7 &&
			h1.path_min(only, only, out) && out == 7 && h1.path_max(only, only, out) && out == 7 &&
			h1.subtree_sum(only, out) && out == 7 && h1.kth_on_path(only, only, 0) == only &&
			h1.kth_on_path(only, only, 1) == nullptr && h1.on_path(only, only, only) &&
			h1.point_add(only, 3) && h1.value_at(only, out) && out == 10, "hld: single node");
	}
	//build rejects cycle/shared/null; rebuild replaces
	{
		Ctree_hld bad;
		tree_node x(1), y(2), z(3);
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		check(!bad.build(&x) && bad.empty() && bad.root() == nullptr && bad.max_depth() == -1,
			"hld: cycle rejected");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&z);
		check(!bad.build(&x) && bad.empty(), "hld: shared rejected");
		y.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!bad.build(&x) && bad.empty(), "hld: null child rejected");
		x.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		check(bad.build(&x) && bad.size() == 2 && bad.depth(&y) == 1 && bad.lca(&x, &y) == &x,
			"hld: rebuild valid");
		tree_node *nr = tree.new_root(50, "nr");
		Ctree_hld h2;
		check(h2.build(nr) && h2.size() == 1 && h2.contains(nr) && !h2.contains(r),
			"hld: rebuild replaces index");
	}
	//deep chain
	{
		Ctree chain;
		const int n = 5000;
		tree_node *root = chain.new_root(0, "c0");
		tree_node *p = root;
		for (int i = 1; i < n; ++i)
		{
			p = chain.new_child(p, i, "c");
		}
		Ctree_hld hld(root);
		check(hld.size() == (size_t)n && hld.max_depth() == n - 1 && hld.subtree_size(root) == (size_t)n,
			"hld: deep build");
		long long out = 0;
		check(hld.path_sum(root, p, out) && out == (long long)(n - 1) * n / 2,
			"hld: deep path sum");
		check(hld.path_min(root, p, out) && out == 0 && hld.path_max(root, p, out) && out == n - 1,
			"hld: deep path min/max");
		check(hld.lca(root, p) == root && hld.distance(root, p) == n - 1 &&
			hld.kth_ancestor(p, (size_t)(n - 1)) == root && hld.kth_on_path(root, p, 2500)->value == 2500,
			"hld: deep lca/kth");
		check(hld.path_add(root, p, 1) && hld.path_sum(root, p, out) &&
			out == (long long)(n - 1) * n / 2 + n, "hld: deep path_add");
		check(hld.subtree_add(p, 10) && hld.value_at(p, out) && out == (n - 1) + 11,
			"hld: deep leaf subtree add");
	}
	//random differential against brute model
	{
		Ctree rnd;
		const int n = 250;
		std::vector<tree_node *> nodes;
		std::vector<long long> val;
		std::map<const tree_node *, int> idx;
		nodes.push_back(rnd.new_root(5, "n0"));
		val.push_back(5);
		idx[nodes[0]] = 0;
		unsigned int seed = 987123u;
		for (int i = 1; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			int par = (int)((seed >> 8) % (unsigned int)i);
			seed = seed * 1103515245u + 12345u;
			long long v = (long long)((seed >> 8) % 41) - 20;
			nodes.push_back(rnd.new_child(nodes[(size_t)par], v, "n"));
			val.push_back(v);
			idx[nodes.back()] = i;
		}
		Ctree_hld hld(rnd.root());
		check(hld.size() == (size_t)n, "hld: random build");
		seed = 555777u;
		for (int step = 0; step < 700; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int ia = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int ib = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 9);
			seed = seed * 1103515245u + 12345u;
			long long delta = (long long)((seed >> 8) % 21) - 10;
			tree_node *x = nodes[(size_t)ia];
			tree_node *y = nodes[(size_t)ib];
			bool ok = true;
			long long out = 0;
			if (op == 0)
			{
				ok = hld.point_set(x, delta);
				val[(size_t)ia] = delta;
				ok = ok && hld.value_at(x, out) && out == delta;
			}
			else if (op == 1)
			{
				ok = hld.point_add(x, delta);
				val[(size_t)ia] += delta;
				ok = ok && hld.value_at(x, out) && out == val[(size_t)ia];
			}
			else if (op == 2)
			{
				std::vector<tree_node *> path;
				Ctree_algo::path_between(x, y, path);
				long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
				for (size_t k = 0; k < path.size(); ++k)
				{
					val[(size_t)idx[path[k]]] += delta;
					sum += val[(size_t)idx[path[k]]];
					if (val[(size_t)idx[path[k]]] < mn) mn = val[(size_t)idx[path[k]]];
					if (val[(size_t)idx[path[k]]] > mx) mx = val[(size_t)idx[path[k]]];
				}
				ok = hld.path_add(x, y, delta);
				ok = ok && hld.path_sum(x, y, out) && out == sum;
				ok = ok && hld.path_min(x, y, out) && out == mn;
				ok = ok && hld.path_max(x, y, out) && out == mx;
			}
			else if (op == 3)
			{
				std::vector<tree_node *> sub;
				Ctree_algo::preorder(x, sub);
				long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
				for (size_t k = 0; k < sub.size(); ++k)
				{
					val[(size_t)idx[sub[k]]] += delta;
					sum += val[(size_t)idx[sub[k]]];
					if (val[(size_t)idx[sub[k]]] < mn) mn = val[(size_t)idx[sub[k]]];
					if (val[(size_t)idx[sub[k]]] > mx) mx = val[(size_t)idx[sub[k]]];
				}
				ok = hld.subtree_add(x, delta);
				ok = ok && hld.subtree_sum(x, out) && out == sum;
				ok = ok && hld.subtree_min(x, out) && out == mn;
				ok = ok && hld.subtree_max(x, out) && out == mx;
			}
			else if (op == 4)
			{
				std::vector<tree_node *> path;
				Ctree_algo::path_between(x, y, path);
				long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
				for (size_t k = 0; k < path.size(); ++k)
				{
					long long v = val[(size_t)idx[path[k]]];
					sum += v;
					if (v < mn) mn = v;
					if (v > mx) mx = v;
				}
				ok = hld.path_sum(x, y, out) && out == sum;
				ok = ok && hld.path_min(x, y, out) && out == mn;
				ok = ok && hld.path_max(x, y, out) && out == mx;
			}
			else if (op == 5)
			{
				std::vector<tree_node *> sub;
				Ctree_algo::preorder(x, sub);
				long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
				for (size_t k = 0; k < sub.size(); ++k)
				{
					long long v = val[(size_t)idx[sub[k]]];
					sum += v;
					if (v < mn) mn = v;
					if (v > mx) mx = v;
				}
				ok = hld.subtree_sum(x, out) && out == sum;
				ok = ok && hld.subtree_min(x, out) && out == mn;
				ok = ok && hld.subtree_max(x, out) && out == mx;
			}
			else if (op == 6)
			{
				std::vector<tree_node *> path;
				Ctree_algo::path_between(x, y, path);
				tree_node *want_lca = Ctree_algo::lca(x, y);
				ok = hld.lca(x, y) == want_lca;
				ok = ok && hld.distance(x, y) == (int)path.size() - 1;
				size_t k = path.size() / 2;
				ok = ok && hld.kth_on_path(x, y, k) == path[k];
				ok = ok && hld.kth_on_path(x, y, 0) == path.front() &&
					hld.kth_on_path(x, y, path.size() - 1) == path.back();
				std::vector<tree_node *> got;
				ok = ok && hld.path_nodes(x, y, got) && got == path;
				for (size_t j = 0; j < path.size(); ++j)
				{
					ok = ok && hld.on_path(path[j], x, y);
				}
			}
			else if (op == 7)
			{
				ok = hld.value_at(x, out) && out == val[(size_t)ia];
				ok = ok && hld.kth_ancestor(x, 0) == x;
				size_t k = (size_t)((seed >> 4) % 8);
				tree_node *anc = x;
				for (size_t j = 0; j < k && anc != nullptr; ++j) anc = anc->parent;
				ok = ok && hld.kth_ancestor(x, k) == anc;
			}
			else
			{
				ok = hld.on_path(x, x, y) && hld.on_path(y, x, y) && hld.depth(x) >= 0;
			}
			check(ok, "hld: random differential");
		}
	}

}

static void lct_comp_bfs(const std::vector<std::set<int> > &adj, int start, std::vector<int> &comp)
{
	std::vector<bool> seen(adj.size(), false);
	std::queue<int> q;

	comp.clear();
	seen[(size_t)start] = true;
	q.push(start);
	while (!q.empty())
	{
		int u = q.front();
		q.pop();
		comp.push_back(u);
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			if (!seen[(size_t)*it])
			{
				seen[(size_t)*it] = true;
				q.push(*it);
			}
		}
	}
}

static bool lct_brute_connected(const std::vector<std::set<int> > &adj, int a, int b)
{
	std::vector<int> comp;
	lct_comp_bfs(adj, a, comp);
	for (size_t i = 0; i < comp.size(); ++i) if (comp[i] == b) return true;
	return false;
}

static bool lct_brute_path(const std::vector<std::set<int> > &adj, int a, int b, std::vector<int> &path)
{
	const int n = (int)adj.size();
	std::vector<int> parent((size_t)n, -1);
	std::vector<bool> seen((size_t)n, false);
	std::queue<int> q;

	path.clear();
	seen[(size_t)a] = true;
	q.push(a);
	while (!q.empty())
	{
		int u = q.front();
		q.pop();
		if (u == b) break;
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			if (!seen[(size_t)*it])
			{
				seen[(size_t)*it] = true;
				parent[(size_t)*it] = u;
				q.push(*it);
			}
		}
	}
	if (!seen[(size_t)b]) return false;
	{
		int cur = b;
		while (cur != -1)
		{
			path.push_back(cur);
			if (cur == a) break;
			cur = parent[(size_t)cur];
		}
	}
	std::reverse(path.begin(), path.end());
	return !path.empty() && path.front() == a;
}

static int lct_brute_lca(const std::vector<std::set<int> > &adj, int root, int a, int b)
{
	const int n = (int)adj.size();
	std::vector<int> parent((size_t)n, -1);
	std::vector<int> depth((size_t)n, 0);
	std::vector<bool> seen((size_t)n, false);
	std::queue<int> q;

	seen[(size_t)root] = true;
	q.push(root);
	while (!q.empty())
	{
		int u = q.front();
		q.pop();
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			if (!seen[(size_t)*it])
			{
				seen[(size_t)*it] = true;
				parent[(size_t)*it] = u;
				depth[(size_t)*it] = depth[(size_t)u] + 1;
				q.push(*it);
			}
		}
	}
	if (!seen[(size_t)a] || !seen[(size_t)b]) return -1;
	while (depth[(size_t)a] > depth[(size_t)b]) a = parent[(size_t)a];
	while (depth[(size_t)b] > depth[(size_t)a]) b = parent[(size_t)b];
	while (a != b)
	{
		a = parent[(size_t)a];
		b = parent[(size_t)b];
	}
	return a;
}

static void test_lct()
{
	{
		Ctree_lct lct;
		long long out = -222;
		check(lct.size() == 0 && lct.contains(nullptr) == false, "lct: empty");
		check(!lct.link(nullptr, nullptr) && !lct.cut(nullptr, nullptr) &&
			!lct.connected(nullptr, nullptr) && lct.find_root(nullptr) == nullptr &&
			!lct.make_root(nullptr) && lct.lca(nullptr, nullptr) == nullptr,
			"lct: empty null ops");
		check(!lct.path_sum(nullptr, nullptr, out) && out == -222 &&
			!lct.path_min(nullptr, nullptr, out) && !lct.path_max(nullptr, nullptr, out) &&
			!lct.path_add(nullptr, nullptr, 1) && !lct.point_set(nullptr, 1) &&
			!lct.point_add(nullptr, 1) && !lct.value_at(nullptr, out), "lct: empty queries");
		std::vector<tree_node *> p;
		check(!lct.path_nodes(nullptr, nullptr, p) && p.empty(), "lct: empty path_nodes");
	}
	Ctree tree;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(tree, r, a, b, c, d, e, f, g);
	{
		Ctree_lct lct;
		long long out = 0;
		check(lct.link(a, r) && lct.link(b, r) && lct.link(c, r), "lct: link root children");
		check(lct.link(d, a) && lct.link(e, a) && lct.link(f, c) && lct.link(g, e), "lct: link deeper");
		check(lct.size() == 8 && lct.contains(r) && lct.contains(g) && !lct.contains(nullptr),
			"lct: registration/size");
		check(lct.connected(d, g) && lct.connected(a, b) && lct.connected(r, r) &&
			!lct.connected(d, nullptr), "lct: connected");
		check(lct.find_root(g) == r && lct.find_root(r) == r && lct.find_root(d) == r,
			"lct: find_root initial root");
		check(lct.lca(d, f) == r && lct.lca(e, g) == e && lct.lca(a, b) == r &&
			lct.lca(g, g) == g && lct.lca(nullptr, g) == nullptr, "lct: lca initial root");
		check(lct.path_sum(d, g, out) && out == 21 && lct.path_min(d, g, out) && out == 2 &&
			lct.path_max(d, g, out) && out == 8, "lct: path d->g aggregates");
		check(lct.path_sum(b, f, out) && out == 15 && lct.path_min(b, f, out) && out == 1 &&
			lct.path_max(b, f, out) && out == 7, "lct: path b->f aggregates");
		check(lct.path_sum(e, e, out) && out == 6 && lct.value_at(f, out) && out == 7,
			"lct: single/path value");
		{
			std::vector<tree_node *> path;
			path.push_back(nullptr);
			check(lct.path_nodes(d, g, path) && path.size() == 4 && path[0] == d &&
				path[1] == a && path[2] == e && path[3] == g, "lct: path_nodes d->g");
			check(lct.path_nodes(g, d, path) && path.size() == 4 && path[0] == g &&
				path[1] == e && path[2] == a && path[3] == d, "lct: path_nodes g->d");
			check(lct.path_nodes(e, e, path) && path.size() == 1 && path[0] == e, "lct: path_nodes same");
		}
		check(lct.make_root(g) && lct.find_root(r) == g && lct.find_root(a) == g &&
			lct.find_root(g) == g, "lct: make_root g");
		check(lct.lca(d, f) == a && lct.lca(e, r) == e && lct.lca(g, r) == g,
			"lct: lca after evert g");
		check(lct.make_root(r) && lct.find_root(g) == r && lct.lca(d, f) == r,
			"lct: make_root restore r");
		check(lct.point_set(a, 20) && lct.value_at(a, out) && out == 20, "lct: point_set");
		check(lct.path_sum(d, g, out) && out == 39 && lct.path_min(d, g, out) && out == 5,
			"lct: path after point_set");
		check(lct.point_add(e, -10) && lct.value_at(e, out) && out == -4, "lct: point_add");
		check(lct.path_sum(d, g, out) && out == 29 && lct.path_min(d, g, out) && out == -4 &&
			lct.path_max(d, g, out) && out == 20, "lct: path after point_add");
		check(lct.path_add(d, g, 5) && lct.path_sum(d, g, out) && out == 49 &&
			lct.path_min(d, g, out) && out == 1 && lct.path_max(d, g, out) && out == 25,
			"lct: path_add");
		check(lct.value_at(r, out) && out == 1 && lct.value_at(b, out) && out == 3,
			"lct: path_add only touches path");
		check(lct.path_sum(b, f, out) && out == 15, "lct: other branch unchanged");
		//cut direct / non-direct / absent
		check(lct.cut(d, a) && !lct.connected(d, a) && !lct.connected(d, g) &&
			lct.find_root(d) == d, "lct: cut direct edge");
		check(!lct.cut(d, a) && !lct.cut(a, g) && lct.connected(a, g), "lct: cut non-edge/absent");
		out = -777;
		check(!lct.path_sum(d, g, out) && out == -777 && lct.lca(d, g) == nullptr,
			"lct: disconnected queries");
		check(lct.link(d, r) && lct.connected(d, g), "lct: relink d to r");
		check(lct.path_sum(d, g, out) && out == 50 && lct.path_min(d, g, out) && out == 1 &&
			lct.path_max(d, g, out) && out == 25, "lct: path after relink");
		check(!lct.link(d, g) && !lct.link(d, d) && !lct.link(r, d) && !lct.link(d, a),
			"lct: link rejects cycle/self");
		//copy / assignment
		Ctree_lct copy(lct);
		Ctree_lct assigned;
		assigned = lct;
		check(copy.size() == lct.size() && copy.connected(d, g) &&
			copy.path_sum(d, g, out) && out == 50, "lct: copy ctor");
		check(assigned.connected(d, g) && assigned.path_sum(d, g, out) && out == 50,
			"lct: assignment");
		check(copy.point_set(r, 100) && copy.value_at(r, out) && out == 100,
			"lct: copy point update");
		check(lct.value_at(r, out) && out == 1 && copy.path_sum(d, g, out) && out == 149 &&
			lct.path_sum(d, g, out) && out == 50, "lct: copy independent");
		check(copy.cut(d, r) && !copy.connected(d, g) && lct.connected(d, g),
			"lct: copy cut independent");
		assigned = assigned;
		check(assigned.connected(d, g) && assigned.path_sum(d, g, out) && out == 50,
			"lct: self assignment");
		Ctree_lct empty_src;
		Ctree_lct empty_copy(empty_src);
		check(empty_copy.size() == 0 && empty_copy.find_root(nullptr) == nullptr &&
			!empty_copy.connected(r, g), "lct: empty copy");
		//clear and re-register from current node->value
		lct.clear();
		check(lct.size() == 0 && !lct.contains(r) && lct.find_root(nullptr) == nullptr,
			"lct: clear");
		check(lct.value_at(a, out) && out == 2 && lct.size() == 1 && lct.contains(a),
			"lct: lazy re-register uses node->value");
		check(lct.link(a, r) && lct.link(e, a) && lct.link(g, e) &&
			lct.path_sum(g, r, out) && out == 2 + 1 + 6 + 8, "lct: reuse after clear");
	}
	//deep chain
	{
		Ctree chain;
		const int n = 3000;
		std::vector<tree_node *> ns;
		for (int i = 0; i < n; ++i) ns.push_back(chain.new_root(i, "lctn"));
		Ctree_lct lct;
		bool linked = true;
		for (int i = 1; i < n; ++i)
		{
			if (!lct.link(ns[(size_t)i], ns[(size_t)(i - 1)])) linked = false;
		}
		check(linked && lct.size() == (size_t)n, "lct: deep chain links");
		check(lct.find_root(ns[(size_t)(n - 1)]) == ns[0], "lct: deep root");
		long long out = 0;
		check(lct.path_sum(ns[0], ns[(size_t)(n - 1)], out) &&
			out == (long long)(n - 1) * n / 2, "lct: deep path sum");
		check(lct.path_min(ns[0], ns[(size_t)(n - 1)], out) && out == 0 &&
			lct.path_max(ns[0], ns[(size_t)(n - 1)], out) && out == n - 1,
			"lct: deep path min/max");
		{
			std::vector<tree_node *> path;
			check(lct.path_nodes(ns[0], ns[(size_t)(n - 1)], path) && path.size() == (size_t)n &&
				path.front() == ns[0] && path.back() == ns[(size_t)(n - 1)],
				"lct: deep path nodes");
		}
		check(lct.make_root(ns[(size_t)(n - 1)]) &&
			lct.find_root(ns[0]) == ns[(size_t)(n - 1)], "lct: deep make_root");
		check(lct.lca(ns[0], ns[(size_t)(n / 2)]) == ns[(size_t)(n / 2)], "lct: deep lca");
		check(lct.path_add(ns[0], ns[(size_t)(n - 1)], 1) &&
			lct.path_sum(ns[0], ns[(size_t)(n - 1)], out) &&
			out == (long long)(n - 1) * n / 2 + n, "lct: deep path add");
		check(lct.cut(ns[(size_t)(n / 2)], ns[(size_t)(n / 2 + 1)]) &&
			!lct.connected(ns[0], ns[(size_t)(n - 1)]), "lct: deep cut");
		check(lct.link(ns[(size_t)(n / 2)], ns[(size_t)(n / 2 + 1)]) &&
			lct.connected(ns[0], ns[(size_t)(n - 1)]), "lct: deep relink");
		check(lct.path_sum(ns[0], ns[(size_t)(n - 1)], out) &&
			out == (long long)(n - 1) * n / 2 + n, "lct: deep path sum after relink");
	}
	//random dynamic forest differential against brute adjacency
	{
		const int n = 40;
		Ctree forest;
		std::vector<tree_node *> ns;
		std::vector<std::set<int> > adj((size_t)n);
		std::vector<long long> val((size_t)n);
		std::vector<int> root((size_t)n);
		unsigned int seed = 24681012u;
		for (int i = 0; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			long long v = (long long)((seed >> 8) % 21) - 10;
			ns.push_back(forest.new_root(v, "f"));
			val[(size_t)i] = v;
			root[(size_t)i] = i;
		}
		Ctree_lct lct;
		for (int step = 0; step < 350; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int a = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int b = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 10);
			seed = seed * 1103515245u + 12345u;
			long long delta = (long long)((seed >> 8) % 11) - 5;
			bool ok = true;
			long long out = 0;
			if (op == 0)//link
			{
				bool conn = (a == b) || lct_brute_connected(adj, a, b);
				ok = lct.link(ns[(size_t)a], ns[(size_t)b]) == (!conn);
				if (!conn)
				{
					std::vector<int> comp;
					lct_comp_bfs(adj, a, comp);
					adj[(size_t)a].insert(b);
					adj[(size_t)b].insert(a);
					for (size_t i = 0; i < comp.size(); ++i) root[(size_t)comp[i]] = root[(size_t)b];
					ok = ok && lct.connected(ns[(size_t)a], ns[(size_t)b]);
				}
			}
			else if (op == 1)//cut
			{
				bool has = adj[(size_t)a].count(b) != 0;
				ok = lct.cut(ns[(size_t)a], ns[(size_t)b]) == has;
				if (has)
				{
					std::vector<int> ca, cb;
					adj[(size_t)a].erase(b);
					adj[(size_t)b].erase(a);
					lct_comp_bfs(adj, a, ca);
					lct_comp_bfs(adj, b, cb);
					for (size_t i = 0; i < ca.size(); ++i) root[(size_t)ca[i]] = a;
					for (size_t i = 0; i < cb.size(); ++i) root[(size_t)cb[i]] = b;
					ok = ok && !lct.connected(ns[(size_t)a], ns[(size_t)b]);
				}
			}
			else if (op == 2)//connected
			{
				ok = lct.connected(ns[(size_t)a], ns[(size_t)b]) ==
					lct_brute_connected(adj, a, b);
			}
			else if (op == 3)//find_root
			{
				ok = lct.find_root(ns[(size_t)a]) == ns[(size_t)root[(size_t)a]];
			}
			else if (op == 4)//make_root
			{
				ok = lct.make_root(ns[(size_t)a]);
				{
					std::vector<int> comp;
					lct_comp_bfs(adj, a, comp);
					for (size_t i = 0; i < comp.size(); ++i) root[(size_t)comp[i]] = a;
				}
				ok = ok && lct.find_root(ns[(size_t)b]) == ns[(size_t)root[(size_t)b]];
			}
			else if (op == 5)//lca
			{
				bool conn = lct_brute_connected(adj, a, b);
				if (conn)
				{
					int ea = lct_brute_lca(adj, root[(size_t)a], a, b);
					ok = ea >= 0 && lct.lca(ns[(size_t)a], ns[(size_t)b]) == ns[(size_t)ea];
				}
				else
				{
					ok = lct.lca(ns[(size_t)a], ns[(size_t)b]) == nullptr;
				}
			}
			else if (op == 6)//point updates
			{
				if (step % 2 == 0)
				{
					ok = lct.point_set(ns[(size_t)a], delta);
					val[(size_t)a] = delta;
				}
				else
				{
					ok = lct.point_add(ns[(size_t)a], delta);
					val[(size_t)a] += delta;
				}
				ok = ok && lct.value_at(ns[(size_t)a], out) && out == val[(size_t)a];
			}
			else if (op == 7)//path aggregates without update
			{
				bool conn = lct_brute_connected(adj, a, b);
				std::vector<int> path;
				if (conn && lct_brute_path(adj, a, b, path))
				{
					long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
					for (size_t i = 0; i < path.size(); ++i)
					{
						long long v = val[(size_t)path[i]];
						sum += v;
						if (v < mn) mn = v;
						if (v > mx) mx = v;
					}
					ok = lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) && out == sum;
					ok = ok && lct.path_min(ns[(size_t)a], ns[(size_t)b], out) && out == mn;
					ok = ok && lct.path_max(ns[(size_t)a], ns[(size_t)b], out) && out == mx;
					std::vector<tree_node *> got;
					std::vector<tree_node *> want;
					for (size_t i = 0; i < path.size(); ++i) want.push_back(ns[(size_t)path[i]]);
					ok = ok && lct.path_nodes(ns[(size_t)a], ns[(size_t)b], got) && got == want;
				}
				else
				{
					std::vector<tree_node *> dummy;
					ok = !lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) &&
						!lct.path_min(ns[(size_t)a], ns[(size_t)b], out) &&
						!lct.path_max(ns[(size_t)a], ns[(size_t)b], out) &&
						!lct.path_nodes(ns[(size_t)a], ns[(size_t)b], dummy) && dummy.empty();
				}
			}
			else if (op == 8)//path add
			{
				bool conn = lct_brute_connected(adj, a, b);
				std::vector<int> path;
				if (conn && lct_brute_path(adj, a, b, path))
				{
					for (size_t i = 0; i < path.size(); ++i) val[(size_t)path[i]] += delta;
					ok = lct.path_add(ns[(size_t)a], ns[(size_t)b], delta);
					long long sum = 0, mn = LLONG_MAX, mx = LLONG_MIN;
					for (size_t i = 0; i < path.size(); ++i)
					{
						long long v = val[(size_t)path[i]];
						sum += v;
						if (v < mn) mn = v;
						if (v > mx) mx = v;
					}
					ok = ok && lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) && out == sum;
					ok = ok && lct.path_min(ns[(size_t)a], ns[(size_t)b], out) && out == mn;
					ok = ok && lct.path_max(ns[(size_t)a], ns[(size_t)b], out) && out == mx;
				}
				else
				{
					ok = !lct.path_add(ns[(size_t)a], ns[(size_t)b], delta);
				}
			}
			else//all-pairs spot check
			{
				ok = lct.connected(ns[(size_t)a], ns[(size_t)b]) ==
					lct_brute_connected(adj, a, b);
				ok = ok && lct.find_root(ns[(size_t)a]) == ns[(size_t)root[(size_t)a]];
			}
			check(ok, "lct: random dynamic differential");
			if (step % 50 == 0)
			{
				bool all_ok = true;
				for (int i = 0; i < n; ++i)
				{
					if (lct.find_root(ns[(size_t)i]) != ns[(size_t)root[(size_t)i]]) all_ok = false;
					for (int j = i + 1; j < n; ++j)
					{
						if (lct.connected(ns[(size_t)i], ns[(size_t)j]) !=
							lct_brute_connected(adj, i, j)) all_ok = false;
					}
				}
				check(all_ok, "lct: random periodic all-pairs");
			}
		}
	}

}

static std::string odd_label_helper()
{
	std::string s;
	s.push_back((char)0);
	s.push_back((char)0xff);
	s.push_back((char)0x80);
	s += "%20 \t";
	return s;
}

static bool codec_struct_equal(const tree_node *a, const tree_node *b)
{
	std::vector<std::pair<const tree_node *, const tree_node *> > stack;

	if (a == nullptr && b == nullptr) return true;
	if (a == nullptr || b == nullptr) return false;
	stack.push_back(std::make_pair(a, b));
	while (!stack.empty())
	{
		const tree_node *x = stack.back().first;
		const tree_node *y = stack.back().second;
		stack.pop_back();
		if (x->value != y->value || x->label != y->label || x->type != y->type ||
			x->property != y->property || x->sub_node_count() != y->sub_node_count()) return false;
		for (size_t i = 0; i < x->sub_node_count(); ++i)
		{
			const tree_node *cx = x->child(i);
			const tree_node *cy = y->child(i);
			if (cx == nullptr || cy == nullptr) return false;
			stack.push_back(std::make_pair(cx, cy));
		}
	}
	return true;
}

static bool codec_expect_fail(const std::string &text, const std::string &name)
{
	Ctree out;
	Ctree old;
	tree_node *o = old.new_root(1, "old");
	o->value = 1;
	out.add_root(o);//external old root; decode must clear it without deleting
	std::string err = "sentinel";
	std::string *errp = &err;
	bool ok = !Ctree_codec::decode(text, out, errp);
	ok = ok && out.empty() && out.owned_nodes.empty();
	ok = ok && err != "" && err != "sentinel";
	//err=nullptr must also work without crash
	Ctree out2;
	ok = ok && !Ctree_codec::decode(text, out2, nullptr);
	check(ok, name);
	return ok;
}

static void test_codec()
{
	check(std::string(Ctree_codec::format()) == "tree-codec/1", "codec: format name");
	//single tree with labels/types/properties/value boundaries
	{
		Ctree src;
		tree_node *r = src.new_root(10, "root label");
		r->type = 1;
		r->property = 2;
		tree_node *a = src.new_child(r, -5, "a\tb\nc");
		a->type = -3;
		a->property = INT_MAX;
		tree_node *b = src.new_child(r, LLONG_MIN, "");
		b->type = INT_MIN;
		b->property = 0;
		tree_node *c = src.new_child(a, LLONG_MAX, "quote\"slash\\dash-");
		c->type = 0;
		c->property = -1;
		std::string text;
		check(Ctree_codec::encode(src.root(), text) && !text.empty(), "codec: encode single");
		check(text.find("tree-codec/1\nroots 1\n") == 0, "codec: header/roots");
		check(text.find("node 10 1 2 2 ") != std::string::npos, "codec: root line fields");
		check(text.find("node -9223372036854775808 -2147483648 0 0 -\n") != std::string::npos ||
			text.find("node -9223372036854775808 -2147483648 0 0 -") != std::string::npos,
			"codec: label '-' and boundary numbers");
		Ctree out;
		std::string err;
		check(Ctree_codec::decode(text, out, &err) && err.empty(), "codec: decode single (" + err + ")");
		check(out.root_count() == 1 && out.size() == 4 &&
			!Ctree_algo::has_cycle(out.root()), "codec: decoded shape");
		check(codec_struct_equal(src.root(), out.root()), "codec: decoded structure equal");
		check(out.owned_nodes.size() == 4, "codec: decoded nodes owned");
		check(out.root()->type == 1 && out.root()->property == 2, "codec: type/property restored");
		//modify/clear decoded does not touch source
		out.root()->value = 999;
		out.clear();
		check(out.empty() && src.root()->value == 10 && src.size() == 4, "codec: source independent");
	}
	//binary shaped tree (left/right order preserved) and explicit structure
	{
		Ctree src;
		tree_node *r = src.new_root(4, "4");
		tree_node *l = src.new_child(r, 2, "2");
		tree_node *rr = src.new_child(r, 6, "6");
		src.new_child(l, 1, "1");
		src.new_child(l, 3, "3");
		src.new_child(rr, 5, "5");
		src.new_child(rr, 7, "7");
		std::string text;
		Ctree out;
		check(Ctree_codec::encode(src.root(), text) && Ctree_codec::decode(text, out) &&
			codec_struct_equal(src.root(), out.root()), "codec: binary order preserved");
		std::vector<tree_node *> in_nodes;
		std::vector<long long> in;
		Ctree_algo::inorder(out.root(), in_nodes);
		for (size_t i = 0; i < in_nodes.size(); ++i) in.push_back(in_nodes[i]->value);
		check(vec_eq(in, std::vector<long long>{1, 2, 3, 4, 5, 6, 7}), "codec: decoded binary inorder");
	}
	//labels with NUL / high bytes / UTF-8 / special chars, and hex/CRLF parsing
	{
		Ctree src;
		std::string weird;
		weird += "A";
		weird.push_back((char)0);
		weird += "B\nC\rD\tE F\\G-h";
		weird.push_back((char)0xC3);
		weird.push_back((char)0xA9);
		tree_node *r = src.new_root(1, weird);
		r->type = 7;
		r->property = -8;
		src.new_child(r, 2, odd_label_helper());
		std::string text;
		Ctree out;
		check(Ctree_codec::encode(src.root(), text) && Ctree_codec::decode(text, out) &&
			codec_struct_equal(src.root(), out.root()), "codec: weird labels round-trip");
		//manually decode uppercase hex + CRLF + blank lines
		std::string mini = "\r\n tree-codec/1 \r\n\r\nroots 2\r\nnode 7 1 2 0 4142\r\nnode -1 0 0 0 -\r\n";
		Ctree parsed;
		check(!Ctree_codec::decode(mini, parsed), "codec: invalid leading space/header rejected");
		mini = "\r\ntree-codec/1\r\n\r\nroots 2\r\nnode 7 1 2 0 4142\r\nnode -1 0 0 0 -\r\n\r\n";
		check(Ctree_codec::decode(mini, parsed) && parsed.root_count() == 2 &&
			parsed.root(0)->label == "AB" && parsed.root(0)->value == 7 &&
			parsed.root(1)->label.empty() && parsed.root(1)->value == -1,
			"codec: CRLF/blank/uppercase hex accepted");
	}
	//forest and empty
	{
		Ctree forest;
		tree_node *r1 = forest.new_root(1, "r1");
		tree_node *r2 = forest.new_root(2, "r2");
		forest.new_child(r1, 3, "c1");
		forest.new_child(r2, 4, "c2");
		forest.new_child(r2, 5, "c3");
		std::string text;
		Ctree out;
		check(Ctree_codec::encode(forest, text) && Ctree_codec::decode(text, out), "codec: forest encode/decode");
		check(out.root_count() == 2 && out.size() == 5 &&
			!Ctree_algo::has_cycle(out.root(0)) && !Ctree_algo::has_cycle(out.root(1)),
			"codec: forest shape");
		check(codec_struct_equal(forest.root(0), out.root(0)) &&
			codec_struct_equal(forest.root(1), out.root(1)), "codec: forest roots equal");
		check(out.root(0)->value == 1 && out.root(1)->value == 2, "codec: forest order preserved");
		Ctree empty;
		std::string empty_text;
		check(Ctree_codec::encode(empty, empty_text) && empty_text == "tree-codec/1\nroots 0\n",
			"codec: empty forest encoding");
		Ctree empty_out;
		check(Ctree_codec::decode(empty_text, empty_out) && empty_out.empty() &&
			empty_out.root_count() == 0, "codec: empty decode");
		//decode into non-empty tree replaces content
		Ctree pre;
		pre.new_root(9, "pre");
		check(Ctree_codec::decode(text, pre) && pre.size() == 5 && pre.root_count() == 2 &&
			pre.owned_nodes.size() == 5, "codec: decode replaces existing content");
		//decode into tree holding external root clears it without deleting
		tree_node ext(77, "ext");
		Ctree mixed;
		mixed.add_root(&ext);
		check(Ctree_codec::decode(empty_text, mixed) && mixed.empty() && ext.node_id > 0,
			"codec: decode clears external root safely");
	}
	//random forests round-trip
	{
		unsigned int seed = 1357911u;
		for (int iter = 0; iter < 30; ++iter)
		{
			Ctree src;
			int roots = 1 + (int)(seed % 4);
			for (int ri = 0; ri < roots; ++ri)
			{
				seed = seed * 1103515245u + 12345u;
				tree_node *root = src.new_root((long long)((seed >> 8) % 2001) - 1000, "R");
				root->type = (int)((seed >> 4) % 21) - 10;
				root->property = (int)((seed >> 12) % 21) - 10;
				int count = 1 + (int)(seed % 20);
				std::vector<tree_node *> nodes;
				nodes.push_back(root);
				for (int i = 1; i < count; ++i)
				{
					seed = seed * 1103515245u + 12345u;
					int par = (int)((seed >> 8) % (unsigned int)i);
					seed = seed * 1103515245u + 12345u;
					long long v = (long long)((seed >> 8) % 2001) - 1000;
					std::string label;
					int llen = (int)((seed >> 16) % 7);
					for (int k = 0; k < llen; ++k)
					{
						seed = seed * 1103515245u + 12345u;
						label.push_back((char)((seed >> 8) % 256));
					}
					tree_node *n = src.new_child(nodes[(size_t)par], v, label);
					n->type = (int)((seed >> 4) % 21) - 10;
					n->property = (int)((seed >> 12) % 21) - 10;
					nodes.push_back(n);
				}
			}
			std::string text;
			Ctree out;
			std::string err;
			check(Ctree_codec::encode(src, text), "codec: random encode");
			check(Ctree_codec::decode(text, out, &err), "codec: random decode (" + err + ")");
			bool ok = out.root_count() == src.root_count() && out.size() == src.size() &&
				out.owned_nodes.size() == src.size();
			for (size_t ri = 0; ri < src.root_count() && ok; ++ri)
			{
				if (!codec_struct_equal(src.root(ri), out.root(ri))) ok = false;
				if (Ctree_algo::has_cycle(out.root(ri))) ok = false;
			}
			check(ok, "codec: random round-trip equal");
		}
	}
	//deep chain iterative encode/decode
	{
		Ctree chain;
		const int n = 10000;
		tree_node *root = chain.new_root(0, "n0");
		tree_node *p = root;
		for (int i = 1; i < n; ++i) p = chain.new_child(p, i, "n");
		std::string text;
		Ctree out;
		check(Ctree_codec::encode(chain.root(), text), "codec: deep encode");
		check(Ctree_codec::decode(text, out) && out.size() == (size_t)n && out.height() == n &&
			out.root_count() == 1, "codec: deep decode");
		tree_node *last = out.root();
		for (int i = 1; i < n && last != nullptr; ++i) last = last->child(0);
		check(last != nullptr && last->value == n - 1 && last->label == "n",
			"codec: deep last node");
	}
	//max_nodes limit
	{
		Ctree small;
		tree_node *r = small.new_root(1, "r");
		for (int i = 0; i < 9; ++i) small.new_child(r, i + 2, "c");
		std::string text;
		Ctree out;
		check(Ctree_codec::encode(small, text), "codec: max_nodes encode");
		std::string err;
		check(!Ctree_codec::decode(text, out, &err, 5) && out.empty() && !err.empty(),
			"codec: max_nodes rejects too many");
		check(Ctree_codec::decode(text, out, &err, 10) && out.size() == 10, "codec: max_nodes accepts exact");
	}
	//encode failures: null root/child, cycles, shared, null root in Ctree
	{
		std::string out = "keep";
		check(!Ctree_codec::encode((const tree_node *)nullptr, out) && out.empty(),
			"codec: encode null root");
		tree_node x(1, "x"), y(2, "y"), z(3, "z"), w(4, "w");
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		out = "keep";
		check(!Ctree_codec::encode(&x, out) && out.empty(), "codec: encode rejects cycle");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&w);
		z.sub_node.push_back((void *)&w);
		check(!Ctree_codec::encode(&x, out) && out.empty(), "codec: encode rejects shared");
		z.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!Ctree_codec::encode(&x, out) && out.empty(), "codec: encode rejects null child");
		x.sub_node.clear();
		Ctree bad;
		bad.list.push_back(nullptr);
		check(!Ctree_codec::encode(bad, out) && out.empty(), "codec: encode rejects null Ctree root");
	}
	//corrupt decode inputs
	{
		codec_expect_fail("", "codec: corrupt empty text");
		codec_expect_fail("tree-codec/1\n", "codec: corrupt missing roots");
		codec_expect_fail("tree-codec/2\nroots 0\n", "codec: corrupt bad version");
		codec_expect_fail("tree-codec/1\nroots -1\n", "codec: corrupt negative roots");
		codec_expect_fail("tree-codec/1\nroots abc\n", "codec: corrupt nonnumeric roots");
		codec_expect_fail("tree-codec/1\nroots 99999999\n", "codec: corrupt huge roots");
		codec_expect_fail("tree-codec/1\nroots 1\n", "codec: corrupt roots>0 no nodes");
		codec_expect_fail("tree-codec/1\nroots 0\nnode 1 0 0 0 -\n", "codec: corrupt extra node roots0");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0\n", "codec: corrupt missing label");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 - extra\n", "codec: corrupt extra field");
		codec_expect_fail("tree-codec/1\nroots 1\nnode abc 0 0 0 -\n", "codec: corrupt bad value");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 abc 0 0 -\n", "codec: corrupt bad type");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 abc 0 -\n", "codec: corrupt bad property");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 -1 -\n", "codec: corrupt negative child count");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 zz\n", "codec: corrupt bad hex label");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 abc\n", "codec: corrupt odd hex label");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 --\n", "codec: corrupt double dash label");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 999999999999999999999999 0 0 0 -\n",
			"codec: corrupt value overflow");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 9999999999 0 0 -\n", "codec: corrupt type overflow");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 2 -\nnode 2 0 0 0 -\n",
			"codec: corrupt missing children");
		codec_expect_fail("tree-codec/1\nroots 2\nnode 1 0 0 0 -\n", "codec: corrupt root count short");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 -\nnode 2 0 0 0 -\n",
			"codec: corrupt extra trailing node");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 0 -\ngarbage\n", "codec: corrupt trailing garbage");
		codec_expect_fail("tree-codec/1\nroots 1\nnode 1 0 0 999999999 -\n", "codec: corrupt huge child count");
	}
}

static bool db_equal(const Ctree_db &a, const Ctree_db &b)
{
	std::string sa, sb;

	if (a.size() != b.size() || a.root_count() != b.root_count() ||
		a.next_id() != b.next_id()) return false;
	if (!a.serialize(sa) || !b.serialize(sb)) return false;
	return sa == sb;
}

static bool db_expect_fail(Ctree_db &db, const std::string &text, const std::string &name)
{
	Ctree_db before(db);
	std::string before_text;
	std::string err = "sentinel";
	bool ok = !db.deserialize(text, &err);
	ok = ok && err != "" && err != "sentinel";
	ok = ok && db_equal(db, before);
	ok = ok && db.serialize(before_text) && before_text == [&]() {
		std::string t;
		before.serialize(t);
		return t;
	}();
	Ctree_db db2;
	ok = ok && !db2.deserialize(text, nullptr);
	check(ok, name);
	return ok;
}

static void test_tree_db()
{
	check(std::string(Ctree_db::format()) == "tree-db/1", "tree_db: format");
	{
		Ctree_db db;
		Ctree_db_node rec;
		check(rec.id == 0 && rec.parent == 0 && rec.value == 0 && rec.type == 0 &&
			rec.property == 0 && rec.label.empty(), "tree_db: node record defaults");
		check(db.empty() && db.size() == 0 && db.root_count() == 0 && db.next_id() == 1 &&
			!db.contains(1), "tree_db: empty state");
		check(!db.get_node(1, rec) && db.parent_of(1) == -1 && db.child_count(1) == 0 &&
			db.depth(1) == -1 && !db.is_ancestor(1, 1), "tree_db: empty queries");
		std::vector<long long> out;
		out.push_back(999);
		check(!db.children(1, out) && out.empty(), "tree_db: children unknown clears");
		check(db.roots(out) && out.empty(), "tree_db: roots empty");
		check(!db.path(1, out) && !db.subtree(1, out), "tree_db: path/subtree unknown");
		check(!db.path(0, out) && out.empty() && !db.subtree(0, out),
			"tree_db: path/subtree id 0 rejected");
		check(db.find_label("x", out) == 0 && db.find_value(1, out) == 0 && out.empty(),
			"tree_db: empty indexes");
		check(db.validate(), "tree_db: empty validate");
		std::string text;
		check(db.serialize(text) && text == "tree-db/1\ncount 0\n", "tree_db: empty serialize");
		check(db.deserialize(text) && db.empty() && db.next_id() == 1, "tree_db: empty deserialize");
		db.clear();
		check(db.empty() && db.next_id() == 1, "tree_db: clear empty");
	}
	{
		Ctree_db db;
		Ctree_db_node rec;
		long long r1 = db.add_root(10, "root one", 1, 2);
		long long a = db.add_child(r1, -5, "a\tb\nc", -3, INT_MAX);
		long long b = db.add_child(a, LLONG_MIN, "", INT_MIN, 0);
		long long c = db.add_child(r1, LLONG_MAX, "quote\"slash\\dash-", 0, -1);
		long long r2 = db.add_root(20, "r2", 7, -8);
		long long d = db.add_child(r2, 30, "dup", 9, 10);
		long long e = db.add_child(r2, 40, "dup", 11, 12);
		check(r1 == 1 && a == 2 && b == 3 && c == 4 && r2 == 5 && d == 6 && e == 7,
			"tree_db: auto ids");
		check(db.size() == 7 && db.root_count() == 2 && db.next_id() == 8 &&
			db.contains(r1) && db.contains(e) && !db.contains(8), "tree_db: counts");
		check(db.get_node(r1, rec) && rec.id == r1 && rec.parent == 0 && rec.value == 10 &&
			rec.label == "root one" && rec.type == 1 && rec.property == 2, "tree_db: get root");
		check(db.get_node(a, rec) && rec.parent == r1 && rec.value == -5 &&
			rec.label == "a\tb\nc" && rec.type == -3 && rec.property == INT_MAX,
			"tree_db: get child");
		check(db.get_node(b, rec) && rec.value == LLONG_MIN && rec.label.empty() &&
			rec.type == INT_MIN && rec.property == 0, "tree_db: get boundary child");
		check(db.parent_of(r1) == 0 && db.parent_of(a) == r1 && db.parent_of(b) == a &&
			db.parent_of(99) == -1, "tree_db: parent_of");
		check(db.child_count(r1) == 2 && db.child_count(a) == 1 && db.child_count(b) == 0 &&
			db.child_count(99) == 0, "tree_db: child_count");
		std::vector<long long> out;
		check(db.children(r1, out) && vec_eq(out, std::vector<long long>{a, c}), "tree_db: children order r1");
		check(db.children(a, out) && vec_eq(out, std::vector<long long>{b}), "tree_db: children order a");
		check(db.children(b, out) && out.empty(), "tree_db: leaf children empty");
		check(db.roots(out) && vec_eq(out, std::vector<long long>{r1, r2}), "tree_db: roots order");
		check(db.depth(r1) == 0 && db.depth(a) == 1 && db.depth(b) == 2 && db.depth(e) == 1 &&
			db.depth(99) == -1, "tree_db: depth");
		check(db.path(b, out) && vec_eq(out, std::vector<long long>{r1, a, b}), "tree_db: path");
		check(db.path(r1, out) && vec_eq(out, std::vector<long long>{r1}), "tree_db: root path");
		check(!db.path(0, out) && out.empty() && !db.path(-5, out) && out.empty(),
			"tree_db: path unknown ids rejected");
		check(db.subtree(r1, out) && vec_eq(out, std::vector<long long>{r1, a, b, c}),
			"tree_db: subtree preorder");
		check(db.subtree(b, out) && vec_eq(out, std::vector<long long>{b}), "tree_db: leaf subtree");
		check(db.is_ancestor(r1, b) && db.is_ancestor(a, b) && db.is_ancestor(b, b) &&
			!db.is_ancestor(b, a) && !db.is_ancestor(r2, b) && !db.is_ancestor(99, b) &&
			!db.is_ancestor(r1, 99), "tree_db: is_ancestor");
		check(db.find_label("dup", out) == 2 && vec_eq(out, std::vector<long long>{d, e}),
			"tree_db: find_label duplicates sorted");
		check(db.find_label("missing", out) == 0 && out.empty(), "tree_db: find_label missing");
		check(db.find_value(40, out) == 1 && vec_eq(out, std::vector<long long>{e}),
			"tree_db: find_value");
		check(db.validate(), "tree_db: validate built");
		//update / set
		check(db.update_node(a, 55, "dup", 4, 5) && db.get_node(a, rec) && rec.value == 55 &&
			rec.label == "dup" && rec.type == 4 && rec.property == 5, "tree_db: update_node");
		check(db.find_label("dup", out) == 3 && vec_eq(out, std::vector<long long>{a, d, e}),
			"tree_db: label index updated");
		check(db.find_label("a\tb\nc", out) == 0, "tree_db: old label index removed");
		check(db.find_value(-5, out) == 0 && db.find_value(55, out) == 1, "tree_db: value index updated");
		check(db.set_value(a, -7) && db.find_value(55, out) == 0 &&
			db.find_value(-7, out) == 1 && db.get_node(a, rec) && rec.value == -7,
			"tree_db: set_value");
		check(db.set_label(a, "alpha") && db.find_label("alpha", out) == 1 && out[0] == a &&
			db.get_node(a, rec) && rec.label == "alpha", "tree_db: set_label");
		check(!db.update_node(99, 1, "x", 0, 0) && !db.set_value(99, 1) && !db.set_label(99, "x") &&
			!db.update_node(a, 1, std::string(1048577, 'x'), 0, 0), "tree_db: update failures");
		check(db.get_node(a, rec) && rec.value == -7 && rec.label == "alpha", "tree_db: failed update unchanged");
		//move
		check(db.move_node(b, r2) && db.parent_of(b) == r2 &&
			db.children(r2, out) && vec_eq(out, std::vector<long long>{d, e, b}) &&
			db.children(a, out) && out.empty() && db.path(b, out) &&
			vec_eq(out, std::vector<long long>{r2, b}), "tree_db: move child to other tree");
		check(db.move_node(b, a) && db.parent_of(b) == a && db.children(a, out) &&
			vec_eq(out, std::vector<long long>{b}) && db.path(b, out) &&
			vec_eq(out, std::vector<long long>{r1, a, b}), "tree_db: move child back");
		check(db.move_node(r1, r2) && db.parent_of(r1) == r2 && db.roots(out) &&
			vec_eq(out, std::vector<long long>{r2}) && db.depth(r1) == 1 && db.depth(b) == 3 &&
			db.is_ancestor(r2, b), "tree_db: move root under root");
		check(!db.move_node(r2, r1) && !db.move_node(r2, r2) && !db.move_node(a, b) &&
			!db.move_node(a, a) && !db.move_node(99, r2) && !db.move_node(a, 99),
			"tree_db: move rejects cycle/self/unknown");
		check(db.parent_of(r2) == 0 && db.parent_of(r1) == r2 && db.parent_of(b) == a,
			"tree_db: failed move unchanged");
		check(db.move_node(a, 0) && db.parent_of(a) == 0 && db.roots(out) &&
			vec_eq(out, std::vector<long long>{r2, a}) && db.depth(b) == 1, "tree_db: move to root");
		check(db.move_node(a, 0) && db.roots(out) && vec_eq(out, std::vector<long long>{r2, a}),
			"tree_db: move same parent no-op");
		check(db.validate(), "tree_db: validate after moves");
		//remove
		check(!db.remove_node(a) && db.contains(a) && db.contains(b), "tree_db: remove non-leaf rejected");
		check(db.remove_node(b) && !db.contains(b) && db.child_count(a) == 0, "tree_db: remove leaf");
		check(db.remove_node(r2, true) && !db.contains(r2) && !db.contains(r1) &&
			!db.contains(d) && !db.contains(e) && db.size() == 1 && db.root_count() == 1,
			"tree_db: remove subtree recursive");
		check(db.find_label("dup", out) == 0 && db.find_value(40, out) == 0,
			"tree_db: indexes cleaned on remove");
		check(!db.remove_node(99) && !db.remove_node(r2, true), "tree_db: remove unknown");
		check(db.validate(), "tree_db: validate after removes");
		long long nid = db.add_root(1, "new");
		check(nid == 8 && db.next_id() == 9 && db.contains(nid), "tree_db: ids monotonic after remove");
		//copy / assignment
		Ctree_db copy(db);
		Ctree_db assigned;
		assigned = db;
		check(db_equal(copy, db) && db_equal(assigned, db), "tree_db: copy/assignment");
		check(copy.add_child(nid, 2, "copy-child") > 0 && db.size() == 2 && copy.size() == 3,
			"tree_db: copy independent add");
		copy.update_node(nid, 77, "changed", 1, 1);
		check(db.get_node(nid, rec) && rec.value == 1 && rec.label == "new",
			"tree_db: copy independent update");
		assigned = assigned;
		check(db_equal(assigned, db), "tree_db: self assignment");
		Ctree_db empty_src;
		Ctree_db empty_copy(empty_src);
		check(db_equal(empty_copy, empty_src) && empty_copy.empty(), "tree_db: empty copy");
		db.clear();
		check(db.empty() && db.next_id() == 1 && db.roots(out) && out.empty(), "tree_db: clear");
	}
	//serialize / deserialize round-trip + boundaries
	{
		Ctree_db src;
		std::string weird;
		weird += "A";
		weird.push_back((char)0);
		weird += "B\nC\rD\tE F\\G-h";
		weird.push_back((char)0xC3);
		weird.push_back((char)0xA9);
		long long r = src.add_root(LLONG_MIN, weird, INT_MIN, INT_MAX);
		long long c1 = src.add_child(r, LLONG_MAX, odd_label_helper(), INT_MAX, INT_MIN);
		long long c2 = src.add_child(r, 0, "", 0, 0);
		(void)c2;
		long long r2 = src.add_root(-1, "second root", 3, -4);
		src.add_child(r2, 5, "x", 6, 7);
		std::string text;
		check(src.serialize(text) && text.find("tree-db/1\ncount 5\n") == 0, "tree_db: serialize header");
		check(text.find("node 1 0 -9223372036854775808 -2147483648 2147483647 ") != std::string::npos,
			"tree_db: serialize boundary line");
		Ctree_db out;
		std::string err = "sentinel";
		check(out.deserialize(text, &err) && out.size() == 5 && out.root_count() == 2 &&
			out.next_id() == src.next_id() && db_equal(src, out), "tree_db: round-trip equal");
		check(out.validate() && out.parent_of(c1) == r && out.parent_of(r) == 0 &&
			out.child_count(r) == 2 && out.child_count(r2) == 1, "tree_db: round-trip structure");
		//deserialize replaces and keeps old state on failure
		Ctree_db keep(src);
		db_expect_fail(keep, "", "tree_db: corrupt empty");
		db_expect_fail(keep, "tree-db/2\ncount 0\n", "tree_db: corrupt version");
		db_expect_fail(keep, "tree-db/1\nroots 0\n", "tree_db: corrupt missing count");
		db_expect_fail(keep, "tree-db/1\ncount -1\n", "tree_db: corrupt negative count");
		db_expect_fail(keep, "tree-db/1\ncount abc\n", "tree_db: corrupt bad count");
		db_expect_fail(keep, "tree-db/1\ncount 2\nnode 1 0 0 0 0 -\n", "tree_db: corrupt count mismatch");
		db_expect_fail(keep, "tree-db/1\ncount 1\n", "tree_db: corrupt missing node");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 0 -\nnode 2 0 0 0 0 -\n",
			"tree_db: corrupt extra node");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 -\n", "tree_db: corrupt missing field");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 0 - extra\n",
			"tree_db: corrupt extra field");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 0 0 0 0 0 -\n", "tree_db: corrupt zero id");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode -1 0 0 0 0 -\n", "tree_db: corrupt negative id");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode abc 0 0 0 0 -\n", "tree_db: corrupt bad id");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 9223372036854775807 0 0 0 0 -\n",
			"tree_db: corrupt max id");
		db_expect_fail(keep, "tree-db/1\ncount 2\nnode 1 0 0 0 0 -\nnode 1 0 0 0 0 -\n",
			"tree_db: corrupt duplicate id");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 5 0 0 0 -\n", "tree_db: corrupt missing parent");
		db_expect_fail(keep, "tree-db/1\ncount 2\nnode 1 2 0 0 0 -\nnode 2 0 0 0 0 -\n",
			"tree_db: corrupt parent after child");
		db_expect_fail(keep, "tree-db/1\ncount 2\nnode 1 0 0 0 0 -\nnode 2 2 0 0 0 -\n",
			"tree_db: corrupt self parent");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 abc 0 0 -\n", "tree_db: corrupt bad value");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 abc 0 -\n", "tree_db: corrupt bad type");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 abc -\n", "tree_db: corrupt bad property");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 0 zz\n", "tree_db: corrupt bad hex");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 0 abc\n", "tree_db: corrupt odd hex");
		db_expect_fail(keep, "tree-db/1\ncount 1\nnode 1 0 0 0 0 -\ngarbage\n", "tree_db: corrupt trailing");
		db_expect_fail(keep, "tree-db/1\ncount 99999999\n", "tree_db: corrupt huge count");
		check(keep.validate() && db_equal(keep, src), "tree_db: failed load keeps old state");
		//CRLF / blank lines / uppercase hex / max_nodes
		std::string mini = "\r\ntree-db/1\r\n\r\ncount 2\r\nnode 5 0 7 1 2 4142\r\nnode 6 5 -1 0 0 -\r\n\r\n";
		Ctree_db parsed;
		check(parsed.deserialize(mini) && parsed.size() == 2 && parsed.next_id() == 7 &&
			parsed.contains(5) && parsed.contains(6), "tree_db: CRLF/blank/uppercase hex");
		{
			Ctree_db_node rec;
			check(parsed.get_node(5, rec) && rec.label == "AB" && rec.parent == 0 &&
				rec.value == 7 && rec.type == 1 && rec.property == 2 &&
				parsed.get_node(6, rec) && rec.parent == 5 && rec.value == -1 && rec.label.empty(),
				"tree_db: CRLF parsed fields");
		}
		//max_nodes
		Ctree_db ten;
		for (int i = 0; i < 10; ++i) ten.add_root(i + 1, "n");
		std::string ten_text;
		check(ten.serialize(ten_text), "tree_db: ten serialize");
		Ctree_db ten_out;
		std::string e2;
		check(!ten_out.deserialize(ten_text, &e2, 5) && ten_out.empty() && !e2.empty(),
			"tree_db: max_nodes rejects");
		check(ten_out.deserialize(ten_text, &e2, 10) && ten_out.size() == 10,
			"tree_db: max_nodes accepts exact");
	}
	//file persistence
	{
		const std::string path = "/tmp/iwant_tree_db_harness.dat";
		const std::string tmp_path = path + ".tmp";
		std::remove(path.c_str());
		std::remove(tmp_path.c_str());
		Ctree_db db;
		long long r = db.add_root(1, "root");
		db.add_child(r, 2, "child one");
		db.add_child(r, 3, "child\ntwo");
		std::string err = "sentinel";
		check(db.save_file(path, &err) && err.empty(), "tree_db: save_file");
		check(std::remove(tmp_path.c_str()) != 0, "tree_db: save leaves no tmp");
		Ctree_db loaded;
		check(loaded.load_file(path, &err) && err.empty() && db_equal(db, loaded),
			"tree_db: load_file round-trip");
		//overwrite existing
		db.update_node(r, 100, "root2", 4, 5);
		check(db.save_file(path) && loaded.load_file(path) && db_equal(db, loaded),
			"tree_db: save overwrite + load");
		//load into non-empty replaces
		check(loaded.add_root(9, "extra") > 0 && !db_equal(db, loaded), "tree_db: load target dirty");
		check(loaded.load_file(path) && db_equal(db, loaded), "tree_db: load replaces content");
		//errors keep old state
		Ctree_db keep(loaded);
		check(!keep.load_file("/tmp/iwant_tree_db_harness_missing_987654.dat", &err) &&
			!err.empty(), "tree_db: load missing fails");
		err = "sentinel";
		check(!keep.save_file("", &err) && !err.empty(), "tree_db: save empty path fails");
		err = "sentinel";
		check(!keep.load_file("", &err) && !err.empty(), "tree_db: load empty path fails");
		{
			std::FILE *f = std::fopen(path.c_str(), "wb");
			bool wrote = f != nullptr && std::fwrite("corrupt\n", 1, 8, f) == 8;
			if (f != nullptr) std::fclose(f);
			check(wrote, "tree_db: write corrupt file");
		}
		err = "sentinel";
		check(!keep.load_file(path, &err) && !err.empty() && db_equal(keep, loaded),
			"tree_db: corrupt load keeps old state");
		//path with spaces + empty db
		const std::string spaced = "/tmp/iwant tree db test.dat";
		std::remove(spaced.c_str());
		std::remove((spaced + ".tmp").c_str());
		Ctree_db empty_db;
		check(empty_db.save_file(spaced) && empty_db.load_file(spaced) && empty_db.empty(),
			"tree_db: spaced path empty round-trip");
		std::remove(spaced.c_str());
		std::remove(path.c_str());
		std::remove(tmp_path.c_str());
	}
	//deep chain
	{
		Ctree_db chain;
		const int n = 5000;
		long long parent = chain.add_root(0, "n0");
		for (int i = 1; i < n; ++i)
		{
			parent = chain.add_child(parent, i, "n");
		}
		check(chain.size() == (size_t)n && chain.depth(parent) == n - 1, "tree_db: deep depth");
		std::vector<long long> path;
		check(chain.path(parent, path) && path.size() == (size_t)n && path.front() == 1 &&
			path.back() == parent, "tree_db: deep path");
		std::string text;
		Ctree_db out;
		check(chain.serialize(text) && out.deserialize(text) && db_equal(chain, out),
			"tree_db: deep serialize round-trip");
		check(out.validate() && out.remove_node(1, true) && out.empty(),
			"tree_db: deep recursive remove");
	}
	//random build + round-trip + validate
	{
		unsigned int seed = 424242u;
		Ctree_db db;
		std::vector<long long> ids;
		long long r = db.add_root(0, "r");
		ids.push_back(r);
		for (int i = 1; i < 150; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			long long par = ids[(size_t)((seed >> 8) % ids.size())];
			seed = seed * 1103515245u + 12345u;
			long long v = (long long)((seed >> 8) % 2001) - 1000;
			std::string label;
			int llen = (int)((seed >> 16) % 6);
			for (int k = 0; k < llen; ++k)
			{
				seed = seed * 1103515245u + 12345u;
				label.push_back((char)((seed >> 8) % 256));
			}
			long long id = db.add_child(par, v, label, (int)((seed >> 4) % 21) - 10,
				(int)((seed >> 12) % 21) - 10);
			ids.push_back(id);
		}
		check(db.size() == 150 && db.validate(), "tree_db: random build");
		std::string text;
		Ctree_db out;
		check(db.serialize(text) && out.deserialize(text) && db_equal(db, out) &&
			out.validate(), "tree_db: random round-trip");
		//random updates preserve round-trip
		for (int step = 0; step < 100; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			long long id = ids[(size_t)((seed >> 8) % ids.size())];
			seed = seed * 1103515245u + 12345u;
			long long v = (long long)((seed >> 8) % 2001) - 1000;
			check(db.set_value(id, v), "tree_db: random set_value");
			seed = seed * 1103515245u + 12345u;
			check(db.set_label(id, std::string((size_t)((seed >> 8) % 9), 'x')), "tree_db: random set_label");
		}
		check(db.validate(), "tree_db: random updates validate");
		Ctree_db out2;
		check(db.serialize(text) && out2.deserialize(text) && db_equal(db, out2),
			"tree_db: random updates round-trip");
	}
}

static tree_node *iso_clone_node(Ctree &owner, tree_node *parent, const tree_node *src,
	unsigned int &seed, bool shuffle)
{
	tree_node *node = (parent == nullptr) ? owner.new_root(src->value, src->label) :
		owner.new_child(parent, src->value, src->label);
	std::vector<const tree_node *> kids;
	std::vector<size_t> order;

	if (node == nullptr) return nullptr;
	node->type = src->type;
	node->property = src->property;
	for (size_t i = 0; i < src->sub_node_count(); ++i) kids.push_back(src->child(i));
	for (size_t i = 0; i < kids.size(); ++i) order.push_back(i);
	if (shuffle)
	{
		for (size_t i = order.size(); i > 1; --i)
		{
			seed = seed * 1103515245u + 12345u;
			size_t j = (size_t)((seed >> 8) % (unsigned int)i);
			size_t tmp = order[i - 1];

			order[i - 1] = order[j];
			order[j] = tmp;
		}
	}
	for (size_t i = 0; i < order.size(); ++i)
	{
		const tree_node *k = kids[order[i]];

		if (k == nullptr || iso_clone_node(owner, node, k, seed, shuffle) == nullptr) return nullptr;
	}
	return node;
}

static bool iso_build_variant(Ctree &out, const tree_node *src, unsigned int seed, bool shuffle)
{
	out.clear();
	if (src == nullptr) return false;
	return iso_clone_node(out, nullptr, src, seed, shuffle) != nullptr;
}

static void test_rmq()
{
	{
		Ctree_rmq empty;
		std::vector<tree_node *> out;
		out.push_back(nullptr);
		check(empty.empty() && empty.size() == 0 && empty.euler_size() == 0 &&
			empty.root() == nullptr && empty.max_depth() == -1, "rmq: empty state");
		check(empty.lca(nullptr, nullptr) == nullptr && empty.distance(nullptr, nullptr) == -1 &&
			empty.depth(nullptr) == -1 && !empty.contains(nullptr), "rmq: empty queries");
		check(!empty.euler(out) && out.empty(), "rmq: empty euler clears");
		check(empty.build(nullptr) && empty.empty(), "rmq: build nullptr empty ok");
	}
	Ctree tree;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(tree, r, a, b, c, d, e, f, g);
	{
		Ctree_rmq rmq(r);
		std::vector<tree_node *> euler;
		check(!rmq.empty() && rmq.size() == 8 && rmq.euler_size() == 15 && rmq.root() == r &&
			rmq.max_depth() == 3 && rmq.contains(g) && !rmq.contains(nullptr), "rmq: build/euler size");
		check(rmq.depth(r) == 0 && rmq.depth(g) == 3 && rmq.depth(nullptr) == -1, "rmq: depth");
		check(rmq.lca(d, f) == r && rmq.lca(e, g) == e && rmq.lca(g, g) == g &&
			rmq.lca(a, b) == r && rmq.distance(d, f) == 4 && rmq.distance(e, g) == 1 &&
			rmq.distance(g, g) == 0 && rmq.distance(nullptr, g) == -1, "rmq: lca/distance basic");
		check(rmq.euler(euler) && euler.size() == 15 && euler.front() == r && euler.back() == r,
			"rmq: euler endpoints");
		{
			bool ok = true;

			for (size_t i = 1; i < euler.size(); ++i)
			{
				int d1 = Ctree_algo::depth(euler[i - 1]);
				int d2 = Ctree_algo::depth(euler[i]);

				if (d1 < 0 || d2 < 0 || std::abs(d1 - d2) != 1) ok = false;
			}
			check(ok, "rmq: euler adjacent depths differ by 1");
		}
		{
			bool ok = true;
			std::vector<tree_node *> all = tree.preorder();

			for (size_t i = 0; i < all.size(); ++i)
			{
				for (size_t j = 0; j < all.size(); ++j)
				{
					if (rmq.lca(all[i], all[j]) != Ctree_algo::lca(all[i], all[j])) ok = false;
					if (rmq.distance(all[i], all[j]) != Ctree_algo::distance(all[i], all[j])) ok = false;
				}
			}
			check(ok, "rmq: all pairs vs Ctree_algo");
		}
		Ctree_rmq copy(rmq);
		Ctree_rmq assigned;
		assigned = rmq;
		check(copy.lca(d, f) == r && copy.distance(e, g) == 1 &&
			assigned.lca(e, g) == e && assigned.size() == 8, "rmq: copy/assignment");
		assigned = assigned;
		check(assigned.lca(d, f) == r, "rmq: self assignment");
		Ctree other;
		tree_node *o = other.new_root(1, "o");
		check(!rmq.contains(o) && rmq.lca(o, g) == nullptr && rmq.distance(o, g) == -1 &&
			rmq.depth(o) == -1, "rmq: unknown/cross-tree");
		rmq.clear();
		check(rmq.empty() && rmq.euler_size() == 0 && rmq.lca(d, f) == nullptr, "rmq: clear");
	}
	{
		Ctree one;
		tree_node *only = one.new_root(7, "only");
		Ctree_rmq rmq(only);
		std::vector<tree_node *> euler;
		check(rmq.size() == 1 && rmq.euler_size() == 1 && rmq.max_depth() == 0 &&
			rmq.lca(only, only) == only && rmq.distance(only, only) == 0 &&
			rmq.euler(euler) && euler.size() == 1 && euler[0] == only, "rmq: single node");
	}
	//random tree differential
	{
		Ctree rnd;
		const int n = 200;
		std::vector<tree_node *> nodes;
		nodes.push_back(rnd.new_root(0, "r"));
		unsigned int seed = 778899u;
		for (int i = 1; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			int par = (int)((seed >> 8) % (unsigned int)i);
			nodes.push_back(rnd.new_child(nodes[(size_t)par], i, "n"));
		}
		Ctree_rmq rmq(rnd.root());
		Ctree_lca lca(rnd.root());
		bool ok = rmq.size() == (size_t)n && rmq.euler_size() == (size_t)(2 * n - 1);
		for (int step = 0; step < 400 && ok; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int ia = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int ib = (int)((seed >> 8) % (unsigned int)n);
			if (rmq.lca(nodes[(size_t)ia], nodes[(size_t)ib]) !=
				Ctree_algo::lca(nodes[(size_t)ia], nodes[(size_t)ib])) ok = false;
			if (rmq.lca(nodes[(size_t)ia], nodes[(size_t)ib]) !=
				lca.lca(nodes[(size_t)ia], nodes[(size_t)ib])) ok = false;
			if (rmq.distance(nodes[(size_t)ia], nodes[(size_t)ib]) !=
				Ctree_algo::distance(nodes[(size_t)ia], nodes[(size_t)ib])) ok = false;
		}
		check(ok, "rmq: random differential vs Ctree_algo/Ctree_lca");
	}
	//deep chain
	{
		Ctree chain;
		const int n = 3000;
		tree_node *root = chain.new_root(0, "c0");
		tree_node *p = root;
		for (int i = 1; i < n; ++i) p = chain.new_child(p, i, "c");
		Ctree_rmq rmq(root);
		check(rmq.size() == (size_t)n && rmq.euler_size() == (size_t)(2 * n - 1) &&
			rmq.max_depth() == n - 1, "rmq: deep build");
		check(rmq.lca(root, p) == root && rmq.lca(p, p) == p &&
			rmq.distance(root, p) == n - 1, "rmq: deep lca/distance");
		std::vector<tree_node *> euler;
		check(rmq.euler(euler) && euler.size() == (size_t)(2 * n - 1) && euler.front() == root &&
			euler.back() == root, "rmq: deep euler");
	}
	//reject invalid
	{
		Ctree_rmq bad;
		tree_node x(1), y(2), z(3);
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		check(!bad.build(&x) && bad.empty() && bad.euler_size() == 0, "rmq: cycle rejected");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&z);
		check(!bad.build(&x) && bad.empty(), "rmq: shared rejected");
		y.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!bad.build(&x) && bad.empty(), "rmq: null child rejected");
		x.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		check(bad.build(&x) && bad.size() == 2 && bad.lca(&x, &y) == &x &&
			bad.distance(&x, &y) == 1, "rmq: rebuild valid after failures");
	}
}

static void test_iso()
{
	//metadata + flags
	{
		Ctree a, b;
		tree_node *ra = a.new_root(1, "x");
		tree_node *rb = b.new_root(1, "x");
		unsigned long long ha = 0, hb = 0;
		check(Ctree_iso::rooted_isomorphic(ra, rb) && Ctree_iso::isomorphic(ra, rb) &&
			Ctree_iso::rooted_hash(ra, ha) && Ctree_iso::rooted_hash(rb, hb) && ha == hb &&
			Ctree_iso::hash(ra, ha) && Ctree_iso::hash(rb, hb) && ha == hb,
			"iso: single identical");
		rb->value = 2;
		check(!Ctree_iso::rooted_isomorphic(ra, rb) && Ctree_iso::rooted_isomorphic(ra, rb, false) &&
			!Ctree_iso::isomorphic(ra, rb) && Ctree_iso::isomorphic(ra, rb, false, true, true),
			"iso: value flag");
		rb->value = 1;
		rb->label = "y";
		check(!Ctree_iso::rooted_isomorphic(ra, rb) && Ctree_iso::rooted_isomorphic(ra, rb, true, false) &&
			Ctree_iso::isomorphic(ra, rb, true, false, true), "iso: label flag");
		rb->label = "x";
		rb->type = 5;
		check(!Ctree_iso::rooted_isomorphic(ra, rb) &&
			Ctree_iso::rooted_isomorphic(ra, rb, true, true, false), "iso: type flag");
		rb->type = 0;
		rb->property = -5;
		check(!Ctree_iso::rooted_isomorphic(ra, rb) &&
			Ctree_iso::rooted_isomorphic(ra, rb, true, true, false), "iso: property flag");
		rb->property = 0;
		check(Ctree_iso::rooted_isomorphic(ra, rb), "iso: metadata restored");
	}
	//same shape, child order, different rootings
	{
		Ctree a, b;
		tree_node *ra = a.new_root(1, "r");
		tree_node *xa = a.new_child(ra, 2, "x");
		a.new_child(ra, 3, "y");
		a.new_child(xa, 4, "z");
		tree_node *rb = b.new_root(1, "r");
		b.new_child(rb, 3, "y");
		tree_node *xb = b.new_child(rb, 2, "x");
		b.new_child(xb, 4, "z");
		check(Ctree_iso::rooted_isomorphic(ra, rb) && Ctree_iso::isomorphic(ra, rb),
			"iso: child order ignored");
		unsigned long long ha = 0, hb = 0;
		check(Ctree_iso::hash(ra, ha) && Ctree_iso::hash(rb, hb) && ha == hb, "iso: hash child order");
		//rooted at endpoint vs middle: P3 chain vs P3 star (same unrooted path)
		Ctree chain, star;
		tree_node *c1 = chain.new_root(7, "n");
		tree_node *c2 = chain.new_child(c1, 7, "n");
		chain.new_child(c2, 7, "n");
		tree_node *s1 = star.new_root(7, "n");
		star.new_child(s1, 7, "n");
		star.new_child(s1, 7, "n");
		check(Ctree_iso::isomorphic(c1, s1) && Ctree_iso::isomorphic(s1, c1),
			"iso: path3 and star3 are both P3 unrooted");
		check(!Ctree_iso::rooted_isomorphic(c1, s1) && !Ctree_iso::rooted_isomorphic(s1, c1),
			"iso: P3 rooted endpoint vs middle differs");
		//two-center P4 vs star4; reversed P4 endpoints
		Ctree p4, p4b, st4;
		tree_node *p1 = p4.new_root(1, "a");
		tree_node *p2 = p4.new_child(p1, 2, "a");
		tree_node *p3 = p4.new_child(p2, 3, "a");
		p4.new_child(p3, 4, "a");
		tree_node *q1 = p4b.new_root(4, "a");
		tree_node *q2 = p4b.new_child(q1, 3, "a");
		tree_node *q3 = p4b.new_child(q2, 2, "a");
		p4b.new_child(q3, 1, "a");
		tree_node *t1 = st4.new_root(1, "a");
		st4.new_child(t1, 2, "a");
		st4.new_child(t1, 3, "a");
		st4.new_child(t1, 4, "a");
		check(!Ctree_iso::isomorphic(p1, t1), "iso: path4 vs star4 non-isomorphic");
		check(Ctree_iso::isomorphic(p1, q1), "iso: reversed path4 isomorphic unrooted");
		check(!Ctree_iso::rooted_isomorphic(p1, q1), "iso: reversed path4 rooted differs by values");
		check(Ctree_iso::rooted_isomorphic(p1, q1, false, true, true),
			"iso: reversed path4 rooted ignoring values");
	}
	//weird labels / boundaries
	{
		Ctree a, b;
		std::string weird;
		weird += "A";
		weird.push_back((char)0);
		weird += "\nB";
		tree_node *ra = a.new_root(LLONG_MIN, weird);
		ra->type = INT_MIN;
		ra->property = INT_MAX;
		a.new_child(ra, LLONG_MAX, odd_label_helper());
		tree_node *rb = b.new_root(LLONG_MIN, weird);
		rb->type = INT_MIN;
		rb->property = INT_MAX;
		b.new_child(rb, LLONG_MAX, odd_label_helper());
		check(Ctree_iso::isomorphic(ra, rb) && Ctree_iso::rooted_isomorphic(ra, rb),
			"iso: weird labels/boundaries");
		rb->label = "A";
		check(!Ctree_iso::isomorphic(ra, rb), "iso: NUL label distinct");
	}
	//reject invalid/null
	{
		unsigned long long out = 0x123456789abcdef0ULL;
		check(!Ctree_iso::isomorphic(nullptr, nullptr) &&
			!Ctree_iso::rooted_isomorphic(nullptr, nullptr) &&
			!Ctree_iso::rooted_hash(nullptr, out) &&
			!Ctree_iso::hash(nullptr, out) && out == 0x123456789abcdef0ULL,
			"iso: null rejected and hash out unchanged");
		tree_node x(1, "x"), y(2, "y"), z(3, "z");
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		check(!Ctree_iso::isomorphic(&x, &x) && !Ctree_iso::rooted_isomorphic(&x, &x) &&
			!Ctree_iso::hash(&x, out) && out == 0x123456789abcdef0ULL,
			"iso: cycle rejected even for same pointer");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&z);
		check(!Ctree_iso::rooted_isomorphic(&x, &x), "iso: self-loop rejected");
		z.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!Ctree_iso::rooted_isomorphic(&x, &x), "iso: null child rejected");
	}
	//random isomorphic variants + flags + hash consistency
	{
		unsigned int seed = 314159u;
		for (int iter = 0; iter < 20; ++iter)
		{
			Ctree src;
			std::vector<tree_node *> nodes;
			int n = 10 + iter;

			nodes.push_back(src.new_root((long long)iter, "R"));
			for (int i = 1; i < n; ++i)
			{
				seed = seed * 1103515245u + 12345u;
				int par = (int)((seed >> 8) % (unsigned int)i);
				seed = seed * 1103515245u + 12345u;
				tree_node *nd = src.new_child(nodes[(size_t)par], (long long)((seed >> 8) % 11) - 5,
					std::string((size_t)((seed >> 16) % 4), (char)('a' + (int)((seed >> 20) % 5))));
				nd->type = (int)((seed >> 4) % 5);
				nd->property = (int)((seed >> 12) % 7);
				nodes.push_back(nd);
			}
			Ctree variant;
			unsigned int vseed = seed ^ 0x9e3779b9u;
			check(iso_build_variant(variant, src.root(), vseed, true), "iso: random variant build");
			check(Ctree_iso::rooted_isomorphic(src.root(), variant.root()) &&
				Ctree_iso::isomorphic(src.root(), variant.root()), "iso: random isomorphic variant");
			unsigned long long h1 = 0, h2 = 0;
			check(Ctree_iso::hash(src.root(), h1) && Ctree_iso::hash(variant.root(), h2) && h1 == h2,
				"iso: random hash consistent");
			//change one metadata -> not isomorphic by default, ignored by flags
			variant.root()->value += 1;
			check(!Ctree_iso::rooted_isomorphic(src.root(), variant.root()) &&
				!Ctree_iso::isomorphic(src.root(), variant.root()), "iso: random value change breaks");
			check(Ctree_iso::rooted_isomorphic(src.root(), variant.root(), false, true, true),
				"iso: random value ignored by flag");
			variant.root()->value -= 1;
			variant.root()->label += "!";
			check(!Ctree_iso::rooted_isomorphic(src.root(), variant.root()) &&
				Ctree_iso::rooted_isomorphic(src.root(), variant.root(), true, false, true),
				"iso: random label change and flag");
		}
	}
	//deep chain + copy
	{
		Ctree chain;
		const int n = 2000;
		tree_node *root = chain.new_root(1, "c");
		tree_node *p = root;
		for (int i = 1; i < n; ++i) p = chain.new_child(p, 1, "c");
		Ctree copy(chain);
		unsigned long long h1 = 0, h2 = 0;
		check(Ctree_iso::rooted_isomorphic(chain.root(), copy.root()) &&
			Ctree_iso::isomorphic(chain.root(), copy.root()) &&
			Ctree_iso::hash(chain.root(), h1) && Ctree_iso::hash(copy.root(), h2) && h1 == h2,
			"iso: deep chain isomorphic");
		check(!Ctree_iso::isomorphic(chain.root(), chain.root()->child(0)),
			"iso: deep chain root vs suffix different sizes");
	}
}

static void test_centroid()
{
	{
		Ctree_centroid empty;
		std::vector<tree_node *> out;
		int d = -99;

		out.push_back(nullptr);
		check(empty.empty() && empty.size() == 0 && empty.root() == nullptr &&
			empty.max_centroid_depth() == -1 && empty.centroid_root() == nullptr,
			"centroid: empty state");
		check(empty.centroid_parent(nullptr) == nullptr && empty.centroid_depth(nullptr) == -1 &&
			!empty.contains(nullptr) && !empty.mark(nullptr) && !empty.centroid_ancestors(nullptr, out) &&
			out.empty(), "centroid: empty queries");
		check(!empty.nearest_marked(nullptr, d) && d == -99 && empty.marked_count() == 0 &&
			empty.validate(), "centroid: empty marks/validate");
		check(empty.build(nullptr) && empty.empty(), "centroid: build nullptr ok");
	}
	Ctree tree;
	tree_node *r, *a, *b, *c, *d, *e, *f, *g;
	build_generic(tree, r, a, b, c, d, e, f, g);
	{
		Ctree_centroid cd(r);
		std::vector<tree_node *> anc;
		int outd = -77;

		check(!cd.empty() && cd.size() == 8 && cd.root() == r && cd.centroid_root() != nullptr &&
			cd.contains(g) && !cd.contains(nullptr), "centroid: build/size/root");
		check(cd.centroid_depth(cd.centroid_root()) == 0 && cd.centroid_parent(cd.centroid_root()) == nullptr &&
			cd.centroid_depth(nullptr) == -1 && cd.centroid_parent(nullptr) == nullptr,
			"centroid: centroid root/parent");
		{
			bool ok = true;
			std::vector<tree_node *> all = tree.preorder();

			for (size_t i = 0; i < all.size(); ++i)
			{
				tree_node *n = all[i];
				int dep = cd.centroid_depth(n);

				if (dep < 0) ok = false;
				if (!cd.centroid_ancestors(n, anc) || anc.empty() || anc.back() != n) ok = false;
				if (anc.size() != (size_t)dep + 1) ok = false;
				if (anc.size() > 1 && cd.centroid_parent(n) != anc[anc.size() - 2]) ok = false;
				//ancestors' centroid parents form the chain root centroid -> own centroid
				for (size_t k = 1; k < anc.size(); ++k)
				{
					if (cd.centroid_parent(anc[k]) != anc[k - 1]) ok = false;
				}
				if (!cd.validate()) ok = false;
			}
			check(ok, "centroid: ancestors/parent/depth/validate");
		}
		check(!cd.mark(nullptr) && cd.marked_count() == 0 &&
			!cd.nearest_marked(d, outd) && outd == -77, "centroid: no marks");
		check(cd.mark(g) && cd.marked_count() == 1 && cd.mark(g) && cd.marked_count() == 1 &&
			cd.nearest_marked(g, outd) && outd == 0, "centroid: mark self");
		check(cd.nearest_marked(d, outd) && outd == Ctree_algo::distance(d, g) &&
			cd.nearest_marked(f, outd) && outd == Ctree_algo::distance(f, g) &&
			cd.nearest_marked(a, outd) && outd == Ctree_algo::distance(a, g),
			"centroid: nearest with one mark");
		check(cd.mark(a) && cd.marked_count() == 2 && cd.nearest_marked(d, outd) &&
			outd == Ctree_algo::distance(d, a) && cd.nearest_marked(f, outd) &&
			outd == Ctree_algo::distance(f, a) && cd.nearest_marked(g, outd) && outd == 0,
			"centroid: nearest with two marks");
		outd = -77;
		check(!cd.mark(nullptr) && !cd.nearest_marked(nullptr, outd) && outd == -77,
			"centroid: null mark/query rejected");
		//copy independence for marks
		Ctree_centroid copy(cd);
		Ctree_centroid assigned;
		assigned = cd;
		check(copy.marked_count() == 2 && copy.nearest_marked(f, outd) &&
			outd == Ctree_algo::distance(f, a) && assigned.nearest_marked(g, outd) && outd == 0,
			"centroid: copy marks");
		check(copy.mark(b) && copy.marked_count() == 3, "centroid: copy mark");
		check(cd.marked_count() == 2 && cd.nearest_marked(d, outd) &&
			outd == Ctree_algo::distance(d, a), "centroid: copy marks independent");
		copy.reset_marks();
		check(copy.marked_count() == 0 && !copy.nearest_marked(g, outd) &&
			cd.marked_count() == 2 && cd.nearest_marked(g, outd) && outd == 0,
			"centroid: copy reset independent");
		assigned = assigned;
		check(assigned.marked_count() == 2, "centroid: self assignment");
		cd.reset_marks();
		check(cd.marked_count() == 0 && !cd.nearest_marked(d, outd), "centroid: reset marks");
		{
			Ctree other;
			tree_node *o = other.new_root(1, "o");

			check(!cd.contains(o) && !cd.mark(o) && cd.centroid_depth(o) == -1 &&
				cd.centroid_parent(o) == nullptr && !cd.nearest_marked(o, outd) &&
				!cd.centroid_ancestors(o, anc) && anc.empty(), "centroid: unknown node");
		}
		cd.clear();
		check(cd.empty() && cd.centroid_root() == nullptr && cd.marked_count() == 0,
			"centroid: clear");
	}
	//single node
	{
		Ctree one;
		tree_node *only = one.new_root(7, "only");
		Ctree_centroid cd(only);
		int outd = -1;
		check(cd.size() == 1 && cd.centroid_root() == only && cd.centroid_depth(only) == 0 &&
			cd.centroid_parent(only) == nullptr && cd.mark(only) &&
			cd.nearest_marked(only, outd) && outd == 0 && cd.validate(),
			"centroid: single node");
	}
	//random tree: brute nearest + validate + path consistency
	{
		Ctree rnd;
		const int n = 120;
		std::vector<tree_node *> nodes;
		nodes.push_back(rnd.new_root(0, "r"));
		unsigned int seed = 20261227u;
		for (int i = 1; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			int par = (int)((seed >> 8) % (unsigned int)i);
			nodes.push_back(rnd.new_child(nodes[(size_t)par], i, "n"));
		}
		Ctree_centroid cd(rnd.root());
		check(cd.size() == (size_t)n && cd.validate(), "centroid: random build/validate");
		std::vector<int> marked;
		for (int round = 0; round < 6; ++round)
		{
			cd.reset_marks();
			marked.clear();
			{
				std::vector<char> seen(n, 0);

				for (int k = 0; k < 5 + round * 3; ++k)
				{
					seed = seed * 1103515245u + 12345u;
					int idx = (int)((seed >> 8) % (unsigned int)n);

					if (seen[(size_t)idx] == 0 && cd.mark(nodes[(size_t)idx]))
					{
						seen[(size_t)idx] = 1;
						marked.push_back(idx);
					}
				}
			}
			bool ok = cd.marked_count() == marked.size() && cd.validate();
			for (int q = 0; q < 80 && ok; ++q)
			{
				seed = seed * 1103515245u + 12345u;
				int qi = (int)((seed >> 8) % (unsigned int)n);
				int best = INT_MAX;
				int outd = -1;

				for (size_t k = 0; k < marked.size(); ++k)
				{
					int dd = Ctree_algo::distance(nodes[(size_t)qi], nodes[(size_t)marked[k]]);

					if (dd < best) best = dd;
				}
				if (!cd.nearest_marked(nodes[(size_t)qi], outd) || outd != best) ok = false;
			}
			check(ok, "centroid: random nearest vs brute");
		}
	}
	//deep chain + star
	{
		Ctree chain;
		const int n = 3000;
		tree_node *root = chain.new_root(0, "c0");
		tree_node *p = root;
		for (int i = 1; i < n; ++i) p = chain.new_child(p, i, "c");
		Ctree_centroid cd(root);
		int outd = -1;
		check(cd.size() == (size_t)n && cd.max_centroid_depth() > 0 &&
			cd.centroid_depth(p) >= 0 && cd.validate(), "centroid: deep build");
		check(cd.mark(p) && cd.nearest_marked(root, outd) && outd == n - 1,
			"centroid: deep nearest leaf");
		cd.reset_marks();
		check(cd.mark(root) && cd.nearest_marked(p, outd) && outd == n - 1,
			"centroid: deep nearest root");
		Ctree star;
		const int leaves = 2000;
		tree_node *center = star.new_root(0, "center");
		std::vector<tree_node *> ls;
		for (int i = 0; i < leaves; ++i) ls.push_back(star.new_child(center, i + 1, "l"));
		Ctree_centroid sc(center);
		check(sc.size() == (size_t)(leaves + 1) && sc.centroid_root() == center &&
			sc.centroid_depth(ls[0]) == 1 && sc.validate(), "centroid: star");
		check(sc.mark(ls[0]) && sc.nearest_marked(ls[100], outd) && outd == 2 &&
			sc.nearest_marked(center, outd) && outd == 1, "centroid: star nearest");
	}
	//reject invalid
	{
		Ctree_centroid bad;
		tree_node x(1), y(2), z(3);
		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		check(!bad.build(&x) && bad.empty() && bad.centroid_root() == nullptr,
			"centroid: cycle rejected");
		x.sub_node.clear(); y.sub_node.clear(); z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&z);
		check(!bad.build(&x) && bad.empty(), "centroid: shared rejected");
		y.sub_node.clear();
		x.sub_node.push_back(nullptr);
		check(!bad.build(&x) && bad.empty(), "centroid: null child rejected");
		x.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		{
			bool ok2 = bad.build(&x) && bad.size() == 2 && bad.validate();

			if (ok2)
			{
				ok2 = (bad.centroid_root() == &x && bad.centroid_depth(&y) == 1 &&
					bad.centroid_parent(&y) == &x) ||
					(bad.centroid_root() == &y && bad.centroid_depth(&x) == 1 &&
						bad.centroid_parent(&x) == &y);
			}
			check(ok2, "centroid: rebuild valid after failures");
		}
	}
}

template <typename Heap>
static bool meldable_sorted_equal(const Heap &heap, const std::vector<long long> &sorted)
{
	std::vector<long long> v = heap.to_vector();

	if (v.size() != heap.size() || v.size() != sorted.size()) return false;
	std::sort(v.begin(), v.end());
	return v == sorted && heap.validate();
}

template <typename Heap>
static bool meldable_drain(Heap &heap, std::vector<long long> &out)
{
	out.clear();
	while (!heap.empty())
	{
		long long v = 0;

		if (!heap.pop(v)) return false;
		out.push_back(v);
		if (!heap.validate()) return false;
	}
	{
		long long v = 12345;

		if (heap.pop(v) || v != 12345 || !heap.empty() || heap.size() != 0 || !heap.validate()) return false;
	}
	return true;
}

template <typename Heap>
static void meldable_basic(const std::string &tag)
{
	Heap h;
	long long out = -777;

	check(h.empty() && h.size() == 0 && h.validate() && h.to_vector().empty(), tag + ": empty state");
	check(!h.top(out) && out == -777 && !h.pop(out) && out == -777, tag + ": empty top/pop");
	check(h.push(5) && h.push(1) && h.push(3) && h.push(2) && h.push(4) && h.push(1),
		tag + ": push");
	check(h.size() == 6 && !h.empty() && h.validate(), tag + ": size/validate");
	check(h.top(out) && out == 1, tag + ": top min");
	check(meldable_sorted_equal(h, std::vector<long long>{1, 1, 2, 3, 4, 5}), tag + ": contents");
	check(h.pop(out) && out == 1 && h.size() == 5 && h.validate(), tag + ": pop first");
	check(h.top(out) && out == 1, tag + ": top duplicate");
	{
		std::vector<long long> drained;

		check(meldable_drain(h, drained) &&
			vec_eq(drained, std::vector<long long>{1, 2, 3, 4, 5}), tag + ": drain sorted");
	}
	check(h.push(LLONG_MAX) && h.push(LLONG_MIN) && h.push(0) && h.top(out) && out == LLONG_MIN,
		tag + ": boundary min");
	check(h.pop(out) && out == LLONG_MIN && h.top(out) && out == 0 && h.pop(out) && out == 0 &&
		h.top(out) && out == LLONG_MAX, tag + ": boundary order");
	check(h.pop(out) && out == LLONG_MAX && h.empty() && h.validate(), tag + ": boundary drained");
	h.push(7);
	h.push(7);
	h.push(7);
	check(meldable_sorted_equal(h, std::vector<long long>{7, 7, 7}), tag + ": duplicates");
	h.clear();
	check(h.empty() && h.size() == 0 && h.validate(), tag + ": clear");
	{
		std::vector<long long> drained;

		check(meldable_drain(h, drained) && drained.empty(), tag + ": drain empty");
	}
}

template <typename Heap>
static void meldable_merge_and_copy(const std::string &tag)
{
	Heap a, b;

	a.push(1);
	a.push(3);
	a.push(5);
	a.push(9);
	b.push(2);
	b.push(3);
	b.push(4);
	b.push(10);
	check(meldable_sorted_equal(a, std::vector<long long>{1, 3, 5, 9}) &&
		meldable_sorted_equal(b, std::vector<long long>{2, 3, 4, 10}), tag + ": merge setup");
	check(a.merge(b) && b.empty() && b.size() == 0 && b.validate() && a.validate(),
		tag + ": merge empties rhs");
	check(meldable_sorted_equal(a, std::vector<long long>{1, 2, 3, 3, 4, 5, 9, 10}),
		tag + ": merged contents");
	check(b.push(7) && b.size() == 1, tag + ": rhs reusable");
	{
		long long top = 0;

		check(b.top(top) && top == 7, tag + ": rhs top after reuse");
	}
	check(a.merge(b) && b.empty() && a.size() == 9 && a.validate(), tag + ": merge reused rhs");
	{
		std::vector<long long> before = a.to_vector();
		size_t before_size = a.size();

		check(a.merge(a) && a.size() == before_size && a.validate() &&
			meldable_sorted_equal(a, std::vector<long long>{1, 2, 3, 3, 4, 5, 7, 9, 10}),
			tag + ": self merge no-op");
		(void)before;
	}
	{
		Heap empty;
		std::vector<long long> before = a.to_vector();
		size_t before_size = a.size();

		check(a.merge(empty) && empty.empty() && a.size() == before_size &&
			a.validate() && a.to_vector().size() == before.size(), tag + ": merge empty rhs");
	}
	//copy / assignment independence
	{
		Heap copy(a);
		Heap assigned;

		check(b.push(8) && b.size() == 1, tag + ": rhs refill");
		assigned = b;
		check(meldable_sorted_equal(copy, std::vector<long long>{1, 2, 3, 3, 4, 5, 7, 9, 10}),
			tag + ": copy ctor");
		check(meldable_sorted_equal(assigned, std::vector<long long>{8}), tag + ": assignment");
		check(copy.push(0) && copy.size() == 10 && a.size() == 9 && a.validate(),
			tag + ": copy independent push");
		{
			long long popped = -1;

			check(copy.pop(popped) && popped == 0 && copy.size() == 9 && a.size() == 9,
				tag + ": copy pop");
		}
		assigned = assigned;
		check(assigned.size() == 1 && assigned.validate(), tag + ": self assignment");
		Heap empty_src;
		Heap empty_copy(empty_src);
		check(empty_copy.empty() && empty_copy.validate(), tag + ": empty copy");
		Heap empty_assigned;

		empty_assigned = empty_src;
		check(empty_assigned.empty() && empty_assigned.validate(), tag + ": empty assignment");
		//merge copy and original stays independent
		Heap other;

		other.push(-1);
		other.push(-2);
		check(copy.merge(other) && other.empty() && copy.validate(), tag + ": copy merge");
		check(a.validate() && a.size() == 9, tag + ": source unaffected by copy merge");
		a.clear();
		check(copy.validate() && copy.size() == 11, tag + ": copy survives source clear");
	}
}

template <typename Heap>
static void meldable_random(const std::string &tag)
{
	Heap a, b;
	std::multiset<long long> ma, mb;
	unsigned int seed = 0x12345u;
	bool ok = true;

	for (int step = 0; step < 500 && ok; ++step)
	{
		seed = seed * 1103515245u + 12345u;
		int op = (int)((seed >> 8) % 6);

		seed = seed * 1103515245u + 12345u;
		long long value = (long long)((seed >> 8) % 41) - 20;
		if (op == 0)
		{
			ok = a.push(value);
			if (ok) ma.insert(value);
		}
		else if (op == 1)
		{
			long long out = 0;

			if (ma.empty()) ok = !a.pop(out);
			else
			{
				ok = a.pop(out) && !ma.empty() && out == *ma.begin();
				if (ok) ma.erase(ma.begin());
			}
		}
		else if (op == 2)
		{
			ok = b.push(value);
			if (ok) mb.insert(value);
		}
		else if (op == 3)
		{
			long long out = 0;

			if (mb.empty()) ok = !b.pop(out);
			else
			{
				ok = b.pop(out) && !mb.empty() && out == *mb.begin();
				if (ok) mb.erase(mb.begin());
			}
		}
		else if (op == 4)
		{
			if ((seed & 16) != 0)
			{
				ok = a.merge(b);
				for (std::multiset<long long>::const_iterator it = mb.begin(); it != mb.end(); ++it)
					ma.insert(*it);
				mb.clear();
				ok = ok && b.empty() && b.size() == 0;
			}
			else
			{
				ok = b.merge(a);
				for (std::multiset<long long>::const_iterator it = ma.begin(); it != ma.end(); ++it)
					mb.insert(*it);
				ma.clear();
				ok = ok && a.empty() && a.size() == 0;
			}
		}
		else
		{
			long long out = 0;
			bool want = !ma.empty();

			ok = a.top(out) == want && (!want || out == *ma.begin());
			want = !mb.empty();
			ok = ok && b.top(out) == want && (!want || out == *mb.begin());
		}
		if (!ok) break;
		ok = a.validate() && b.validate() && a.size() == ma.size() && b.size() == mb.size();
		if (step % 40 == 0)
		{
			std::vector<long long> va = a.to_vector();
			std::vector<long long> vb = b.to_vector();

			std::sort(va.begin(), va.end());
			std::sort(vb.begin(), vb.end());
			ok = ok && va == std::vector<long long>(ma.begin(), ma.end()) &&
				vb == std::vector<long long>(mb.begin(), mb.end());
		}
	}
	check(ok, tag + ": random model differential");
	{
		std::vector<long long> sa(ma.begin(), ma.end());
		std::vector<long long> sb(mb.begin(), mb.end());
		std::vector<long long> da, db;

		check(meldable_drain(a, da) && da == sa, tag + ": random drain a");
		check(meldable_drain(b, db) && db == sb, tag + ": random drain b");
	}
}

static void test_meldable()
{
	meldable_basic<Ctree_leftist>("leftist");
	meldable_basic<Ctree_skew>("skew");
	meldable_merge_and_copy<Ctree_leftist>("leftist");
	meldable_merge_and_copy<Ctree_skew>("skew");
	meldable_random<Ctree_leftist>("leftist");
	meldable_random<Ctree_skew>("skew");
	//large / adversarial shapes: ascending insertion and many merges
	{
		Ctree_leftist lh;
		Ctree_skew sh;
		const int n = 8000;
		bool ok = true;

		for (int i = 0; i < n; ++i)
		{
			ok = ok && lh.push(i) && sh.push(i);
		}
		check(ok && lh.size() == (size_t)n && sh.size() == (size_t)n &&
			lh.validate() && sh.validate(), "meldable: ascending insert");
		{
			std::vector<long long> lv = lh.to_vector();
			std::vector<long long> sv = sh.to_vector();

			std::sort(lv.begin(), lv.end());
			std::sort(sv.begin(), sv.end());
			ok = lv.size() == (size_t)n && sv.size() == (size_t)n;
			for (int i = 0; i < n && ok; ++i)
			{
				if (lv[(size_t)i] != i || sv[(size_t)i] != i) ok = false;
			}
			check(ok, "meldable: ascending contents");
		}
		//merge two large heaps then drain in order
		{
			Ctree_leftist la, lb;
			Ctree_skew sa, sb;

			for (int i = 0; i < n; i += 2)
			{
				la.push(i);
				sa.push(i);
				lb.push(i + 1);
				sb.push(i + 1);
			}
			check(la.merge(lb) && lb.empty() && sa.merge(sb) && sb.empty() &&
				la.size() == (size_t)n && sa.size() == (size_t)n &&
				la.validate() && sa.validate(), "meldable: large merge");
			ok = true;
			for (int i = 0; i < n && ok; ++i)
			{
				long long x = 0, y = 0;

				if (!la.pop(x) || !sa.pop(y) || x != i || y != i) ok = false;
			}
			check(ok && la.empty() && sa.empty() && la.validate() && sa.validate(),
				"meldable: large merged drain sorted");
		}
		//copy large heaps must not overflow the stack
		{
			Ctree_leftist lcopy(lh);
			Ctree_skew scopy(sh);

			check(lcopy.size() == (size_t)n && scopy.size() == (size_t)n &&
				lcopy.validate() && scopy.validate(), "meldable: large copy");
			lh.clear();
			sh.clear();
			check(lh.empty() && sh.empty() && lcopy.size() == (size_t)n &&
				scopy.size() == (size_t)n, "meldable: clear + copy independent");
		}
	}
}

static void test_heap()
{
	Ctree_heap minh;
	long long out = 0;

	check(minh.empty() && minh.size() == 0 && minh.is_min() && minh.validate(), "heap: empty min");
	check(!minh.top(out) && !minh.pop(out), "heap: empty top/pop");
	long long vals[] = {5, 1, 3, 1, 4, 2};
	for (int i = 0; i < 6; ++i) minh.push(vals[i]);
	check(minh.size() == 6 && minh.validate() && minh.top(out) && out == 1, "heap: min top");
	{
		std::vector<long long> popped;
		while (minh.pop(out)) popped.push_back(out);
		check(vec_eq(popped, std::vector<long long>{1, 1, 2, 3, 4, 5}), "heap: min pop order");
		check(minh.empty(), "heap: emptied");
	}
	Ctree_heap maxh(false);
	for (int i = 0; i < 6; ++i) maxh.push(vals[i]);
	check(!maxh.is_min() && maxh.validate() && maxh.top(out) && out == 5, "heap: max top");
	{
		std::vector<long long> popped;
		while (maxh.pop(out)) popped.push_back(out);
		check(vec_eq(popped, std::vector<long long>{5, 4, 3, 2, 1, 1}), "heap: max pop order");
	}
	{
		Ctree_heap built(true);
		built.build(std::vector<long long>{9, 4, 7, 1, 8, 2, 6, 3, 5});
		check(built.size() == 9 && built.validate() && built.top(out) && out == 1, "heap: build");
		std::vector<long long> popped;
		while (built.pop(out)) popped.push_back(out);
		check(vec_eq(popped, std::vector<long long>{1, 2, 3, 4, 5, 6, 7, 8, 9}), "heap: build pop order");
		built.build(std::vector<long long>());
		check(built.empty() && built.validate(), "heap: build empty");
	}
	{
		std::vector<long long> asc = Ctree_heap::heap_sort(std::vector<long long>{5, 1, 4, 2, 8, 0, 3, 1});
		std::vector<long long> desc = Ctree_heap::heap_sort(std::vector<long long>{5, 1, 4, 2, 8, 0, 3, 1}, false);
		check(vec_eq(asc, std::vector<long long>{0, 1, 1, 2, 3, 4, 5, 8}), "heap: heap_sort ascending");
		check(vec_eq(desc, std::vector<long long>{8, 5, 4, 3, 2, 1, 1, 0}), "heap: heap_sort descending");
		check(Ctree_heap::heap_sort(std::vector<long long>()).empty(), "heap: heap_sort empty");
	}
	//random differential: min-heap equals sorted multiset
	{
		Ctree_heap rnd;
		std::vector<long long> all;
		unsigned int seed = 246813579u;
		for (int step = 0; step < 500; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			if ((seed >> 8) % 2 == 0 || all.empty())
			{
				long long v = (long long)((seed >> 8) % 1000) - 500;
				rnd.push(v);
				all.push_back(v);
			}
			else
			{
				long long got;
				bool ok = rnd.pop(got);
				std::sort(all.begin(), all.end());
				bool exp = !all.empty() && got == all[0];
				if (exp) all.erase(all.begin());
				check(ok == exp, "heap: random pop");
			}
			if (step % 50 == 0) check(rnd.validate(), "heap: random validate");
		}
		std::sort(all.begin(), all.end());
		std::vector<long long> got;
		long long v;
		while (rnd.pop(v)) got.push_back(v);
		check(got == all, "heap: random drain");
	}
}

static void test_trie()
{
	Ctree_trie tr;

	check(tr.count() == 0 && tr.size() == 0 && tr.node_count() == 1, "trie: empty");
	check(tr.starts_with(""), "trie: root starts_with empty");
	check(!tr.contains("") && !tr.erase(""), "trie: empty word absent");
	check(tr.insert("app") && tr.insert("apple") && tr.insert("ape"), "trie: insert words");
	check(!tr.insert("app") && !tr.insert("apple"), "trie: duplicate insert false");
	check(tr.insert(""), "trie: insert empty word");
	check(tr.count() == 4 && tr.size() == 4, "trie: count");
	check(tr.contains("app") && tr.contains("apple") && tr.contains("ape") && tr.contains("") &&
		!tr.contains("ap") && !tr.contains("apples") && !tr.contains("b"), "trie: contains");
	check(tr.starts_with("ap") && tr.starts_with("app") && tr.starts_with("appl") &&
		tr.starts_with("") && !tr.starts_with("b") && !tr.starts_with("apples"), "trie: starts_with");
	check(tr.node_count() == 7, "trie: node count initial");//root,a,p,p,l,e + e? root,a,p,p(p),l,e; ape e; total root,a,p,p,e,l =6? see below
	{
		std::vector<std::string> words;
		tr.collect("", words);
		std::vector<std::string> expect;
		expect.push_back("");
		expect.push_back("ape");
		expect.push_back("app");
		expect.push_back("apple");
		check(words == expect, "trie: collect sorted");
		words.clear();
		tr.collect("ap", words);
		expect.clear();
		expect.push_back("ape");
		expect.push_back("app");
		expect.push_back("apple");
		check(words == expect, "trie: collect prefix");
		words.clear();
		tr.collect("zzz", words);
		check(words.empty(), "trie: collect missing prefix");
	}
	check(tr.erase("apple") && !tr.erase("apple") && tr.count() == 3, "trie: erase leaf word");
	check(!tr.contains("apple") && tr.contains("app") && tr.contains("ape") && tr.starts_with("app"),
		"trie: after erase");
	check(tr.erase("app") && tr.erase("ape") && tr.erase("") && tr.count() == 0, "trie: erase rest");
	check(tr.node_count() == 1, "trie: pruning back to root");
	check(tr.insert("x") && tr.count() == 1 && tr.node_count() == 2, "trie: reuse after prune");
	//shared prefix and long word (iterative free/collect)
	{
		Ctree_trie deep;
		std::string longword(8000, 'a');
		check(deep.insert(longword), "trie: long insert");
		check(deep.contains(longword) && deep.starts_with(longword), "trie: long contains");
		check(deep.node_count() == 8001, "trie: long node count");
		std::vector<std::string> words;
		deep.collect("", words);
		check(words.size() == 1 && words[0] == longword, "trie: long collect");
		check(deep.erase(longword) && deep.count() == 0 && deep.node_count() == 1, "trie: long erase");
		deep.clear();
	}
	tr.clear();
	check(tr.count() == 0 && tr.node_count() == 1, "trie: clear");
	//deep copy / assignment
	{
		Ctree_trie src;
		src.insert("cat");
		src.insert("car");
		src.insert("");
		Ctree_trie copy(src);
		Ctree_trie assigned;
		assigned = src;
		std::vector<std::string> w1, w2;
		copy.collect("", w1);
		assigned.collect("", w2);
		check(copy.count() == 3 && copy.node_count() == src.node_count() &&
			copy.contains("cat") && copy.starts_with("ca") && w1 == w2, "trie: copy ctor");
		check(assigned.count() == 3 && assigned.contains("car"), "trie: assignment");
		copy.erase("cat");
		copy.insert("dog");
		check(src.contains("cat") && !src.contains("dog") && src.count() == 3 &&
			copy.count() == 3 && copy.node_count() == 7, "trie: copy independent");
		assigned = assigned;
		check(assigned.count() == 3 && assigned.contains("cat"), "trie: self assignment");
	}
}

static void test_segment()
{
	Ctree_segment seg;
	long long out = -777;

	check(seg.empty() && seg.size() == 0, "seg: empty");
	check(!seg.range_sum(0, 0, out) && out == -777 && !seg.point_set(0, 1), "seg: empty queries");
	seg.build(std::vector<long long>{1, 2, 3, 4, 5});
	check(seg.size() == 5 && !seg.empty(), "seg: build size");
	check(seg.range_sum(0, 4, out) && out == 15, "seg: full sum");
	check(seg.range_sum(1, 3, out) && out == 9, "seg: range sum");
	check(seg.range_sum(2, 2, out) && out == 3, "seg: point sum");
	check(seg.range_min(0, 4, out) && out == 1 && seg.range_max(0, 4, out) && out == 5, "seg: min/max");
	check(seg.range_min(1, 3, out) && out == 2 && seg.range_max(1, 3, out) && out == 4,
		"seg: sub min/max");
	check(seg.value_at(2, out) && out == 3, "seg: value_at");
	check(seg.point_set(2, 10) && seg.range_sum(0, 4, out) && out == 22, "seg: point set");
	check(seg.point_add(1, 5) && seg.range_sum(0, 4, out) && out == 27, "seg: point add");
	check(seg.range_add(0, 2, 2) && seg.range_sum(0, 4, out) && out == 33, "seg: range add");
	check(seg.range_sum(0, 0, out) && out == 3 && seg.range_sum(1, 1, out) && out == 9 &&
		seg.range_sum(2, 2, out) && out == 12 && seg.range_sum(3, 3, out) && out == 4 &&
		seg.range_sum(4, 4, out) && out == 5, "seg: range add propagated");
	check(seg.range_min(0, 4, out) && out == 3 && seg.range_max(0, 4, out) && out == 12,
		"seg: lazy min/max");
	//invalid ranges / indices do not write out
	out = -555;
	check(!seg.range_sum(3, 1, out) && out == -555 && !seg.range_sum(-1, 2, out) &&
		!seg.range_sum(0, 5, out) && !seg.range_min(0, 9, out) && !seg.range_max(5, 5, out) &&
		!seg.point_set(-1, 0) && !seg.point_set(5, 0) && !seg.point_add(5, 1) &&
		!seg.range_add(0, 5, 1) && !seg.value_at(5, out) && out == -555, "seg: invalid inputs");
	check(seg.range_min(3, 4, out) && out == 4 && seg.range_max(3, 4, out) && out == 5,
		"seg: untouched suffix");
	seg.build(std::vector<long long>());
	check(seg.empty(), "seg: build empty clears");
	seg.build(std::vector<long long>{-5});
	check(seg.range_sum(0, 0, out) && out == -5 && seg.range_min(0, 0, out) && out == -5 &&
		seg.range_max(0, 0, out) && out == -5, "seg: negative single");
	seg.range_add(0, 0, 3);
	check(seg.range_sum(0, 0, out) && out == -2, "seg: single range add");
	//random differential against brute force
	{
		Ctree_segment rnd;
		std::vector<long long> a(37);
		unsigned int seed = 13579u;
		for (size_t i = 0; i < a.size(); ++i)
		{
			seed = seed * 1103515245u + 12345u;
			a[i] = (long long)((seed >> 8) % 100) - 50;
		}
		rnd.build(a);
		for (int step = 0; step < 900; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int l = (int)((seed >> 8) % (unsigned int)a.size());
			seed = seed * 1103515245u + 12345u;
			int r = (int)((seed >> 8) % (unsigned int)a.size());
			if (l > r) std::swap(l, r);
			seed = seed * 1103515245u + 12345u;
			int op = (int)((seed >> 8) % 3);
			seed = seed * 1103515245u + 12345u;
			long long delta = (long long)((seed >> 8) % 21) - 10;
			if (op == 0)
			{
				check(rnd.range_add(l, r, delta), "seg: random range_add");
				for (int i = l; i <= r; ++i) a[(size_t)i] += delta;
			}
			else if (op == 1)
			{
				check(rnd.point_set(l, delta), "seg: random point_set");
				a[(size_t)l] = delta;
			}
			else
			{
				long long s = 0, lo = LLONG_MAX, hi = LLONG_MIN;
				for (int i = l; i <= r; ++i)
				{
					s += a[(size_t)i];
					if (a[(size_t)i] < lo) lo = a[(size_t)i];
					if (a[(size_t)i] > hi) hi = a[(size_t)i];
				}
				long long got = 0;
				bool ok = rnd.range_sum(l, r, got) && got == s;
				ok = ok && rnd.range_min(l, r, got) && got == lo;
				ok = ok && rnd.range_max(l, r, got) && got == hi;
				check(ok, "seg: random query");
			}
		}
	}
}

static void test_fenwick()
{
	Ctree_fenwick fw;
	long long out = -123;

	check(fw.empty() && fw.size() == 0, "fenwick: empty");
	check(!fw.prefix_sum(0, out) && out == -123 && !fw.range_sum(0, 0, out), "fenwick: empty queries");
	fw.build(std::vector<long long>{3, 1, 4, 1, 5, 9, 2, 6});
	check(fw.size() == 8 && !fw.empty(), "fenwick: build");
	check(fw.prefix_sum(0, out) && out == 3 && fw.prefix_sum(7, out) && out == 31, "fenwick: prefix");
	check(fw.range_sum(2, 5, out) && out == 19 && fw.range_sum(0, 0, out) && out == 3 &&
		fw.range_sum(7, 7, out) && out == 6, "fenwick: range");
	check(fw.add(3, 10) && fw.prefix_sum(7, out) && out == 41 && fw.range_sum(3, 3, out) && out == 11,
		"fenwick: add");
	out = -321;
	check(!fw.prefix_sum(-1, out) && out == -321 && !fw.prefix_sum(8, out) && out == -321 &&
		!fw.range_sum(-1, 2, out) && out == -321 && !fw.range_sum(0, 8, out) && out == -321 &&
		!fw.range_sum(5, 2, out) && out == -321 && !fw.add(-1, 1) && !fw.add(8, 1),
		"fenwick: invalid index/range");
	//lower_bound on non-negative data
	{
		Ctree_fenwick lb;
		lb.build(std::vector<long long>{2, 0, 3, 1});
		check(lb.lower_bound(-1) == -1 && lb.lower_bound(0) == -1, "fenwick: lower_bound invalid target");
		check(lb.lower_bound(1) == 0 && lb.lower_bound(2) == 0, "fenwick: lower_bound first");
		check(lb.lower_bound(3) == 2 && lb.lower_bound(5) == 2, "fenwick: lower_bound middle");
		check(lb.lower_bound(6) == 3 && lb.lower_bound(7) == -1, "fenwick: lower_bound end");
	}
	fw.reset(3);
	check(fw.size() == 3 && fw.prefix_sum(2, out) && out == 0, "fenwick: reset zeros");
	check(fw.add(2, 7) && fw.prefix_sum(2, out) && out == 7, "fenwick: add after reset");
	fw.clear();
	check(fw.empty(), "fenwick: clear");
	fw.reset(0);
	check(fw.empty(), "fenwick: reset 0");
	//random differential
	{
		Ctree_fenwick rnd;
		std::vector<long long> a(41, 0);
		unsigned int seed = 97531u;
		rnd.build(a);
		for (int step = 0; step < 800; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int idx = (int)((seed >> 8) % (unsigned int)a.size());
			seed = seed * 1103515245u + 12345u;
			long long delta = (long long)((seed >> 8) % 21) - 10;
			check(rnd.add(idx, delta), "fenwick: random add");
			a[(size_t)idx] += delta;
			seed = seed * 1103515245u + 12345u;
			int l = (int)((seed >> 8) % (unsigned int)a.size());
			seed = seed * 1103515245u + 12345u;
			int r = (int)((seed >> 8) % (unsigned int)a.size());
			if (l > r) std::swap(l, r);
			long long s = 0;
			for (int i = l; i <= r; ++i) s += a[(size_t)i];
			long long got = 0;
			check(rnd.range_sum(l, r, got) && got == s, "fenwick: random range");
		}
	}
}

static void test_union_find()
{
	Ctree_union_find uf;

	check(uf.size() == 0 && uf.count() == 0 && !uf.valid(0), "uf: empty");
	check(uf.find(0) == -1 && !uf.unite(0, 1) && !uf.connected(0, 1) && uf.component_size(0) == -1,
		"uf: empty invalid");
	check(uf.init(5) && uf.size() == 5 && uf.count() == 5, "uf: init");
	check(uf.find(0) == 0 && uf.find(4) == 4 && uf.component_size(4) == 1, "uf: find singleton");
	check(uf.unite(0, 1) && uf.connected(0, 1) && uf.connected(1, 0), "uf: unite");
	check(!uf.unite(1, 0) && !uf.unite(0, 0), "uf: duplicate unite false");
	check(uf.count() == 4 && uf.component_size(0) == 2 && uf.component_size(1) == 2, "uf: size/count");
	check(uf.unite(2, 3) && uf.unite(3, 4), "uf: chain unite");
	check(uf.component_size(4) == 3 && uf.count() == 2 && uf.connected(2, 4), "uf: component size");
	check(uf.find(-1) == -1 && uf.find(5) == -1 && !uf.unite(-1, 0) && !uf.unite(0, 5) &&
		!uf.connected(0, 5) && uf.component_size(9) == -1, "uf: invalid indices");
	check(uf.init(0) && uf.size() == 0 && uf.count() == 0, "uf: init 0");
	check(!uf.init(-3), "uf: negative init false");
	check(uf.init(3) && uf.count() == 3, "uf: re-init");
	uf.clear();
	check(uf.size() == 0 && uf.count() == 0 && uf.find(0) == -1, "uf: clear");
	//random differential against brute connectivity
	{
		Ctree_union_find rnd;
		const int n = 30;
		std::vector<int> comp(n);
		for (int i = 0; i < n; ++i) comp[(size_t)i] = i;
		rnd.init(n);
		unsigned int seed = 86420u;
		for (int step = 0; step < 600; ++step)
		{
			seed = seed * 1103515245u + 12345u;
			int a = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int b = (int)((seed >> 8) % (unsigned int)n);
			int ca = comp[(size_t)a], cb = comp[(size_t)b];
			check(rnd.unite(a, b) == (ca != cb), "uf: random unite");
			if (ca != cb)
			{
				for (int i = 0; i < n; ++i) if (comp[(size_t)i] == cb) comp[(size_t)i] = ca;
			}
			seed = seed * 1103515245u + 12345u;
			int x = (int)((seed >> 8) % (unsigned int)n);
			seed = seed * 1103515245u + 12345u;
			int y = (int)((seed >> 8) % (unsigned int)n);
			check(rnd.connected(x, y) == (comp[(size_t)x] == comp[(size_t)y]), "uf: random connected");
			if (step % 50 == 0)
			{
				std::map<int, int> sizes;
				for (int i = 0; i < n; ++i) sizes[comp[(size_t)i]]++;
				bool ok = rnd.count() == (int)sizes.size();
				for (std::map<int, int>::iterator it = sizes.begin(); it != sizes.end() && ok; ++it)
				{
					check(rnd.find(it->first) >= 0 && rnd.component_size(it->first) == it->second,
						"uf: random component size");
				}
				check(ok, "uf: random component count");
			}
		}
	}
}

int main()
{
	test_legacy_node_api();
	test_core_ctree();
	test_generic_algorithms();
	test_binary_algorithms();
	test_deep_tree();
	test_bst();
	test_avl();
	test_rb();
	test_btree();
	test_bplus();
	test_treap();
	test_splay();
	test_lca();
	test_hld();
	test_lct();
	test_codec();
	test_tree_db();
	test_rmq();
	test_iso();
	test_centroid();
	test_meldable();
	test_heap();
	test_trie();
	test_segment();
	test_fenwick();
	test_union_find();
	std::printf("TREE_ALGO pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
