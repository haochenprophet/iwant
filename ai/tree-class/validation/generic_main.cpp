// Generic tree algorithm validation (round G3+): traversal/visitors, predicates,
// weights, transform and filtered cloning over arbitrary payloads.
#include "tree.h"
#include "tree_generic.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace n_tree_payload;
using namespace n_tree_generic;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *name)
{
	if (ok) ++g_pass;
	else
	{
		++g_fail;
		std::printf("FAIL: %s\n", name);
	}
}

// ---- payload descriptions --------------------------------------------------
static std::string describe(const tree_payload &p)
{
	if (p.kind() == TreePayloadKind::integer) return "i:" + std::to_string(p.int_value());
	if (p.kind() == TreePayloadKind::string) return "s:" + p.string_value();
	if (p.kind() == TreePayloadKind::boolean) return p.bool_value() ? "b:1" : "b:0";
	if (p.kind() == TreePayloadKind::udata && p.is_numeric()) return "u:" + std::to_string(p.as_int());
	return p.format();
}

static std::string describe_node(const tree_node *n)
{
	if (!n->payload.is_none()) return describe(n->payload);
	return "i:" + std::to_string(n->value);
}

// ---- custom payload type: Point --------------------------------------------
struct Point
{
	int x;
	int y;
};

static int g_clone_calls = 0;
static int g_destroy_calls = 0;

static int point_cmp(const void *a, size_t as, const void *b, size_t bs)
{
	const Point *pa = (const Point *)a;
	const Point *pb = (const Point *)b;

	(void)as;
	(void)bs;
	if (pa->x != pb->x) return pa->x < pb->x ? -1 : 1;
	if (pa->y != pb->y) return pa->y < pb->y ? -1 : 1;
	return 0;
}

static bool point_eq(const void *a, size_t as, const void *b, size_t bs)
{
	return point_cmp(a, as, b, bs) == 0;
}

static unsigned long long point_hash(const void *a, size_t as)
{
	const Point *p = (const Point *)a;

	(void)as;
	return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x, (unsigned long long)(unsigned int)p->y);
}

static void *point_clone(const void *a, size_t as)
{
	const Point *p = (const Point *)a;
	Point *c = new Point();

	(void)as;
	++g_clone_calls;
	c->x = p->x;
	c->y = p->y;
	return c;
}

static void point_destroy(void *a, size_t as)
{
	(void)as;
	++g_destroy_calls;
	delete (Point *)a;
}

static bool gpoint_to_text(const void *a, size_t as, std::string &out)
{
	const Point *p = (const Point *)a;
	char buf[64];
	int n;

	if (as != sizeof(Point) || p == nullptr) return false;
	n = std::snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
	if (n <= 0) return false;
	out.assign(buf, (size_t)n);
	return true;
}

static bool gpoint_from_text(const std::string &text, void **out, size_t &out_size)
{
	int x = 0;
	int y = 0;

	if (std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2) return false;
	{
		Point *p = new Point();

		p->x = x;
		p->y = y;
		*out = p;
		out_size = sizeof(Point);
	}
	return true;
}

static const tree_payload_ops point_ops = {
	"gpoint", point_cmp, point_eq, point_hash, gpoint_to_text, gpoint_from_text, point_clone, point_destroy
};

static const tree_payload_ops point_no_text_ops = {
	"gpoint_notext", point_cmp, point_eq, point_hash, nullptr, nullptr, point_clone, point_destroy
};

// ---- traversal callback contexts -------------------------------------------
struct CollectCtx
{
	std::vector<std::string> order;
	std::vector<int> depths;
	std::vector<const tree_node *> parents;
	std::vector<size_t> indexes;
	int stop_at;
	int skip_value;
	int return_invalid_at;
	int visited;
	int skip_calls;
	CollectCtx() : stop_at(-1), skip_value(-1), return_invalid_at(-1), visited(0), skip_calls(0) {}
};

static int collect_visit(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	CollectCtx *c = (CollectCtx *)vctx;

	++c->visited;
	c->order.push_back(describe_node(node));
	c->depths.push_back(depth);
	c->parents.push_back(parent);
	c->indexes.push_back(index);
	if (c->return_invalid_at == c->visited) return 99;
	if (c->stop_at == c->visited) return tree_visit_stop;
	if (c->skip_value >= 0 && node->payload.kind() == TreePayloadKind::integer &&
		node->payload.int_value() == c->skip_value)
	{
		++c->skip_calls;
		return tree_visit_skip;
	}
	return tree_visit_continue;
}

static std::vector<std::string> split(const char *text)
{
	std::vector<std::string> out;
	std::string cur;
	const char *p;

	for (p = text; *p != '\0'; ++p)
	{
		if (*p == ',')
		{
			out.push_back(cur);
			cur.clear();
		}
		else cur.push_back(*p);
	}
	if (!cur.empty()) out.push_back(cur);
	return out;
}

static bool same_order(const CollectCtx &c, const char *csv)
{
	return c.order == split(csv);
}

static void test_orders_and_stats()
{
	// arbitrary-degree tree: 1 -> [2(->3,4), x(->5)]
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(1));
	tree_node *a = t.new_child(r, tree_payload::make_int(2));
	tree_node *b = t.new_child(r, tree_payload::make_string("x"));
	tree_node *c = t.new_child(a, tree_payload::make_int(3));
	tree_node *d = t.new_child(a, tree_payload::make_int(4));
	tree_node *e = t.new_child(b, tree_payload::make_int(5));
	CollectCtx pre;
	CollectCtx post;
	CollectCtx level;
	CollectCtx pre_legacy;
	tree_walk_stats st;

	check(Ctree_generic::walk(r, tree_preorder, collect_visit, &pre, &st) == tree_visit_continue,
		"preorder return");
	check(same_order(pre, "i:1,i:2,i:3,i:4,s:x,i:5"), "preorder order");
	check(st.visited == 6 && st.entered == 6 && st.left == 0 && st.skipped == 0 &&
		st.repeated == 0 && st.max_depth == 2 && !st.stopped && !st.invalid, "preorder stats");
	check(pre.depths == std::vector<int>({ 0, 1, 2, 2, 1, 2 }), "preorder depths");
	check(pre.parents[0] == nullptr && pre.parents[1] == r && pre.parents[2] == a &&
		pre.parents[3] == a && pre.parents[4] == r && pre.parents[5] == b, "preorder parents");
	check(pre.indexes == std::vector<size_t>({ 0, 0, 0, 1, 1, 0 }), "preorder child indexes");

	check(Ctree_generic::walk(r, tree_postorder, collect_visit, &post, &st) == tree_visit_continue,
		"postorder return");
	check(same_order(post, "i:3,i:4,i:2,i:5,s:x,i:1"), "postorder order");
	check(st.visited == 6 && st.max_depth == 2, "postorder stats");

	check(Ctree_generic::walk(r, tree_level_order, collect_visit, &level, &st) == tree_visit_continue,
		"level return");
	check(same_order(level, "i:1,i:2,s:x,i:3,i:4,i:5"), "level order");
	check(level.depths == std::vector<int>({ 0, 1, 1, 2, 2, 2 }), "level depths");

	// Ctree forest overload + legacy fallback
	Ctree legacy;
	tree_node *lr = legacy.new_root(10);
	tree_node *lc = legacy.new_child(lr, 20);
	check(Ctree_generic::walk(legacy, tree_preorder, collect_visit, &pre_legacy, &st) == tree_visit_continue,
		"legacy forest return");
	check(same_order(pre_legacy, "i:10,i:20"), "legacy fallback order");
	check(Ctree_generic::value_of(lr) == tree_payload::make_int(10), "value_of legacy");
	check(Ctree_generic::value_of(lc) == tree_payload::make_int(20), "value_of legacy child");
	(void)c;
	(void)d;
	(void)e;

	// binary tree for inorder
	Ctree bin;
	tree_node *b1 = bin.new_root(tree_payload::make_int(1));
	tree_node *b2 = bin.new_child(b1, tree_payload::make_int(2));
	tree_node *b3 = bin.new_child(b1, tree_payload::make_int(3));
	tree_node *b4 = bin.new_child(b2, tree_payload::make_int(4));
	tree_node *b5 = bin.new_child(b2, tree_payload::make_int(5));
	tree_node *b6 = bin.new_child(b3, tree_payload::make_int(6));
	tree_node *b7 = bin.new_child(b3, tree_payload::make_int(7));
	CollectCtx ino;

	check(Ctree_generic::walk(b1, tree_inorder, collect_visit, &ino, &st) == tree_visit_continue,
		"inorder return");
	check(same_order(ino, "i:4,i:2,i:5,i:1,i:6,i:3,i:7"), "inorder order");
	check(st.visited == 7 && st.max_depth == 2 && !st.invalid, "inorder stats");
	(void)b4;
	(void)b5;
	(void)b6;
	(void)b7;

	// cross-check against legacy Ctree_algo traversals
	{
		std::vector<tree_node *> pa;
		std::vector<tree_node *> po;
		std::vector<tree_node *> lo;
		size_t i;
		bool same = true;

		Ctree_algo::preorder(r, pa);
		Ctree_algo::postorder(r, po);
		Ctree_algo::level_order(r, lo);
		if (pa.size() != pre.order.size() || po.size() != post.order.size() || lo.size() != level.order.size())
		{
			same = false;
		}
		else
		{
			for (i = 0; i < pa.size(); ++i)
			{
				if (describe_node(pa[i]) != pre.order[i]) same = false;
				if (describe_node(po[i]) != post.order[i]) same = false;
				if (describe_node(lo[i]) != level.order[i]) same = false;
			}
		}
		check(same, "walk matches Ctree_algo orders");
	}
	check(Ctree_generic::walk(nullptr, tree_preorder, collect_visit, &pre, &st) == tree_visit_continue &&
		st.visited == 0 && st.max_depth == -1, "null root walk");
}

static void test_skip_stop_invalid()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(1));
	tree_node *a = t.new_child(r, tree_payload::make_int(2));
	tree_node *b = t.new_child(r, tree_payload::make_int(3));
	tree_node *c = t.new_child(a, tree_payload::make_int(4));
	tree_node *d = t.new_child(a, tree_payload::make_int(5));
	tree_node *e = t.new_child(b, tree_payload::make_int(6));
	CollectCtx ctx;
	tree_walk_stats st;

	// preorder skip node 2 => descendants 4,5 skipped
	ctx.skip_value = 2;
	check(Ctree_generic::walk(r, tree_preorder, collect_visit, &ctx, &st) == tree_visit_continue,
		"preorder skip return");
	check(same_order(ctx, "i:1,i:2,i:3,i:6") && st.visited == 4 && st.entered == 4 &&
		st.skipped == 1 && st.max_depth == 2, "preorder skip result/stats");

	// postorder skip is treated as continue (children already visited)
	ctx = CollectCtx();
	ctx.skip_value = 2;
	check(Ctree_generic::walk(r, tree_postorder, collect_visit, &ctx, &st) == tree_visit_continue,
		"postorder skip return");
	check(same_order(ctx, "i:4,i:5,i:2,i:6,i:3,i:1") && st.skipped == 0, "postorder skip ignored");

	// level skip node 2 => 4,5 not visited
	ctx = CollectCtx();
	ctx.skip_value = 2;
	check(Ctree_generic::walk(r, tree_level_order, collect_visit, &ctx, &st) == tree_visit_continue,
		"level skip return");
	check(same_order(ctx, "i:1,i:2,i:3,i:6") && st.skipped == 1 && st.visited == 4, "level skip result");

	// inorder skip on binary: skip node 2's right subtree (5)
	{
		Ctree bin;
		tree_node *b1 = bin.new_root(tree_payload::make_int(1));
		tree_node *b2 = bin.new_child(b1, tree_payload::make_int(2));
		tree_node *b3 = bin.new_child(b1, tree_payload::make_int(3));
		tree_node *b4 = bin.new_child(b2, tree_payload::make_int(4));
		tree_node *b5 = bin.new_child(b2, tree_payload::make_int(5));
		tree_node *b6 = bin.new_child(b3, tree_payload::make_int(6));
		CollectCtx ictx;

		ictx.skip_value = 2;
		check(Ctree_generic::walk(b1, tree_inorder, collect_visit, &ictx, &st) == tree_visit_continue,
			"inorder skip return");
		check(same_order(ictx, "i:4,i:2,i:1,i:6,i:3") && st.skipped == 1, "inorder skip right subtree");
		(void)b4;
		(void)b5;
		(void)b6;
	}

	// stop at 3rd visit
	ctx = CollectCtx();
	ctx.stop_at = 3;
	check(Ctree_generic::walk(r, tree_preorder, collect_visit, &ctx, &st) == tree_visit_stop,
		"stop return");
	check(same_order(ctx, "i:1,i:2,i:4") && st.stopped && !st.invalid && st.visited == 3, "stop result");

	// invalid callback return
	ctx = CollectCtx();
	ctx.return_invalid_at = 2;
	check(Ctree_generic::walk(r, tree_preorder, collect_visit, &ctx, &st) == tree_walk_invalid,
		"invalid callback return");
	check(st.invalid && st.visited == 1, "invalid callback stats");

	// inorder with >2 children
	{
		Ctree bad;
		tree_node *br = bad.new_root(tree_payload::make_int(1));
		bad.new_child(br, tree_payload::make_int(2));
		bad.new_child(br, tree_payload::make_int(3));
		bad.new_child(br, tree_payload::make_int(4));
		CollectCtx bctx;

		check(Ctree_generic::walk(br, tree_inorder, collect_visit, &bctx, &st) == tree_walk_invalid,
			"inorder >2 children invalid");
		check(st.invalid && bctx.visited == 0, "inorder invalid stats");
	}
	// invalid order enum
	ctx = CollectCtx();
	check(Ctree_generic::walk(r, (TreeOrder)42, collect_visit, &ctx, &st) == tree_walk_invalid &&
		st.invalid, "bad order invalid");
	// null root + null callback shape
	check(Ctree_generic::walk(r, tree_preorder, collect_visit, &ctx, nullptr) == tree_visit_continue,
		"null stats allowed");
	(void)c;
	(void)d;
	(void)e;
}

static void test_cycles_shared_and_deep()
{
	// manual cycle: root -> a -> root
	{
		tree_node root;
		tree_node a;

		root.value = 1;
		a.value = 2;
		root.sub_node.push_back((void *)&a);
		a.parent = &root;
		a.sub_node.push_back((void *)&root);
		root.parent = &a;
		CollectCtx ctx;
		tree_walk_stats st;

		check(Ctree_generic::walk(&root, tree_preorder, collect_visit, &ctx, &st) == tree_visit_continue,
			"cycle preorder terminates");
		check(same_order(ctx, "i:1,i:2") && st.visited == 2 && st.repeated == 1 && st.left == 0,
			"cycle preorder stats");
		ctx = CollectCtx();
		check(Ctree_generic::walk(&root, tree_postorder, collect_visit, &ctx, &st) == tree_visit_continue,
			"cycle postorder terminates");
		check(same_order(ctx, "i:2,i:1") && st.visited == 2 && st.repeated == 1, "cycle postorder stats");
		ctx = CollectCtx();
		check(Ctree_generic::walk(&root, tree_level_order, collect_visit, &ctx, &st) == tree_visit_continue,
			"cycle level terminates");
		check(same_order(ctx, "i:1,i:2") && st.visited == 2 && st.repeated == 1, "cycle level stats");
		root.sub_node.clear();
		a.sub_node.clear();
		root.parent = nullptr;
		a.parent = nullptr;
	}
	// shared child under two parents
	{
		tree_node root;
		tree_node a;
		tree_node b;
		tree_node c;

		root.value = 1;
		a.value = 2;
		b.value = 3;
		c.value = 4;
		root.sub_node.push_back((void *)&a);
		root.sub_node.push_back((void *)&b);
		a.sub_node.push_back((void *)&c);
		b.sub_node.push_back((void *)&c);
		a.parent = &root;
		b.parent = &root;
		c.parent = &a;
		CollectCtx ctx;
		tree_walk_stats st;

		check(Ctree_generic::walk(&root, tree_preorder, collect_visit, &ctx, &st) == tree_visit_continue,
			"shared preorder terminates");
		check(same_order(ctx, "i:1,i:2,i:4,i:3") && st.visited == 4 && st.repeated == 1,
			"shared preorder stats");
		ctx = CollectCtx();
		check(Ctree_generic::walk(&root, tree_postorder, collect_visit, &ctx, &st) == tree_visit_continue,
			"shared postorder terminates");
		check(same_order(ctx, "i:4,i:2,i:3,i:1") && st.visited == 4 && st.repeated == 1,
			"shared postorder stats");
		root.sub_node.clear();
		a.sub_node.clear();
		b.sub_node.clear();
		root.parent = nullptr;
		a.parent = nullptr;
		b.parent = nullptr;
		c.parent = nullptr;
	}
	// deep chain: iterative walks must not recurse/overflow
	{
		Ctree deep;
		tree_node *root = deep.new_root(tree_payload::make_int(0));
		tree_node *cur = root;
		int i;
		CollectCtx ctx;
		tree_walk_stats st;

		for (i = 1; i < 20000; ++i) cur = deep.new_child(cur, tree_payload::make_int(i));
		check(Ctree_generic::walk(root, tree_preorder, collect_visit, &ctx, &st) == tree_visit_continue &&
			st.visited == 20000 && st.max_depth == 19999, "deep preorder iterative");
		ctx = CollectCtx();
		check(Ctree_generic::walk(root, tree_postorder, collect_visit, &ctx, &st) == tree_visit_continue &&
			st.visited == 20000 && ctx.order.front() == "i:19999" && ctx.order.back() == "i:0",
			"deep postorder iterative");
		ctx = CollectCtx();
		check(Ctree_generic::walk(root, tree_level_order, collect_visit, &ctx, &st) == tree_visit_continue &&
			st.visited == 20000 && st.max_depth == 19999, "deep level iterative");
	}
}

struct EnterLeaveCtx
{
	std::vector<std::string> events;
	int skip_value;
	int stop_enter_value;
	int stop_leave_value;
	int invalid_enter_value;
	EnterLeaveCtx() : skip_value(-1), stop_enter_value(-1), stop_leave_value(-1), invalid_enter_value(-1) {}
};

static int enter_cb(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	EnterLeaveCtx *c = (EnterLeaveCtx *)vctx;
	std::string d = std::to_string(depth);

	(void)parent;
	(void)index;
	c->events.push_back("+" + describe_node(node) + "@" + d);
	if (c->invalid_enter_value >= 0 && node->payload.kind() == TreePayloadKind::integer &&
		node->payload.int_value() == c->invalid_enter_value) return 77;
	if (c->stop_enter_value >= 0 && node->payload.kind() == TreePayloadKind::integer &&
		node->payload.int_value() == c->stop_enter_value) return tree_visit_stop;
	if (c->skip_value >= 0 && node->payload.kind() == TreePayloadKind::integer &&
		node->payload.int_value() == c->skip_value) return tree_visit_skip;
	return tree_visit_continue;
}

static int leave_cb(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	EnterLeaveCtx *c = (EnterLeaveCtx *)vctx;
	std::string d = std::to_string(depth);

	(void)parent;
	(void)index;
	c->events.push_back("-" + describe_node(node) + "@" + d);
	if (c->stop_leave_value >= 0 && node->payload.kind() == TreePayloadKind::integer &&
		node->payload.int_value() == c->stop_leave_value) return tree_visit_stop;
	return tree_visit_continue;
}

static void test_enter_leave_and_visitor()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(1));
	tree_node *a = t.new_child(r, tree_payload::make_int(2));
	tree_node *b = t.new_child(r, tree_payload::make_int(3));
	tree_node *c = t.new_child(a, tree_payload::make_int(4));
	EnterLeaveCtx ctx;
	tree_walk_stats st;

	check(Ctree_generic::walk_enter_leave(r, enter_cb, leave_cb, &ctx, &st) == tree_visit_continue,
		"enter/leave return");
	check(ctx.events == std::vector<std::string>({
		"+i:1@0", "+i:2@1", "+i:4@2", "-i:4@2", "-i:2@1", "+i:3@1", "-i:3@1", "-i:1@0" }),
		"enter/leave order");
	check(st.entered == 4 && st.left == 4 && st.visited == 0 && st.max_depth == 2 &&
		!st.stopped && !st.invalid, "enter/leave stats");

	// skip children but still leave
	ctx = EnterLeaveCtx();
	ctx.skip_value = 2;
	check(Ctree_generic::walk_enter_leave(r, enter_cb, leave_cb, &ctx, &st) == tree_visit_continue,
		"enter/leave skip return");
	check(ctx.events == std::vector<std::string>({
		"+i:1@0", "+i:2@1", "-i:2@1", "+i:3@1", "-i:3@1", "-i:1@0" }) &&
		st.skipped == 1 && st.entered == 3 && st.left == 3, "enter/leave skip result");

	// stop in enter: no leave for that node
	ctx = EnterLeaveCtx();
	ctx.stop_enter_value = 2;
	check(Ctree_generic::walk_enter_leave(r, enter_cb, leave_cb, &ctx, &st) == tree_visit_stop,
		"enter stop return");
	check(ctx.events == std::vector<std::string>({ "+i:1@0", "+i:2@1" }) &&
		st.stopped && st.entered == 2 && st.left == 0, "enter stop result");

	// stop in leave
	ctx = EnterLeaveCtx();
	ctx.stop_leave_value = 2;
	check(Ctree_generic::walk_enter_leave(r, enter_cb, leave_cb, &ctx, &st) == tree_visit_stop,
		"leave stop return");
	check(ctx.events == std::vector<std::string>({ "+i:1@0", "+i:2@1", "+i:4@2", "-i:4@2", "-i:2@1" }) &&
		st.stopped && st.left == 2, "leave stop result");

	// invalid enter result
	ctx = EnterLeaveCtx();
	ctx.invalid_enter_value = 3;
	check(Ctree_generic::walk_enter_leave(r, enter_cb, leave_cb, &ctx, &st) == tree_walk_invalid &&
		st.invalid, "enter invalid return");

	// forest version
	{
		Ctree forest;
		tree_node *f1 = forest.new_root(tree_payload::make_int(10));
		tree_node *f2 = forest.new_root(tree_payload::make_int(20));

		forest.new_child(f2, tree_payload::make_int(30));
		ctx = EnterLeaveCtx();
		check(Ctree_generic::walk_enter_leave(forest, enter_cb, leave_cb, &ctx, &st) == tree_visit_continue,
			"forest enter/leave return");
		check(ctx.events == std::vector<std::string>({
			"+i:10@0", "-i:10@0", "+i:20@0", "+i:30@1", "-i:30@1", "-i:20@0" }),
			"forest enter/leave order");
		(void)f1;
	}
	(void)b;
	(void)c;

	// OO visitor
	{
		struct SumVisitor : public Ctree_visitor
		{
			long long sum;
			int nodes;
			int skips;
			SumVisitor() : sum(0), nodes(0), skips(0) {}
			int visit(tree_node *node, int depth, const tree_node *parent, size_t index) override
			{
				(void)depth;
				(void)parent;
				(void)index;
				++this->nodes;
				this->sum += node->payload.is_numeric() ? node->payload.as_int() : node->value;
				if (node->payload.is_numeric() && node->payload.as_int() == 2)
				{
					++this->skips;
					return tree_visit_skip;
				}
				return tree_visit_continue;
			}
		} visitor;
		CollectCtx visit_ctx;
		tree_walk_stats vstat;

		check(Ctree_generic::walk(r, tree_preorder, visitor, &vstat) == tree_visit_continue,
			"OO visitor return");
		check(visitor.nodes == 3 && visitor.sum == 6 && visitor.skips == 1 && vstat.visited == 3 &&
			vstat.skipped == 1, "OO visitor skip");
		visitor.nodes = 0;
		visitor.sum = 0;
		visitor.skips = 0;
		check(Ctree_generic::walk(r, tree_level_order, visitor, &vstat) == tree_visit_continue &&
			visitor.nodes == 3 && visitor.sum == 6 && visitor.skips == 1, "OO visitor level");
		(void)visit_ctx;
	}
}

struct PredCtx
{
	int threshold;
	const char *text;
};

static bool pred_int_ge(void *vctx, const tree_node *node)
{
	PredCtx *c = (PredCtx *)vctx;
	tree_payload v = Ctree_generic::value_of(node);

	if (v.kind() == TreePayloadKind::string) return true;
	return v.is_numeric() && v.as_int() >= c->threshold;
}

static bool pred_text(void *vctx, const tree_node *node)
{
	PredCtx *c = (PredCtx *)vctx;

	return node->payload.kind() == TreePayloadKind::string && node->payload.string_value() == c->text;
}

static bool pred_legacy_label(void *vctx, const tree_node *node)
{
	PredCtx *c = (PredCtx *)vctx;

	return node->label == c->text && node->payload.is_none();
}

static void test_predicates()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(5));
	tree_node *a = t.new_child(r, tree_payload::make_int(15));
	tree_node *b = t.new_child(r, tree_payload::make_string("needle"));
	tree_node *c = t.new_child(a, tree_payload::make_int(25));
	tree_node *d = t.new_child(b, tree_payload::make_int(35));
	tree_node *e = t.new_child(b, tree_payload::make_int(10));
	PredCtx ctx;
	int out;

	ctx.threshold = 20;
	ctx.text = "needle";
	check(Ctree_generic::find_if(r, pred_int_ge, &ctx) == c, "find_if first match");
	ctx.text = "zzz";
	check(Ctree_generic::find_if(r, pred_text, &ctx) == nullptr, "find_if no match");
	check(Ctree_generic::find_if(nullptr, pred_int_ge, &ctx) == nullptr, "find_if null root");
	ctx.threshold = 0;
	check(Ctree_generic::count_if(r, pred_int_ge, &ctx) == 6, "count_if all");
	ctx.threshold = 20;
	check(Ctree_generic::count_if(r, pred_int_ge, &ctx) == 3, "count_if threshold");
	check(Ctree_generic::count_if(nullptr, pred_int_ge, &ctx) == 0, "count_if null root");
	ctx.text = "needle";
	check(Ctree_generic::any(r, pred_text, &ctx), "any payload string");
	check(!Ctree_generic::any(r, pred_legacy_label, &ctx), "any legacy label false");
	check(Ctree_generic::all(r, pred_int_ge, &ctx) == false, "all false");
	ctx.threshold = -100;
	check(Ctree_generic::all(r, pred_int_ge, &ctx), "all true");
	check(Ctree_generic::all(nullptr, pred_int_ge, &ctx), "all null true");
	check(!Ctree_generic::any(nullptr, pred_int_ge, &ctx), "any null false");

	// legacy label matching and legacy value fallback
	{
		Ctree legacy;
		tree_node *lr = legacy.new_root(7, "rootlabel");
		tree_node *lc = legacy.new_child(lr, 30, "keep");
		PredCtx pctx;
		int find_legacy = 0;

		pctx.threshold = 20;
		pctx.text = "keep";
		check(Ctree_generic::find_if(lr, pred_legacy_label, &pctx) == lc, "legacy label predicate");
		find_legacy = (Ctree_generic::find_if(lr, pred_int_ge, &pctx) != nullptr) ? 1 : 0;
		check(find_legacy == 1, "legacy value weight fallback predicate");
	}

	// payload Udata numeric predicate
	{
		Ctree u;
		Udata ud;
		tree_node *ur;

		ud = Udata();
		ud.type = UdataType::int_i;
		ud.data.i = 50;
		ur = u.new_root(tree_payload::make_udata(ud));
		ctx.threshold = 50;
		check(Ctree_generic::find_if(ur, pred_int_ge, &ctx) == ur, "Udata numeric predicate");
	}
	// cycle safety: predicate walk terminates
	{
		tree_node root;
		tree_node child;

		root.value = 5;
		child.value = 15;
		root.sub_node.push_back((void *)&child);
		child.parent = &root;
		child.sub_node.push_back((void *)&root);
		root.parent = &child;
		ctx.threshold = 100;
		check(Ctree_generic::find_if(&root, pred_int_ge, &ctx) == nullptr, "find_if cycle safe");
		ctx.threshold = 0;
		check(Ctree_generic::count_if(&root, pred_int_ge, &ctx) == 2, "count_if cycle safe");
		root.sub_node.clear();
		child.sub_node.clear();
		root.parent = nullptr;
		child.parent = nullptr;
	}
	(void)d;
	(void)e;
	(void)out;
}

static long long weight_from_label(const tree_node *node, void *ctx)
{
	(void)ctx;
	return (long long)node->label.size();
}

static long long weight_point(const tree_node *node, void *ctx)
{
	(void)ctx;
	if (node->payload.kind() == TreePayloadKind::custom &&
		node->payload.custom_size() == sizeof(Point))
	{
		const Point *p = (const Point *)node->payload.custom_data();

		return (long long)p->x * (long long)p->y;
	}
	return 0;
}

static int cmp_by_label(const tree_node *a, const tree_node *b, void *ctx)
{
	(void)ctx;
	if (a->label < b->label) return -1;
	if (a->label > b->label) return 1;
	return 0;
}

static bool eq_by_label_only(const tree_node *a, const tree_node *b, void *ctx)
{
	(void)ctx;
	return a->label == b->label;
}

static unsigned long long hash_by_label(const tree_node *a, void *ctx)
{
	(void)ctx;
	return tree_payload::hash_bytes(a->label.data(), a->label.size());
}

static void test_weights_and_traits()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(10));
	tree_node *a = t.new_child(r, tree_payload::make_int(-20));
	tree_node *b = t.new_child(r, tree_payload::make_int(30));
	tree_node *c = t.new_child(r, tree_payload::make_real(2.5));
	tree_node *legacy = t.new_child(r, 7, "legacy");
	tree_node *nonnum = t.new_child(r, 3, "text");
	long long out = 0;

	nonnum->set_payload(tree_payload::make_string("abc"));
	check(Ctree_generic::weight_of(r) == 10 && Ctree_generic::weight_of(a) == -20 &&
		Ctree_generic::weight_of(b) == 30 && Ctree_generic::weight_of(c) == 2 &&
		Ctree_generic::weight_of(legacy) == 7 && Ctree_generic::weight_of(nonnum) == 3,
		"default weights");
	check(Ctree_generic::sum_weights(r, out) && out == 32, "sum_weights default");
	out = 999;
	check(Ctree_generic::min_weight(r, out) && out == -20, "min_weight default");
	out = 999;
	check(Ctree_generic::max_weight(r, out) && out == 30, "max_weight default");
	check(Ctree_generic::sum_weights(nullptr, out) && out == 0, "sum null root");
	out = 123;
	check(!Ctree_generic::min_weight(nullptr, out) && out == 123, "min null root leaves out");
	check(!Ctree_generic::max_weight(nullptr, out) && out == 123, "max null root leaves out");

	// traits weight by label length
	{
		Ctree lt;
		tree_node *lr = lt.new_root(0, "a");
		tree_traits traits;
		long long v;

		lt.new_child(lr, 0, "bbbb");
		lt.new_child(lr, 0, "cc");
		traits.weight_node = weight_from_label;
		check(Ctree_generic::sum_weights(lr, v, &traits) && v == 7, "traits weight sum");
		check(Ctree_generic::min_weight(lr, v, &traits) && v == 1, "traits weight min");
		check(Ctree_generic::max_weight(lr, v, &traits) && v == 4, "traits weight max");
	}

	// custom payload + traits weight/traits compare/equal/hash
	{
		Ctree pt;
		Point p1;
		Point p2;
		Point p3;
		tree_node *pr;
		tree_traits traits;

		p1.x = 2; p1.y = 3;
		p2.x = 4; p2.y = 5;
		p3.x = 1; p3.y = 1;
		pr = pt.new_root(tree_payload::make_custom(&p1, sizeof(Point), &point_ops, false));
		pt.new_child(pr, tree_payload::make_custom(&p2, sizeof(Point), &point_ops, false));
		pt.new_child(pr, tree_payload::make_custom(&p3, sizeof(Point), &point_ops, false));
		traits.weight_node = weight_point;
		check(Ctree_generic::sum_weights(pr, out, &traits) && out == 27, "custom weight sum");
		check(Ctree_generic::min_weight(pr, out, &traits) && out == 1, "custom weight min");
		check(Ctree_generic::max_weight(pr, out, &traits) && out == 20, "custom weight max");
	}

	// overflow wraps without UB (unsigned accumulation)
	{
		Ctree ov;
		tree_node *oroot;

		oroot = ov.new_root(tree_payload::make_int(LLONG_MAX));
		ov.new_child(oroot, tree_payload::make_int(1));
		check(Ctree_generic::sum_weights(oroot, out) && out == LLONG_MIN, "sum overflow wraps");
	}
	(void)b;
}

static void test_compare_equal_hash()
{
	Ctree t;
	tree_node *a = t.new_root(tree_payload::make_int(5));
	tree_node *b = t.new_child(a, tree_payload::make_uint(5));
	tree_node *c = t.new_child(a, tree_payload::make_real(5.0));
	tree_node *d = t.new_child(a, tree_payload::make_int(6));
	tree_node *leg = t.new_child(a, 5, "legacy");
	tree_node *str = t.new_child(a, tree_payload::make_string("abc"));

	check(Ctree_generic::compare_nodes(a, b) == 0 && Ctree_generic::equal_nodes(a, b),
		"int == uint node");
	check(Ctree_generic::equal_nodes(a, c) && Ctree_generic::equal_nodes(b, c), "numeric cross node equal");
	check(Ctree_generic::hash_node(a) == Ctree_generic::hash_node(b) &&
		Ctree_generic::hash_node(a) == Ctree_generic::hash_node(c), "numeric cross node hash");
	check(Ctree_generic::compare_nodes(a, d) < 0 && Ctree_generic::compare_nodes(d, a) > 0, "node compare order");
	check(Ctree_generic::equal_nodes(a, leg), "payload int equals legacy value");
	check(Ctree_generic::hash_node(a) == Ctree_generic::hash_node(leg), "payload/legacy hash equal");
	check(!Ctree_generic::equal_nodes(a, str), "int != string");
	check(Ctree_generic::compare_nodes(nullptr, nullptr) == 0 &&
		Ctree_generic::compare_nodes(nullptr, a) < 0 && Ctree_generic::compare_nodes(a, nullptr) > 0,
		"null node compare");
	check(Ctree_generic::equal_nodes(nullptr, nullptr) && !Ctree_generic::equal_nodes(nullptr, a),
		"null node equal");

	// traits override
	{
		Ctree lt;
		tree_node *x = lt.new_root(tree_payload::make_int(1), "b");
		tree_node *y = lt.new_root(tree_payload::make_int(2), "a");
		tree_traits traits;

		traits.compare_node = cmp_by_label;
		traits.equal_node = eq_by_label_only;
		traits.hash_node = hash_by_label;
		check(Ctree_generic::compare_nodes(x, y, &traits) > 0, "traits compare by label");
		check(Ctree_generic::equal_nodes(x, y, &traits) == false, "traits equal by label");
		check(Ctree_generic::hash_node(x, &traits) == tree_payload::hash_bytes("b", 1),
			"traits hash by label");
		{
			tree_node *z = lt.new_root(tree_payload::make_int(99), "b");

			check(Ctree_generic::equal_nodes(x, z, &traits), "traits equal ignores payload");
			check(Ctree_generic::hash_node(x, &traits) == Ctree_generic::hash_node(z, &traits),
				"traits hash stable for equal labels");
		}
	}
	(void)d;
}

struct TransformCtx
{
	int add;
	int fail_at_value;
	int calls;
	TransformCtx() : add(10), fail_at_value(-1), calls(0) {}
};

static bool transform_int_add(void *vctx, const tree_node *node, tree_payload &value)
{
	TransformCtx *c = (TransformCtx *)vctx;

	(void)node;
	++c->calls;
	if (value.kind() == TreePayloadKind::integer)
	{
		long long v = value.int_value();

		if (c->fail_at_value >= 0 && v == c->fail_at_value) return false;
		value = tree_payload::make_int(v + c->add);
		return true;
	}
	if (value.kind() == TreePayloadKind::string)
	{
		value = tree_payload::make_string(value.string_value() + "!");
		return true;
	}
	if (value.is_numeric())
	{
		value = tree_payload::make_int(value.as_int() + c->add);
		return true;
	}
	return true;
}

static void test_transform()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_string("root"));
	tree_node *a = t.new_child(r, tree_payload::make_int(1));
	tree_node *b = t.new_child(r, 2, "legacy");
	tree_node *c = t.new_child(a, tree_payload::make_int(3));
	TransformCtx ctx;
	size_t count = 0;

	check(Ctree_generic::transform_payloads(r, transform_int_add, &ctx, &count), "transform success");
	check(count == 4 && ctx.calls == 4, "transform count");
	check(r->payload == tree_payload::make_string("root!"), "transform string");
	check(a->payload == tree_payload::make_int(11), "transform int");
	check(b->payload == tree_payload::make_int(12) && b->value == 2, "transform legacy promoted");
	check(c->payload == tree_payload::make_int(13), "transform descendant");

	// failure stops and leaves current node unchanged; earlier nodes stay transformed
	ctx = TransformCtx();
	ctx.fail_at_value = 11;
	check(!Ctree_generic::transform_payloads(r, transform_int_add, &ctx, &count),
		"transform failure returns false");
	check(count == 1 && ctx.calls == 2, "transform failure count/calls");
	check(r->payload == tree_payload::make_string("root!!"), "transform failure keeps earlier");
	check(a->payload == tree_payload::make_int(11), "transform failure leaves node unchanged");
	check(b->payload == tree_payload::make_int(12), "transform failure leaves later unchanged");
	check(c->payload == tree_payload::make_int(13), "transform failure leaves descendants unchanged");

	// forest overload: custom payload passed by move (no clone), child transformed
	{
		Ctree forest;
		Point *p = new Point();

		p->x = 1;
		p->y = 2;
		g_clone_calls = 0;
		g_destroy_calls = 0;
		{
			tree_node *fr = forest.new_root(0, "f1");
			tree_node *fc = forest.new_child(fr, 0, "f2");

			fr->set_payload(tree_payload::make_custom(p, sizeof(Point), &point_ops, true));
			fc->set_payload(tree_payload::make_int(4));
		}
		ctx = TransformCtx();
		check(Ctree_generic::transform_payloads(forest, transform_int_add, &ctx, &count) &&
			count == 2 && ctx.calls == 2, "forest transform count");
		check(forest.root(0)->payload.is_owned() && forest.root(0)->payload.custom_data() == p &&
			g_clone_calls == 0 && g_destroy_calls == 0, "transform moves custom payload without clone");
		check(forest.root(0)->child(0)->payload == tree_payload::make_int(14), "forest transform child");
		forest.clear();
		check(g_clone_calls == 0 && g_destroy_calls == 1, "forest clear destroys custom payload once");
	}

	// null root
	check(Ctree_generic::transform_payloads((tree_node *)nullptr, transform_int_add, &ctx, &count) &&
		count == 0, "transform null root");
	check(!Ctree_generic::transform_payloads(r, nullptr, &ctx, &count), "transform null fn");
	(void)b;
}

struct FilterCtx
{
	int threshold;
	int calls;
	FilterCtx() : threshold(20), calls(0) {}
};

static bool filter_ge(void *vctx, const tree_node *node)
{
	FilterCtx *c = (FilterCtx *)vctx;

	++c->calls;
	if (node->payload.kind() == TreePayloadKind::string) return true;
	if (node->payload.kind() == TreePayloadKind::integer) return node->payload.int_value() >= c->threshold;
	if (node->payload.is_numeric()) return node->payload.as_int() >= c->threshold;
	return node->value >= c->threshold;
}

static bool keep_true(void *ctx, const tree_node *node)
{
	(void)ctx;
	(void)node;
	return true;
}

static void test_filter_clone()
{
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(20));
	tree_node *a = t.new_child(r, tree_payload::make_int(20));
	tree_node *b = t.new_child(r, tree_payload::make_int(5));
	tree_node *c = t.new_child(a, tree_payload::make_int(30));
	tree_node *d = t.new_child(a, tree_payload::make_int(40));
	tree_node *e = t.new_child(b, tree_payload::make_int(50));
	tree_node *f = t.new_child(r, tree_payload::make_string("keep"));
	tree_node *g = t.new_child(f, tree_payload::make_int(25));
	Ctree out;
	FilterCtx ctx;

	d->value = 99;
	d->type = 3;
	d->property = -4;
	d->label = "D";
	out.new_root(tree_payload::make_int(999));
	check(Ctree_generic::filter_clone(r, filter_ge, &ctx, out) == 6, "filter clone kept count");
	check(out.root_count() == 1 && out.owned_nodes.size() == 6, "filter clone out structure");
	check(out.root(0)->payload == tree_payload::make_int(20), "filter clone root payload");
	check(out.root(0)->sub_node_count() == 2 && out.root(0)->child(0) != nullptr &&
		out.root(0)->child(1) != nullptr, "filter clone root children");
	check(out.root(0)->child(0)->payload == tree_payload::make_int(20) &&
		out.root(0)->child(0)->sub_node_count() == 2 &&
		out.root(0)->child(0)->child(0)->payload == tree_payload::make_int(30) &&
		out.root(0)->child(0)->child(1)->payload == tree_payload::make_int(40),
		"filter clone a subtree");
	check(out.root(0)->child(0)->child(1)->value == 99 &&
		out.root(0)->child(0)->child(1)->type == 3 &&
		out.root(0)->child(0)->child(1)->property == -4 &&
		out.root(0)->child(0)->child(1)->label == "D", "filter clone copies legacy fields");
	check(out.root(0)->child(1)->payload == tree_payload::make_string("keep") &&
		out.root(0)->child(1)->sub_node_count() == 1 &&
		out.root(0)->child(1)->child(0)->payload == tree_payload::make_int(25),
		"filter clone string subtree");
	check(ctx.calls == 7, "filter clone visits kept branch and dropped node once");
	check(out.root(0) != r && out.root(0)->child(0) != a, "filter clone deep copy");

	// threshold too high: root dropped, only root predicate called, out cleared
	ctx = FilterCtx();
	ctx.threshold = 100;
	check(Ctree_generic::filter_clone(r, filter_ge, &ctx, out) == 0 && out.root_count() == 0 &&
		out.owned_nodes.empty() && ctx.calls == 1, "filter clone root dropped");
	check(Ctree_generic::filter_clone(r, nullptr, &ctx, out) == 0 && out.root_count() == 0,
		"filter clone null predicate");
	check(Ctree_generic::filter_clone((const tree_node *)nullptr, filter_ge, &ctx, out) == 0,
		"filter clone null root");

	// forest overload
	{
		Ctree forest;
		tree_node *f1 = forest.new_root(tree_payload::make_int(1));
		tree_node *f2 = forest.new_root(tree_payload::make_int(2));
		Ctree fout;
		FilterCtx fctx;

		forest.new_child(f1, tree_payload::make_int(10));
		forest.new_child(f2, tree_payload::make_int(3));
		fctx.threshold = 2;
		check(Ctree_generic::filter_clone(forest, filter_ge, &fctx, fout) == 2 &&
			fout.root_count() == 1 && fout.root(0)->payload == tree_payload::make_int(2) &&
			fout.root(0)->sub_node_count() == 1 &&
			fout.root(0)->child(0)->payload == tree_payload::make_int(3),
			"filter clone forest");
	}

	// owned custom payload deep-cloned into out and destroyed independently
	{
		Ctree ct;
		Point *p = new Point();
		Ctree cout;
		Point *clone_p;

		p->x = 7;
		p->y = 8;
		g_clone_calls = 0;
		g_destroy_calls = 0;
		{
			tree_node *cr = ct.new_root(0, "cp");

			cr->set_payload(tree_payload::make_custom(p, sizeof(Point), &point_ops, true));
			ct.new_child(cr, tree_payload::make_int(1));
		}
		check(Ctree_generic::filter_clone(ct.root(0), keep_true, nullptr, cout) == 2,
			"filter clone custom count");
		check(g_clone_calls == 1 && g_destroy_calls == 0, "filter clone custom clone count");
		check(cout.root(0)->payload.is_owned(), "filter clone custom owned");
		clone_p = (Point *)cout.root(0)->payload.custom_data();
		check(clone_p != p && clone_p != nullptr && clone_p->x == 7 && clone_p->y == 8,
			"filter clone custom deep copied");
		cout.clear();
		check(g_destroy_calls == 1, "filter clone custom output destroy");
		ct.clear();
		check(g_destroy_calls == 2, "filter clone custom source destroy");
	}

	// cycle/shared safety: cloned once, no infinite loop
	{
		tree_node root;
		tree_node a;
		tree_node b;
		tree_node c;
		Ctree cyc;

		root.value = 1;
		a.value = 2;
		b.value = 3;
		c.value = 4;
		root.sub_node.push_back((void *)&a);
		a.parent = &root;
		a.sub_node.push_back((void *)&root);
		root.parent = &a;
		check(Ctree_generic::filter_clone(&root, keep_true, nullptr, cyc) == 2,
			"filter clone cycle count");
		check(cyc.root(0) != nullptr &&
			Ctree_generic::value_of(cyc.root(0)) == tree_payload::make_int(1) &&
			cyc.root(0)->sub_node_count() == 1 &&
			Ctree_generic::value_of(cyc.root(0)->child(0)) == tree_payload::make_int(2) &&
			cyc.root(0)->child(0)->is_leaf(), "filter clone cycle shape");
		root.sub_node.clear();
		a.sub_node.clear();
		root.parent = nullptr;
		a.parent = nullptr;
	}
	{
		tree_node root;
		tree_node a;
		tree_node b;
		tree_node c;
		Ctree shared;

		root.value = 1;
		a.value = 2;
		b.value = 3;
		c.value = 4;
		root.sub_node.push_back((void *)&a);
		root.sub_node.push_back((void *)&b);
		a.sub_node.push_back((void *)&c);
		b.sub_node.push_back((void *)&c);
		a.parent = &root;
		b.parent = &root;
		c.parent = &a;
		check(Ctree_generic::filter_clone(&root, keep_true, nullptr, shared) == 4,
			"filter clone shared count");
		check(shared.root(0)->sub_node_count() == 2 &&
			shared.root(0)->child(0)->sub_node_count() == 1 &&
			shared.root(0)->child(1)->is_leaf(),
			"filter clone shared shape");
		root.sub_node.clear();
		a.sub_node.clear();
		b.sub_node.clear();
		root.parent = nullptr;
		a.parent = nullptr;
		b.parent = nullptr;
		c.parent = nullptr;
	}

	// keep callback sees payload strings and legacy-only nodes
	{
		Ctree mixed;
		tree_node *mr = mixed.new_root(20, "root");
		Ctree mout;

		mixed.new_child(mr, tree_payload::make_string("x"));
		mixed.new_child(mr, 5, "low");
		ctx = FilterCtx();
		ctx.threshold = 20;
		check(Ctree_generic::filter_clone(mixed, filter_ge, &ctx, mout) == 2 &&
			mout.root(0)->sub_node_count() == 1 &&
			mout.root(0)->child(0)->payload == tree_payload::make_string("x"),
			"filter clone string/legacy mixed");
	}
	(void)b;
	(void)c;
	(void)e;
	(void)g;
}


// ---- G4: equality, payload-aware predicates, isomorphism, hashing ----------

static unsigned long long g_rng_state = 0x123456789abcdefULL;

static unsigned long long rng_next()
{
	g_rng_state = g_rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
	return g_rng_state;
}

static tree_node *build_legacy_random_tree(Ctree &t, int nodes)
{
	std::vector<tree_node *> pool;
	tree_node *root;
	int i;

	if (nodes <= 0) return nullptr;
	root = t.new_root((long long)(rng_next() % 11), "l0");
	root->type = (int)(rng_next() % 3);
	root->property = (int)(rng_next() % 5) - 2;
	pool.push_back(root);
	for (i = 1; i < nodes; ++i)
	{
		tree_node *parent = pool[(size_t)(rng_next() % (unsigned long long)pool.size())];
		tree_node *n = t.new_child(parent, (long long)(rng_next() % 11),
			"l" + std::to_string((int)(rng_next() % 3)));

		n->type = (int)(rng_next() % 3);
		n->property = (int)(rng_next() % 5) - 2;
		pool.push_back(n);
	}
	return root;
}

static void test_equality_and_predicates()
{
	// payload tree: root 10 -> a 5 (-> x "x", -> d Udata 7), b 2.5
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(10), "r");

	r->type = 1;
	r->property = 2;
	tree_node *a = t.new_child(r, tree_payload::make_int(5), "a");
	tree_node *b = t.new_child(r, tree_payload::make_real(2.5), "b");
	tree_node *c = t.new_child(a, tree_payload::make_string("x"), "c");
	Udata ud;
	tree_node *d;
	{
		ud = Udata();
		ud.type = UdataType::int_i;
		ud.data.i = 7;
		d = t.new_child(a, tree_payload::make_udata(ud), "d");
	}
	Ctree t2 = t;

	check(Ctree_generic::equal(r, r), "equal self");
	check(Ctree_generic::equal(r, t2.root(0)), "equal clone");
	check(Ctree_generic::equal(nullptr, nullptr), "equal null/null");
	check(!Ctree_generic::equal(r, nullptr) && !Ctree_generic::equal(nullptr, r), "equal null mismatch");

	// numeric representation equivalence across payload kinds
	t2.root(0)->child(0)->set_payload(tree_payload::make_uint(5));
	check(Ctree_generic::equal(r, t2.root(0)), "equal int/uint payload");
	{
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;

		check(Ctree_generic::content_hash(r, h1) && Ctree_generic::content_hash(t2.root(0), h2) &&
			h1 == h2, "content_hash int/uint equal");
	}

	// labels / type-property flags
	t2.root(0)->label = "changed";
	check(Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_default), "equal ignores label default");
	check(Ctree_generic::equal(r, t2.root(0), nullptr, 0), "equal pure shape ignores label");
	check(!Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_labels), "equal labels detects");
	check(!Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_all), "equal all detects label");
	t2 = t;
	t2.root(0)->type = 9;
	check(Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_default), "equal ignores type default");
	check(!Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_type_property),
		"equal type/property detects");
	t2 = t;
	t2.root(0)->property = -9;
	check(!Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_type_property),
		"equal property detects");
	check(Ctree_generic::equal(r, t2.root(0), nullptr, tree_match_values | tree_match_labels),
		"equal combined flags pass");

	// value / shape differences
	t2 = t;
	t2.root(0)->child(1)->set_payload(tree_payload::make_real(2.75));
	check(!Ctree_generic::equal(r, t2.root(0)), "equal value detects");
	check(Ctree_generic::equal(r, t2.root(0), nullptr, 0), "equal pure shape ignores value");
	t2 = t;
	t2.root(0)->child(0)->child(0)->set_payload(tree_payload::make_string("y"));
	check(!Ctree_generic::equal(r, t2.root(0)), "equal deep value detects");
	{
		Ctree shape;
		tree_node *sr = shape.new_root(tree_payload::make_int(10), "r");
		tree_node *sa = shape.new_child(sr, tree_payload::make_int(5), "a");

		sr->type = 1;
		sr->property = 2;
		shape.new_child(sr, tree_payload::make_real(2.5), "b");
		shape.new_child(sa, tree_payload::make_string("x"), "c");
		ud = Udata();
		ud.type = UdataType::int_i;
		ud.data.i = 7;
		shape.new_child(sa, tree_payload::make_udata(ud), "d");
		check(Ctree_generic::equal(r, sr), "equal Udata int matches payload int");
	}
	// reorder children of a copy and ensure ordered equality/hash differ
	{
		Ctree u = t;
		Udata out;
		tree_node *x = u.root(0)->child(0);

		(void)out;
		// detach x, move to end of root children: root children [b, a]
		x->detach();
		u.root(0)->add_sub_node(x);
		check(!Ctree_generic::equal(r, u.root(0)), "equal sibling order matters");
		check(Ctree_generic::equal(r, u.root(0), nullptr, 0) == false, "pure shape equality still ordered");
		check(Ctree_generic::rooted_isomorphic(r, u.root(0)), "rooted isomorphic ignores sibling order");
	}
	// NULL / malformed
	{
		tree_node bad;
		bad.value = 1;
		bad.sub_node.push_back((void *)nullptr);
		check(!Ctree_generic::equal(&bad, &bad), "equal rejects null child");
		check(!Ctree_generic::is_binary_tree(&bad), "is_binary_tree rejects null child");
		bad.sub_node.clear();

		tree_node cyc;
		cyc.value = 1;
		cyc.sub_node.push_back((void *)&cyc);
		cyc.parent = &cyc;
		check(!Ctree_generic::equal(&cyc, &cyc), "equal rejects cycle");
		check(!Ctree_generic::is_binary_tree(&cyc), "is_binary_tree rejects cycle");
		check(!Ctree_generic::is_bst(&cyc), "is_bst rejects cycle");
		check(!Ctree_generic::is_symmetric(&cyc), "is_symmetric rejects cycle");
		cyc.sub_node.clear();
		cyc.parent = nullptr;
	}

	// traits equality/hash
	{
		Ctree ta;
		Ctree tb;
		tree_node *x = ta.new_root(tree_payload::make_int(1), "same");
		tree_node *y = tb.new_root(tree_payload::make_int(2), "same");
		tree_traits traits;
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;

		traits.equal_node = eq_by_label_only;
		traits.hash_node = hash_by_label;
		check(!Ctree_generic::equal(x, y), "equal default sees value diff");
		check(Ctree_generic::equal(x, y, &traits), "traits equal by label");
		check(Ctree_generic::content_hash(x, h1, &traits) &&
			Ctree_generic::content_hash(y, h2, &traits) && h1 == h2, "traits content_hash by label");
		ta.root(0)->label = "other";
		check(!Ctree_generic::equal(ta.root(0), y, &traits), "traits equal detects label diff");
		check(Ctree_generic::content_hash(ta.root(0), h1, &traits) &&
			Ctree_generic::content_hash(y, h2, &traits) && h1 != h2, "traits hash detects label diff");
	}

	// find_value
	check(Ctree_generic::find_value(r, tree_payload::make_int(7)) == d, "find_value Udata int");
	check(Ctree_generic::find_value(r, tree_payload::make_string("x")) == c, "find_value string");
	check(Ctree_generic::find_value(r, tree_payload::make_real(2.5)) == b, "find_value real");
	check(Ctree_generic::find_value(r, tree_payload::make_uint(5)) == a, "find_value numeric equivalence");
	check(Ctree_generic::find_value(r, tree_payload::make_int(999)) == nullptr, "find_value no match");
	check(Ctree_generic::find_value((const tree_node *)nullptr, tree_payload::make_int(1)) == nullptr,
		"find_value null root");
	{
		Ctree legacy;
		tree_node *lr = legacy.new_root(42);
		tree_node *lc = legacy.new_child(lr, 43);

		check(Ctree_generic::find_value(lr, tree_payload::make_int(43)) == lc, "find_value legacy fallback");
	}
	{
		tree_node cyc;
		tree_node child;

		cyc.value = 1;
		child.value = 2;
		cyc.sub_node.push_back((void *)&child);
		child.parent = &cyc;
		child.sub_node.push_back((void *)&cyc);
		cyc.parent = &child;
		check(Ctree_generic::find_value(&cyc, tree_payload::make_int(2)) == &child,
			"find_value cycle safe match");
		check(Ctree_generic::find_value(&cyc, tree_payload::make_int(9)) == nullptr,
			"find_value cycle safe miss");
		cyc.sub_node.clear();
		child.sub_node.clear();
		cyc.parent = nullptr;
		child.parent = nullptr;
	}

	// is_bst: payload-valued binary search tree 4(2(1,3),6(5,7))
	{
		Ctree bt;
		tree_node *root = bt.new_root(tree_payload::make_int(4));
		tree_node *l = bt.new_child(root, tree_payload::make_int(2));
		tree_node *rr = bt.new_child(root, tree_payload::make_int(6));

		bt.new_child(l, tree_payload::make_int(1));
		bt.new_child(l, tree_payload::make_int(3));
		bt.new_child(rr, tree_payload::make_int(5));
		bt.new_child(rr, tree_payload::make_int(7));
		check(Ctree_generic::is_binary_tree(root) && Ctree_generic::is_bst(root), "is_bst payload valid");
	}
	{
		Ctree bad;
		tree_node *root = bad.new_root(tree_payload::make_int(2));
		tree_node *l = bad.new_child(root, tree_payload::make_int(3));
		tree_node *rr = bad.new_child(root, tree_payload::make_int(1));

		bad.new_child(l, tree_payload::make_int(1));
		bad.new_child(rr, tree_payload::make_int(3));
		check(!Ctree_generic::is_bst(root), "is_bst rejects unordered");
	}
	{
		Ctree dup;
		tree_node *root = dup.new_root(tree_payload::make_int(2));
		tree_node *l = dup.new_child(root, tree_payload::make_int(1));

		dup.new_child(root, tree_payload::make_int(2));
		check(!Ctree_generic::is_bst(root), "is_bst rejects duplicate key");
		(void)l;
	}
	{
		Ctree nonbin;
		tree_node *root = nonbin.new_root(tree_payload::make_int(2));

		nonbin.new_child(root, tree_payload::make_int(1));
		nonbin.new_child(root, tree_payload::make_int(3));
		nonbin.new_child(root, tree_payload::make_int(4));
		check(!Ctree_generic::is_binary_tree(root) && !Ctree_generic::is_bst(root), "is_bst rejects >2 children");
		check(!Ctree_generic::is_symmetric(root), "is_symmetric rejects >2 children");
	}
	{
		Ctree legacy;
		tree_node *root = legacy.new_root(4);
		tree_node *l = legacy.new_child(root, 2);
		tree_node *rr = legacy.new_child(root, 6);

		legacy.new_child(l, 1);
		legacy.new_child(l, 3);
		legacy.new_child(rr, 5);
		legacy.new_child(rr, 7);
		check(Ctree_generic::is_bst(root) == Ctree_algo::is_bst(root), "is_bst legacy matches Ctree_algo");
	}
	// traits-based is_bst (order by label)
	{
		Ctree lt;
		tree_node *root = lt.new_root(tree_payload::make_int(99), "b");
		tree_node *l = lt.new_child(root, tree_payload::make_int(99), "a");
		tree_node *rr = lt.new_child(root, tree_payload::make_int(99), "c");
		tree_traits traits;

		traits.compare_node = cmp_by_label;
		lt.new_child(l, tree_payload::make_int(99), "0");
		lt.new_child(l, tree_payload::make_int(99), "aa");
		lt.new_child(rr, tree_payload::make_int(99), "bb");
		lt.new_child(rr, tree_payload::make_int(99), "z");
		check(!Ctree_generic::is_bst(root), "is_bst default sees equal payloads");
		check(Ctree_generic::is_bst(root, &traits), "is_bst traits by label");
	}

	// is_symmetric
	{
		Ctree sym;
		tree_node *root = sym.new_root(tree_payload::make_int(1));
		tree_node *l = sym.new_child(root, tree_payload::make_int(2));
		tree_node *rr = sym.new_child(root, tree_payload::make_int(2));
		tree_node *l2 = sym.new_child(l, tree_payload::make_int(3));
		tree_node *l3 = sym.new_child(l, tree_payload::make_int(4));
		tree_node *r2 = sym.new_child(rr, tree_payload::make_int(4));
		tree_node *r3 = sym.new_child(rr, tree_payload::make_int(3));

		(void)l2;
		(void)l3;
		(void)r2;
		(void)r3;
		check(Ctree_generic::is_symmetric(root), "is_symmetric payload true");
		rr->label = "different";
		check(Ctree_generic::is_symmetric(root), "is_symmetric ignores labels default");
		sym.root(0)->child(1)->child(0)->set_payload(tree_payload::make_int(5));
		check(!Ctree_generic::is_symmetric(root), "is_symmetric detects value diff");
	}
	{
		Ctree one;
		tree_node *root = one.new_root(tree_payload::make_int(1));

		one.new_child(root, tree_payload::make_int(2));
		check(!Ctree_generic::is_symmetric(root), "is_symmetric single left child false");
	}
	check(Ctree_generic::is_symmetric((const tree_node *)nullptr), "is_symmetric null true");
	check(Ctree_generic::is_bst((const tree_node *)nullptr), "is_bst null true");

	// random differential vs Ctree_algo for legacy trees
	{
		int iter;
		bool ok_bst = true;
		bool ok_sym = true;
		bool ok_eq = true;
		bool ok_hash = true;

		for (iter = 0; iter < 80; ++iter)
		{
			Ctree x;
			Ctree y;
			tree_node *rx = build_legacy_random_tree(x, 1 + (int)(rng_next() % 12));
			tree_node *ry = build_legacy_random_tree(y, 1 + (int)(rng_next() % 12));

			if (Ctree_generic::is_bst(rx) != Ctree_algo::is_bst(rx)) ok_bst = false;
			if (Ctree_generic::is_symmetric(rx) != Ctree_algo::is_symmetric(rx)) ok_sym = false;
			if (Ctree_generic::equal(rx, ry, nullptr, tree_match_all) != Ctree_algo::equal(rx, ry))
				ok_eq = false;
			{
				unsigned long long h1 = 0;
				unsigned long long h2 = 0;
				bool h1ok = Ctree_generic::content_hash(rx, h1);
				bool h2ok = Ctree_generic::content_hash(ry, h2);

				if (h1ok != h2ok) ok_hash = false;
				if (h1ok && h2ok && Ctree_generic::equal(rx, ry, nullptr, tree_match_all) && h1 != h2)
					ok_hash = false;
			}
		}
		check(ok_bst, "random is_bst matches Ctree_algo");
		check(ok_sym, "random is_symmetric matches Ctree_algo");
		check(ok_eq, "random equal(all) matches Ctree_algo");
		check(ok_hash, "random content_hash consistent with equal(all)");
	}
}

static void test_iso_and_hash()
{
	// rooted/unrooted isomorphism with payload + reordered children
	{
		Ctree a;
		tree_node *ra = a.new_root(tree_payload::make_int(1));
		tree_node *a1 = a.new_child(ra, tree_payload::make_int(2));
		tree_node *a2 = a.new_child(ra, tree_payload::make_int(3));
		tree_node *a11 = a.new_child(a1, tree_payload::make_string("x"));
		tree_node *a21 = a.new_child(a2, tree_payload::make_int(4));
		Ctree b;

		// b: root 1 children [3,2], 3->4, 2->"x"
		tree_node *rb = b.new_root(tree_payload::make_int(1));
		tree_node *b2 = b.new_child(rb, tree_payload::make_int(3));
		tree_node *b1 = b.new_child(rb, tree_payload::make_int(2));
		b.new_child(b2, tree_payload::make_int(4));
		b.new_child(b1, tree_payload::make_string("x"));
		check(!Ctree_generic::equal(ra, rb), "ordered equal false on reordered siblings");
		check(Ctree_generic::rooted_isomorphic(ra, rb), "rooted iso ignores order");
		check(Ctree_generic::isomorphic(ra, rb), "unrooted iso ignores order");
		(void)a11;
		(void)a21;
		// payload difference
		b1->set_payload(tree_payload::make_int(99));
		check(!Ctree_generic::rooted_isomorphic(ra, rb), "rooted iso detects payload");
		check(Ctree_generic::rooted_isomorphic(ra, rb, nullptr, 0), "rooted iso pure shape ignores payload");
		b1->set_payload(tree_payload::make_int(2));
		// labels differ but default ignores labels
		rb->label = "different";
		check(Ctree_generic::rooted_isomorphic(ra, rb), "rooted iso ignores labels default");
		check(!Ctree_generic::rooted_isomorphic(ra, rb, nullptr, tree_match_values | tree_match_labels),
			"rooted iso labels flag detects");
		// type/property
		rb->label.clear();
		rb->type = 7;
		check(Ctree_generic::rooted_isomorphic(ra, rb), "rooted iso ignores type default");
		check(!Ctree_generic::rooted_isomorphic(ra, rb, nullptr, tree_match_values | tree_match_type_property),
			"rooted iso type flag detects");
		// hash consistency
		{
			unsigned long long ha = 0;
			unsigned long long hb = 0;
			unsigned long long ua = 0;
			unsigned long long ub = 0;
			unsigned long long la = 0;
			unsigned long long lb = 0;

			rb->type = 0;
			check(Ctree_generic::rooted_iso_hash(ra, ha) && Ctree_generic::rooted_iso_hash(rb, hb) &&
				ha == hb, "rooted iso hash ignores sibling order");
			check(Ctree_generic::iso_hash(ra, ua) && Ctree_generic::iso_hash(rb, ub) && ua == ub,
				"unrooted iso hash consistent");
			rb->label = "x";
			check(Ctree_generic::rooted_iso_hash(ra, ha, nullptr, tree_match_values | tree_match_labels) &&
				Ctree_generic::rooted_iso_hash(rb, lb, nullptr, tree_match_values | tree_match_labels) &&
				ha != lb, "rooted iso hash labels flag differs");
			check(Ctree_generic::rooted_iso_hash(ra, la) &&
				Ctree_generic::rooted_iso_hash(rb, lb) && la == lb, "rooted iso hash default ignores labels");
		}
	}
	// unrooted: same path rooted at different ends; path4 vs star
	{
		Ctree p1;
		Ctree p2;
		tree_node *x1 = p1.new_root(tree_payload::make_int(1));
		tree_node *x2 = p1.new_child(x1, tree_payload::make_int(2));
		tree_node *x3 = p1.new_child(x2, tree_payload::make_int(3));
		tree_node *x4 = p1.new_child(x3, tree_payload::make_int(4));
		tree_node *y4 = p2.new_root(tree_payload::make_int(4));
		tree_node *y3 = p2.new_child(y4, tree_payload::make_int(3));
		tree_node *y2 = p2.new_child(y3, tree_payload::make_int(2));
		tree_node *y1 = p2.new_child(y2, tree_payload::make_int(1));
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;

		(void)x4;
		(void)y1;
		check(!Ctree_generic::rooted_isomorphic(x1, y4), "rooted iso detects different root");
		check(Ctree_generic::isomorphic(x1, y4), "unrooted iso path reversed");
		check(Ctree_generic::iso_hash(x1, h1) && Ctree_generic::iso_hash(y4, h2) && h1 == h2,
			"unrooted iso hash path reversed");
		Ctree star;
		tree_node *sr = star.new_root(tree_payload::make_int(1));

		star.new_child(sr, tree_payload::make_int(2));
		star.new_child(sr, tree_payload::make_int(3));
		star.new_child(sr, tree_payload::make_int(4));
		check(p1.root_count() == 1 && star.root_count() == 1, "path/star roots");
		check(!Ctree_generic::isomorphic(x1, sr), "path4 not iso star");
	}
	// payload custom + traits isomorphism
	{
		Ctree pa;
		Ctree pb;
		Point p1;
		Point p2;
		Point p3;
		tree_node *r1;
		tree_node *r2;
		tree_traits traits;

		p1.x = 1; p1.y = 2;
		p2.x = 3; p2.y = 4;
		p3.x = 1; p3.y = 2;
		r1 = pa.new_root(tree_payload::make_custom(&p1, sizeof(Point), &point_ops, false));
		pa.new_child(r1, tree_payload::make_custom(&p2, sizeof(Point), &point_ops, false));
		r2 = pb.new_root(tree_payload::make_custom(&p3, sizeof(Point), &point_ops, false));
		pb.new_child(r2, tree_payload::make_custom(&p2, sizeof(Point), &point_ops, false));
		check(Ctree_generic::rooted_isomorphic(r1, r2), "custom payload iso by ops compare");
		traits.compare_node = cmp_by_label;
		check(Ctree_generic::rooted_isomorphic(r1, r2, &traits), "iso traits compare by label (both empty)");
		pb.new_child(r2, tree_payload::make_int(9));
		check(!Ctree_generic::rooted_isomorphic(r1, r2), "iso node count differs");
	}
	// Udata vs native payload iso
	{
		Ctree ua;
		Ctree ub;
		Udata u;
		tree_node *ra;
		tree_node *rb;

		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = 5;
		ra = ua.new_root(tree_payload::make_int(5));
		rb = ub.new_root(tree_payload::make_udata(u));
		check(Ctree_generic::rooted_isomorphic(ra, rb), "iso native int vs Udata int");
		check(Ctree_generic::equal(ra, rb), "equal native int vs Udata int");
		{
			unsigned long long h1 = 0;
			unsigned long long h2 = 0;

			check(Ctree_generic::content_hash(ra, h1) && Ctree_generic::content_hash(rb, h2) &&
				h1 == h2, "content hash native int vs Udata int");
		}
	}
	// Ctree_iso differential on legacy random trees, every flag combination
	{
		int iter;
		bool ok_rooted = true;
		bool ok_unrooted = true;
		bool ok_flags = true;

		for (iter = 0; iter < 70; ++iter)
		{
			Ctree x;
			Ctree y;
			tree_node *rx = build_legacy_random_tree(x, 1 + (int)(rng_next() % 10));
			tree_node *ry = build_legacy_random_tree(y, 1 + (int)(rng_next() % 10));
			unsigned flags[5] = { 0, tree_match_values, tree_match_labels,
				tree_match_type_property, tree_match_all };
			int f;

			for (f = 0; f < 5; ++f)
			{
				bool mv = (flags[f] & tree_match_values) != 0;
				bool ml = (flags[f] & tree_match_labels) != 0;
				bool mt = (flags[f] & tree_match_type_property) != 0;
				bool exp_rooted = Ctree_iso::rooted_isomorphic(rx, ry, mv, ml, mt);
				bool exp_unrooted = Ctree_iso::isomorphic(rx, ry, mv, ml, mt);
				bool got_rooted = Ctree_generic::rooted_isomorphic(rx, ry, nullptr, flags[f]);
				bool got_unrooted = Ctree_generic::isomorphic(rx, ry, nullptr, flags[f]);
				unsigned long long h1 = 0;
				unsigned long long h2 = 0;
				bool hok = Ctree_generic::rooted_iso_hash(rx, h1, nullptr, flags[f]) &&
					Ctree_generic::rooted_iso_hash(ry, h2, nullptr, flags[f]) &&
					(Ctree_generic::rooted_isomorphic(rx, ry, nullptr, flags[f]) == (h1 == h2));

				if (got_rooted != exp_rooted) ok_rooted = false;
				if (got_unrooted != exp_unrooted) ok_unrooted = false;
				if (!hok) ok_flags = false;
			}
		}
		check(ok_rooted, "random rooted iso matches Ctree_iso all flags");
		check(ok_unrooted, "random unrooted iso matches Ctree_iso all flags");
		check(ok_flags, "random rooted iso hash consistent with iso");
	}
	// malformed / null contract for iso/hash
	{
		Ctree good;
		tree_node *gr = good.new_root(tree_payload::make_int(1));
		tree_node bad;
		tree_node badchild;
		unsigned long long h = 0;

		check(!Ctree_generic::rooted_isomorphic((const tree_node *)nullptr, gr), "iso null a");
		check(!Ctree_generic::rooted_isomorphic(gr, (const tree_node *)nullptr), "iso null b");
		check(!Ctree_generic::isomorphic((const tree_node *)nullptr, gr), "unrooted iso null");
		check(!Ctree_generic::rooted_iso_hash((const tree_node *)nullptr, h), "rooted iso hash null");
		check(!Ctree_generic::iso_hash((const tree_node *)nullptr, h), "unrooted iso hash null");
		check(!Ctree_generic::content_hash((const tree_node *)nullptr, h), "content hash null");
		bad.value = 1;
		bad.sub_node.push_back((void *)&badchild);
		badchild.value = 2;
		badchild.sub_node.push_back((void *)&bad);
		badchild.parent = &bad;
		bad.parent = &badchild;
		check(!Ctree_generic::rooted_isomorphic(&bad, &bad), "iso rejects cycle");
		check(!Ctree_generic::rooted_iso_hash(&bad, h), "iso hash rejects cycle");
		check(!Ctree_generic::content_hash(&bad, h), "content hash rejects cycle");
		bad.sub_node.clear();
		badchild.sub_node.clear();
		bad.parent = nullptr;
		badchild.parent = nullptr;
		// forest hash
		{
			Ctree f;
			unsigned long long fh1 = 0;
			unsigned long long fh2 = 0;

			f.new_root(tree_payload::make_int(1));
			f.new_root(tree_payload::make_string("x"));
			check(Ctree_generic::content_hash(f, fh1), "forest content hash");
			{
				Ctree f2;
				f2.new_root(tree_payload::make_int(1));
				f2.new_root(tree_payload::make_string("x"));
				check(Ctree_generic::content_hash(f2, fh2) && fh1 == fh2, "forest content hash equal");
			}
			{
				Ctree f3;
				f3.new_root(tree_payload::make_string("x"));
				f3.new_root(tree_payload::make_int(1));
				check(Ctree_generic::content_hash(f3, fh2) && fh1 != fh2, "forest content hash order matters");
			}
			{
				Ctree empty;
				check(Ctree_generic::content_hash(empty, fh1), "empty forest hash");
			}
		}
	}
}


// ---- G5: weighted DP, path folds/aggregates, HLD/LCT weight projection ------

struct FoldPathCtx
{
	long long sum;
	int count;
	std::string text;
	int stop_index;
	int invalid_index;
	FoldPathCtx() : sum(0), count(0), stop_index(-1), invalid_index(-1) {}
};

static int fold_path_visit(void *vctx, const tree_node *node, size_t index)
{
	FoldPathCtx *c = (FoldPathCtx *)vctx;
	tree_payload v = Ctree_generic::value_of(node);

	++c->count;
	c->sum += v.is_numeric() ? v.as_int() : 0;
	if (!c->text.empty()) c->text += ",";
	c->text += describe_node(node);
	if (c->invalid_index >= 0 && (int)index == c->invalid_index) return 55;
	if (c->stop_index >= 0 && (int)index == c->stop_index) return tree_visit_stop;
	return tree_visit_continue;
}

// Projection shared by generic traits and HLD/LCT providers: custom Point -> x*y,
// numeric payload -> value, otherwise legacy node->value.
static long long project_weight(const tree_node *node)
{
	if (!node->payload.is_none())
	{
		if (node->payload.kind() == TreePayloadKind::custom &&
			node->payload.custom_size() == sizeof(Point))
		{
			const Point *p = (const Point *)node->payload.custom_data();

			return (long long)p->x * (long long)p->y;
		}
		if (node->payload.is_numeric()) return node->payload.as_int();
	}
	return node->value;
}

static long long weight_proj_traits(const tree_node *node, void *ctx)
{
	(void)ctx;
	return project_weight(node);
}

static long long weight_proj_provider(void *ctx, const tree_node *node)
{
	(void)ctx;
	return project_weight(node);
}

static long long weight_proj_offset(void *ctx, const tree_node *node)
{
	long long offset = *((long long *)ctx);

	return project_weight(node) + offset;
}

static void brute_path(const tree_node *root, const tree_node *a, const tree_node *b,
	long long &sum, long long &mn, long long &mx)
{
	std::vector<const tree_node *> nodes;
	size_t i;
	bool first = true;

	sum = 0;
	mn = 0;
	mx = 0;
	Ctree_generic::path_nodes(root, a, b, nodes);
	for (i = 0; i < nodes.size(); ++i)
	{
		long long w = project_weight(nodes[i]);

		sum += w;
		if (first || w < mn) mn = w;
		if (first || w > mx) mx = w;
		first = false;
	}
}

static void test_weighted_dp_and_paths()
{
	// tree: root 1; a 2 (-> 4, -> 5); b 3 (-> 6)
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(1));
	tree_node *a = t.new_child(r, tree_payload::make_int(2));
	tree_node *b = t.new_child(r, tree_payload::make_int(3));
	tree_node *a1 = t.new_child(a, tree_payload::make_int(4));
	tree_node *a2 = t.new_child(a, tree_payload::make_int(5));
	tree_node *b1 = t.new_child(b, tree_payload::make_int(6));
	std::vector<const tree_node *> path;
	long long out = 0;

	check(Ctree_generic::path_nodes(r, a1, b1, path) && path.size() == 5 &&
		path[0] == a1 && path[1] == a && path[2] == r && path[3] == b && path[4] == b1,
		"path_nodes a1..b1");
	check(Ctree_generic::path_nodes(r, a2, a1, path) && path.size() == 3 &&
		path[0] == a2 && path[1] == a && path[2] == a1, "path_nodes siblings");
	check(Ctree_generic::path_nodes(r, r, b1, path) && path.size() == 3 &&
		path[0] == r && path[1] == b && path[2] == b1, "path_nodes root..b1");
	check(Ctree_generic::path_nodes(r, a1, a1, path) && path.size() == 1 && path[0] == a1,
		"path_nodes same node");
	{
		tree_node external;

		external.value = 9;
		check(!Ctree_generic::path_nodes(r, a1, &external, path), "path_nodes unknown node");
		check(!Ctree_generic::path_nodes((const tree_node *)nullptr, a1, b1, path), "path_nodes null root");
		check(!Ctree_generic::path_nodes(r, (const tree_node *)nullptr, b1, path), "path_nodes null a");
		check(!Ctree_generic::path_nodes(r, a1, (const tree_node *)nullptr, path), "path_nodes null b");
	}
	{
		tree_node cyc;
		tree_node ch;

		cyc.value = 1;
		ch.value = 2;
		cyc.sub_node.push_back((void *)&ch);
		ch.parent = &cyc;
		ch.sub_node.push_back((void *)&cyc);
		cyc.parent = &ch;
		check(!Ctree_generic::path_nodes(&cyc, &cyc, &ch, path), "path_nodes rejects cycle");
		cyc.sub_node.clear();
		ch.sub_node.clear();
		cyc.parent = nullptr;
		ch.parent = nullptr;
	}

	// fold_path arbitrary accumulator
	{
		FoldPathCtx fc;
		size_t count = 0;

		check(Ctree_generic::fold_path(r, a1, b1, fold_path_visit, &fc, &count),
			"fold_path complete");
		check(count == 5 && fc.count == 5 && fc.sum == 16 &&
			fc.text == "i:4,i:2,i:1,i:3,i:6", "fold_path accumulator");
		fc = FoldPathCtx();
		fc.stop_index = 2;
		check(Ctree_generic::fold_path(r, a1, b1, fold_path_visit, &fc, &count),
			"fold_path early stop return");
		check(count == 3 && fc.sum == 7 && fc.text == "i:4,i:2,i:1", "fold_path early stop result");
		fc = FoldPathCtx();
		fc.invalid_index = 1;
		check(!Ctree_generic::fold_path(r, a1, b1, fold_path_visit, &fc, &count),
			"fold_path invalid callback");
		check(count == 1, "fold_path invalid count");
		check(!Ctree_generic::fold_path(r, a1, b1, nullptr, &fc, &count), "fold_path null fn");
		check(!Ctree_generic::fold_path(r, a1, (const tree_node *)nullptr, fold_path_visit, &fc, &count),
			"fold_path missing path");
		check(Ctree_generic::fold_path(r, a1, a1, fold_path_visit, &fc, &count) && count == 1,
			"fold_path same node");
	}

	// path_sum/min/max
	check(Ctree_generic::path_sum(r, a1, b1, out) && out == 16, "path_sum int");
	out = 77;
	check(Ctree_generic::path_min(r, a1, b1, out) && out == 1, "path_min int");
	out = 77;
	check(Ctree_generic::path_max(r, a1, b1, out) && out == 6, "path_max int");
	check(Ctree_generic::path_sum(r, a1, a1, out) && out == 4, "path_sum single");
	check(Ctree_generic::path_min(r, a1, a1, out) && out == 4 && Ctree_generic::path_max(r, a1, a1, out) && out == 4,
		"path_min/max single");
	{
		Ctree lt;
		tree_node *lr = lt.new_root(0, "aaa");
		tree_node *l1 = lt.new_child(lr, 0, "b");
		tree_node *l2 = lt.new_child(lr, 0, "cc");
		tree_traits traits;

		traits.weight_node = weight_from_label;
		check(Ctree_generic::path_sum(lr, l1, l2, out, &traits) && out == 6, "path_sum traits labels");
		check(Ctree_generic::path_min(lr, l1, l2, out, &traits) && out == 1, "path_min traits labels");
		check(Ctree_generic::path_max(lr, l1, l2, out, &traits) && out == 3, "path_max traits labels");
	}
	{
		Ctree neg;
		tree_node *nr = neg.new_root(tree_payload::make_int(-10));
		tree_node *n1 = neg.new_child(nr, tree_payload::make_int(-20));
		tree_node *n2 = neg.new_child(nr, tree_payload::make_int(5));

		check(Ctree_generic::path_sum(nr, n1, n2, out) && out == -25, "path_sum negative");
		check(Ctree_generic::path_min(nr, n1, n2, out) && out == -20, "path_min negative");
		check(Ctree_generic::path_max(nr, n1, n2, out) && out == 5, "path_max negative");
	}
	{
		Ctree ov;
		tree_node *oroot = ov.new_root(tree_payload::make_int(LLONG_MAX));
		tree_node *oleaf = ov.new_child(oroot, tree_payload::make_int(1));

		check(Ctree_generic::path_sum(oroot, oroot, oleaf, out) && out == LLONG_MIN, "path_sum wrap");
	}
	out = 321;
	check(!Ctree_generic::path_sum(r, a1, (const tree_node *)nullptr, out) && out == 321,
		"path_sum missing leaves out");

	// max_path_sum / MIS: known tree root1 -> a2(->-5, ->10), b3
	{
		Ctree dp;
		tree_node *dr = dp.new_root(tree_payload::make_int(1));
		tree_node *da = dp.new_child(dr, tree_payload::make_int(2));
		tree_node *db = dp.new_child(dr, tree_payload::make_int(3));

		dp.new_child(da, tree_payload::make_int(-5));
		dp.new_child(da, tree_payload::make_int(10));
		check(Ctree_generic::max_path_sum(dr, out) && out == 16, "max_path_sum known");
		check(Ctree_generic::tree_max_independent_set(dr, out) && out == 13, "MIS known");
		(void)db;
	}
	check(Ctree_generic::max_path_sum((const tree_node *)nullptr, out) && out == 0,
		"max_path_sum null");
	check(Ctree_generic::tree_max_independent_set((const tree_node *)nullptr, out) && out == 0,
		"MIS null");
	{
		Ctree single;
		tree_node *sr = single.new_root(tree_payload::make_int(-5));

		check(Ctree_generic::max_path_sum(sr, out) && out == -5, "max_path_sum single negative");
		check(Ctree_generic::tree_max_independent_set(sr, out) && out == 0, "MIS single negative");
	}
	// custom payload + traits weights: root 6; child 20 (-> 9), child 1
	{
		Ctree pt;
		Point p1;
		Point p2;
		Point p3;
		Point p4;
		tree_node *pr;
		tree_traits traits;

		p1.x = 2; p1.y = 3;
		p2.x = 4; p2.y = 5;
		p3.x = 1; p3.y = 1;
		p4.x = 3; p4.y = 3;
		pr = pt.new_root(tree_payload::make_custom(&p1, sizeof(Point), &point_ops, false));
		{
			tree_node *pa = pt.new_child(pr, tree_payload::make_custom(&p2, sizeof(Point), &point_ops, false));

			pt.new_child(pa, tree_payload::make_custom(&p4, sizeof(Point), &point_ops, false));
		}
		pt.new_child(pr, tree_payload::make_custom(&p3, sizeof(Point), &point_ops, false));
		traits.weight_node = weight_point;
		check(Ctree_generic::max_path_sum(pr, out, &traits) && out == 36, "max_path_sum custom traits");
		check(Ctree_generic::tree_max_independent_set(pr, out, &traits) && out == 21,
			"MIS custom traits");
	}
	// traits by label length: root "aa", children "b","ccc"
	{
		Ctree lt;
		tree_node *lr = lt.new_root(0, "aa");
		tree_node *l1 = lt.new_child(lr, 0, "b");
		tree_node *l2 = lt.new_child(lr, 0, "ccc");
		tree_traits traits;

		traits.weight_node = weight_from_label;
		check(Ctree_generic::max_path_sum(lr, out, &traits) && out == 6, "max_path_sum label traits");
		check(Ctree_generic::tree_max_independent_set(lr, out, &traits) && out == 4,
			"MIS label traits");
		(void)l1;
		(void)l2;
	}
	// Udata numeric weights
	{
		Ctree ut;
		Udata u;
		tree_node *ur;

		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = 9;
		ur = ut.new_root(tree_payload::make_udata(u));
		ut.new_child(ur, tree_payload::make_int(4));
		check(Ctree_generic::max_path_sum(ur, out) && out == 13, "max_path_sum Udata");
		check(Ctree_generic::tree_max_independent_set(ur, out) && out == 9, "MIS Udata");
	}
	// malformed -> false, out unchanged
	{
		tree_node cyc;
		tree_node ch;

		cyc.value = 1;
		ch.value = 2;
		cyc.sub_node.push_back((void *)&ch);
		ch.parent = &cyc;
		ch.sub_node.push_back((void *)&cyc);
		cyc.parent = &ch;
		out = 123;
		check(!Ctree_generic::max_path_sum(&cyc, out) && out == 123, "max_path_sum malformed");
		check(!Ctree_generic::tree_max_independent_set(&cyc, out) && out == 123, "MIS malformed");
		cyc.sub_node.clear();
		ch.sub_node.clear();
		cyc.parent = nullptr;
		ch.parent = nullptr;
	}
	// deep chain 20k: iterative DP and path
	{
		Ctree deep;
		tree_node *root = deep.new_root(tree_payload::make_int(1));
		tree_node *cur = root;
		int i;

		for (i = 1; i < 20000; ++i) cur = deep.new_child(cur, tree_payload::make_int(1));
		check(Ctree_generic::max_path_sum(root, out) && out == 20000, "deep max_path_sum");
		check(Ctree_generic::tree_max_independent_set(root, out) && out == 10000, "deep MIS");
		check(Ctree_generic::path_sum(root, root, cur, out) && out == 20000, "deep path_sum");
		check(Ctree_generic::path_min(root, root, cur, out) && out == 1 &&
			Ctree_generic::path_max(root, root, cur, out) && out == 1, "deep path min/max");
		{
			std::vector<const tree_node *> dp_path;

			check(Ctree_generic::path_nodes(root, cur, root, dp_path) && dp_path.size() == 20000 &&
				dp_path.front() == cur && dp_path.back() == root, "deep path_nodes");
		}
	}

	// random differential vs Ctree_algo: DP and path aggregates
	{
		int iter;
		bool ok_dp = true;
		bool ok_path = true;

		for (iter = 0; iter < 80; ++iter)
		{
			Ctree x;
			int n = 1 + (int)(rng_next() % 12);
			int i;
			std::vector<tree_node *> pool;
			tree_node *root = build_legacy_random_tree(x, n);
			long long expected;

			Ctree_algo::preorder(root, pool);
			expected = Ctree_algo::max_path_sum(root);
			if (!Ctree_generic::max_path_sum(root, out) || out != expected) ok_dp = false;
			expected = Ctree_algo::tree_max_independent_set(root);
			if (!Ctree_generic::tree_max_independent_set(root, out) || out != expected) ok_dp = false;
			for (i = 0; i < 40; ++i)
			{
				const tree_node *pa = pool[(size_t)(rng_next() % (unsigned long long)pool.size())];
				const tree_node *pb = pool[(size_t)(rng_next() % (unsigned long long)pool.size())];
				std::vector<tree_node *> ref;
				std::vector<const tree_node *> got;
				long long rsum = 0;
				long long rmin = 0;
				long long rmax = 0;
				bool first = true;
				size_t k;

				if (!Ctree_generic::path_nodes(root, pa, pb, got)) ok_path = false;
				Ctree_algo::path_between(pa, pb, ref);
				if (ref.size() != got.size()) ok_path = false;
				else
				{
					for (k = 0; k < ref.size(); ++k)
					{
						if ((const tree_node *)ref[k] != got[k]) ok_path = false;
					}
				}
				for (k = 0; k < got.size(); ++k)
				{
					long long w = got[k]->value;

					rsum += w;
					if (first || w < rmin) rmin = w;
					if (first || w > rmax) rmax = w;
					first = false;
				}
				if (!Ctree_generic::path_sum(root, pa, pb, out) || out != rsum) ok_path = false;
				if (!Ctree_generic::path_min(root, pa, pb, out) || out != rmin) ok_path = false;
				if (!Ctree_generic::path_max(root, pa, pb, out) || out != rmax) ok_path = false;
			}
		}
		check(ok_dp, "random DP matches Ctree_algo");
		check(ok_path, "random path nodes/aggregates match brute/Ctree_algo");
	}
}

static void test_hld_lct_weight_projection()
{
	// payload tree: root 10 -> a 20 (-> c 7, -> d Point(2,3)=6), b -5
	Ctree t;
	tree_node *r = t.new_root(tree_payload::make_int(10), "r");
	tree_node *a = t.new_child(r, tree_payload::make_int(20), "a");
	tree_node *b = t.new_child(r, tree_payload::make_int(-5), "b");
	tree_node *c = t.new_child(a, tree_payload::make_int(7), "c");
	tree_node *nodes[5];
	Point pt;
	tree_node *d;
	tree_traits traits;
	long long out = 0;

	pt.x = 2;
	pt.y = 3;
	d = t.new_child(a, tree_payload::make_custom(&pt, sizeof(Point), &point_ops, false), "d");
	nodes[0] = r;
	nodes[1] = a;
	nodes[2] = b;
	nodes[3] = c;
	nodes[4] = d;
	traits.weight_node = weight_proj_traits;

	// generic traits projection path aggregates and DP
	{
		int i;
		int j;
		bool ok = true;

		for (i = 0; i < 5; ++i)
		{
			for (j = 0; j < 5; ++j)
			{
				long long bs = 0;
				long long bmn = 0;
				long long bmx = 0;
				long long s = 0;
				long long mn = 0;
				long long mx = 0;

				brute_path(r, nodes[i], nodes[j], bs, bmn, bmx);
				if (!Ctree_generic::path_sum(r, nodes[i], nodes[j], s, &traits) ||
					s != bs || !Ctree_generic::path_min(r, nodes[i], nodes[j], mn, &traits) ||
					mn != bmn || !Ctree_generic::path_max(r, nodes[i], nodes[j], mx, &traits) ||
					mx != bmx) ok = false;
			}
		}
		check(ok, "generic traits path aggregates match brute");
		check(Ctree_generic::max_path_sum(r, out, &traits) && out == 37,
			"generic max_path_sum projection");
		check(Ctree_generic::tree_max_independent_set(r, out, &traits) && out == 23,
			"generic MIS projection");
	}

	// HLD provider build
	{
		Ctree_hld hld;
		long long v = 0;
		int i;
		int j;
		bool ok = true;

		check(hld.build(r, weight_proj_provider, nullptr) && !hld.empty() && hld.size() == 5,
			"hld payload build");
		check(hld.value_at(r, v) && v == 10 && hld.value_at(a, v) && v == 20 &&
			hld.value_at(b, v) && v == -5 && hld.value_at(c, v) && v == 7 &&
			hld.value_at(d, v) && v == 6, "hld payload initial values");
		for (i = 0; i < 5; ++i)
		{
			for (j = 0; j < 5; ++j)
			{
				long long bs = 0;
				long long bmn = 0;
				long long bmx = 0;
				long long s = 0;
				long long mn = 0;
				long long mx = 0;

				brute_path(r, nodes[i], nodes[j], bs, bmn, bmx);
				if (!hld.path_sum(nodes[i], nodes[j], s) || s != bs ||
					!hld.path_min(nodes[i], nodes[j], mn) || mn != bmn ||
					!hld.path_max(nodes[i], nodes[j], mx) || mx != bmx) ok = false;
			}
		}
		check(ok, "hld payload all-pairs path aggregates");
		check(hld.subtree_sum(r, v) && v == 38 && hld.subtree_sum(a, v) && v == 33 &&
			hld.subtree_sum(d, v) && v == 6, "hld payload subtree sums");
		// point/path updates after provider build
		check(hld.path_add(a, c, 5), "hld provider path_add");
		check(hld.path_sum(r, c, v) && v == 47, "hld provider path_add sum");
		check(hld.point_set(d, 100), "hld provider point_set");
		check(hld.value_at(d, v) && v == 100, "hld provider point_set value");
		// rebuild resets provider weights
		check(hld.build(r, weight_proj_provider, nullptr) && hld.value_at(d, v) && v == 6,
			"hld rebuild provider resets");
		// default build ignores payload values
		check(hld.build(r) && hld.value_at(r, v) && v == 0 && hld.value_at(d, v) && v == 0,
			"hld default build uses legacy value");
		// provider ctx is forwarded
		{
			long long offset = 1;

			check(hld.build(r, weight_proj_offset, &offset), "hld provider with ctx");
			check(hld.value_at(d, v) && v == 7 && hld.path_sum(r, d, v) && v == 7 + 11 + 21,
				"hld provider ctx applied");
		}
	}

	// LCT provider registration
	{
		Ctree_lct lct;
		long long v = 0;
		int i;
		int j;
		bool ok = true;

		lct.set_weight_provider(weight_proj_provider, nullptr);
		check(lct.weight_provider() == weight_proj_provider && lct.weight_provider_ctx() == nullptr,
			"lct provider setter/getter");
		check(lct.link(r, a) && lct.link(r, b) && lct.link(a, c) && lct.link(a, d),
			"lct payload links");
		for (i = 0; i < 5; ++i)
		{
			for (j = 0; j < 5; ++j)
			{
				long long bs = 0;
				long long bmn = 0;
				long long bmx = 0;
				long long s = 0;
				long long mn = 0;
				long long mx = 0;

				brute_path(r, nodes[i], nodes[j], bs, bmn, bmx);
				if (!lct.path_sum(nodes[i], nodes[j], s) || s != bs ||
					!lct.path_min(nodes[i], nodes[j], mn) || mn != bmn ||
					!lct.path_max(nodes[i], nodes[j], mx) || mx != bmx) ok = false;
			}
		}
		check(ok, "lct payload all-pairs path aggregates");
		check(lct.value_at(d, v) && v == 6 && lct.value_at(b, v) && v == -5, "lct payload values");
		{
			Ctree_lct copy = lct;

			check(copy.weight_provider() == weight_proj_provider && copy.size() == lct.size(),
				"lct copy provider");
			check(copy.point_set(a, 50) && lct.value_at(a, v) && v == 20 && copy.value_at(a, v) && v == 50,
				"lct copy independent values");
			(void)v;
		}
	}
	// provider timing: only nodes registered after set_weight_provider use it;
	// clear() keeps provider; copy preserves it
	{
		Ctree_lct late;
		long long v = 0;

		check(late.link(r, a), "lct late initial link (legacy weights)");
		check(late.value_at(r, v) && v == 0, "lct late legacy value before provider");
		late.set_weight_provider(weight_proj_provider, nullptr);
		check(late.link(a, c), "lct late link with provider");
		check(late.path_sum(r, c, v) && v == 7, "lct provider only new registrations");
		check(late.weight_provider() == weight_proj_provider, "lct clear keeps provider? before clear");
		late.clear();
		check(late.weight_provider() == weight_proj_provider && late.size() == 0, "lct clear keeps provider");
		check(late.link(a, d), "lct relink after clear");
		check(late.path_sum(a, d, v) && v == 26, "lct re-registration uses provider");
	}
}


// ---- G6: tree-codec/2 payload-aware serialization --------------------------

static void test_codec_v2()
{
	tree_payload_registry reg;
	std::string out;
	std::string err;

	check(reg.add(&point_ops), "codec v2 registry add point");
	check(std::string(Ctree_codec::format()) == "tree-codec/1", "codec v1 format");
	check(std::string(Ctree_codec::format_v2()) == "tree-codec/2", "codec v2 format");

	// v1 unchanged and strictly v1-only
	{
		Ctree legacy;
		tree_node *r = legacy.new_root(5, "root");

		r->type = 1;
		r->property = 2;
		std::string v1;
		std::string v2;
		Ctree dec;
		Ctree dec2;

		legacy.new_child(r, 6, "child");
		check(Ctree_codec::encode(legacy, v1) && v1.find("tree-codec/1\n") == 0, "v1 encode header");
		check(Ctree_codec::decode(v1, dec) && dec.root_count() == 1 &&
			dec.root(0)->value == 5 && dec.root(0)->label == "root" &&
			dec.root(0)->type == 1 && dec.root(0)->property == 2, "v1 decode roundtrip");
		check(Ctree_codec::encode_v2(legacy, v2) && v2.find("tree-codec/2\n") == 0, "v2 encode header");
		check(!Ctree_codec::decode(v2, dec, &err), "v1 decode rejects v2");
		check(v1.find("tree-codec/2") == std::string::npos, "v1 output stays v1");
		check(!Ctree_codec::decode_v2(v1, dec, &err), "decode_v2 rejects v1");
		check(Ctree_codec::decode_auto(v1, dec) && dec.root_count() == 1 &&
			dec.root(0)->value == 5 && dec.root(0)->label == "root", "decode_auto v1");
		check(Ctree_codec::decode_auto(v2, dec2) && dec2.root_count() == 1 &&
			dec2.root(0)->value == 5 && dec2.root(0)->label == "root" &&
			dec2.root(0)->payload.is_none() && dec2.root(0)->child(0)->value == 6,
			"decode_auto v2 legacy payload");
		check(Ctree_generic::equal(legacy.root(0), dec2.root(0), nullptr, tree_match_all),
			"v2 legacy roundtrip equal");
		check(!Ctree_codec::decode_auto(std::string("tree-codec/9\nroots 0\n"), dec, &err) &&
			err == "bad header", "decode_auto bad header");
		check(!Ctree_codec::decode_auto(std::string(""), dec, &err) && err == "bad header",
			"decode_auto empty");
	}

	// rich payload tree roundtrip through v2 with registry
	{
		Ctree t;
		tree_node *r = t.new_root(tree_payload::make_int(10), "root");

		r->type = 1;
		r->property = -2;
		tree_node *b = t.new_child(r, tree_payload::make_bool(true), "bool");
		tree_node *u = t.new_child(r, tree_payload::make_uint(ULLONG_MAX), "uint");
		tree_node *re = t.new_child(r, tree_payload::make_real(-0.0), "real");
		tree_node *s = t.new_child(r, tree_payload::make_string(std::string("a\0b\n", 4)), "str");
		tree_node *by = t.new_child(r, tree_payload::make_bytes(std::string("\xff\0\x01", 3)), "bytes");
		Udata ud;
		tree_node *un;
		Point pt;
		tree_node *cp;
		std::string v2;
		Ctree dec;
		std::string v2b;
		tree_node *legacy;

		legacy = t.new_child(r, 77, "legacy");
		legacy->type = 5;
		legacy->property = -6;
		legacy->data.data.ll = 123;
		ud = Udata();
		ud.type = UdataType::int_i;
		ud.data.i = -9;
		ud.len = 3;
		un = t.new_child(r, tree_payload::make_udata(ud), "udata-int");
		{
			std::string us = "u\nstr";
			Udata su;

			su = Udata();
			su.type = UdataType::std_string_ss;
			su.data.ss = &us;
			su.len = 11;
			t.new_child(un, tree_payload::make_udata(su), "udata-str");
		}
		{
			char buf[3] = { 'a', '\0', 'b' };
			Udata bu;

			bu = Udata();
			bu.type = UdataType::buffer;
			bu.data.buffer.start = buf;
			bu.data.buffer.end = buf + 3;
			bu.len = 3;
			t.new_child(un, tree_payload::make_udata(bu), "udata-buf");
		}
		pt.x = 4;
		pt.y = 5;
		cp = t.new_child(un, tree_payload::make_custom(&pt, sizeof(Point), &point_ops, false), "custom");
		check(b != nullptr && u != nullptr && re != nullptr && s != nullptr && by != nullptr &&
			legacy != nullptr && un != nullptr && cp != nullptr, "codec v2 tree built");

		check(Ctree_codec::encode_v2(t, v2) && v2.find("tree-codec/2\nroots 1\n") == 0,
			"v2 encode rich tree");
		check(Ctree_codec::encode_v2(t.root(0), out) && out == v2, "v2 encode single root equals forest");
		check(Ctree_codec::decode_v2(v2, dec, &err, 1000000, &reg), "v2 decode rich tree");
		check(dec.root_count() == 1 && dec.root(0)->sub_node_count() == 7, "v2 decode shape");
		check(dec.root(0)->payload == tree_payload::make_int(10) &&
			dec.root(0)->label == "root" && dec.root(0)->type == 1 && dec.root(0)->property == -2,
			"v2 decode root fields");
		check(dec.root(0)->child(0)->payload == tree_payload::make_bool(true) &&
			dec.root(0)->child(1)->payload == tree_payload::make_uint(ULLONG_MAX) &&
			dec.root(0)->child(2)->payload == tree_payload::make_real(-0.0) &&
			dec.root(0)->child(3)->payload == tree_payload::make_string(std::string("a\0b\n", 4)) &&
			dec.root(0)->child(4)->payload == tree_payload::make_bytes(std::string("\xff\0\x01", 3)),
			"v2 decode scalar/string/bytes payloads");
		check(dec.root(0)->child(5)->payload.is_none() && dec.root(0)->child(5)->value == 77 &&
			dec.root(0)->child(5)->label == "legacy" && dec.root(0)->child(5)->type == 5 &&
			dec.root(0)->child(5)->property == -6 && dec.root(0)->child(5)->data.data.ll == 0,
			"v2 decode legacy node fields (data not serialized)");
		{
			Udata uout;

			check(dec.root(0)->child(6)->payload.is_udata() &&
				dec.root(0)->child(6)->get_udata(uout) && uout.type == UdataType::int_i &&
				uout.data.i == -9 && uout.len == 3, "v2 decode udata int + len");
			check(dec.root(0)->child(6)->child(0)->get_udata(uout) &&
				uout.type == UdataType::std_string_ss && uout.data.ss != nullptr &&
				*uout.data.ss == "u\nstr" && uout.len == 11, "v2 decode udata string");
			check(dec.root(0)->child(6)->child(1)->get_udata(uout) &&
				uout.type == UdataType::buffer && uout.len == 3 &&
				(uout.data.buffer.end != nullptr) &&
				(size_t)((const char *)uout.data.buffer.end - (const char *)uout.data.buffer.start) == 3,
				"v2 decode udata buffer");
			check(dec.root(0)->child(6)->child(2)->payload.kind() == TreePayloadKind::custom &&
				dec.root(0)->child(6)->child(2)->payload.is_owned() &&
				dec.root(0)->child(6)->child(2)->payload == t.root(0)->child(6)->child(2)->payload,
				"v2 decode custom owned payload");
		}
		check(Ctree_generic::equal(t.root(0), dec.root(0), nullptr, tree_match_all),
			"v2 rich roundtrip equal");
		check(Ctree_codec::encode_v2(dec, v2b) && v2b == v2, "v2 re-encode canonical");
		check(Ctree_codec::decode_auto(v2, dec, &err, 1000000, &reg) &&
			Ctree_generic::equal(t.root(0), dec.root(0), nullptr, tree_match_all),
			"decode_auto v2 rich");
		// empty forest
		{
			Ctree empty;
			Ctree de;

			check(Ctree_codec::encode_v2(empty, out) && out == "tree-codec/2\nroots 0\n",
				"v2 empty forest encode");
			check(Ctree_codec::decode_v2(out, de) && de.root_count() == 0 && de.empty(),
				"v2 empty forest decode");
		}
	}

	// custom payloads require registry; missing registry fails and clears out
	{
		Ctree t;
		Point pt;
		Ctree dec;
		Ctree existing;

		pt.x = 1;
		pt.y = 2;
		t.new_root(tree_payload::make_custom(&pt, sizeof(Point), &point_ops, false));
		check(Ctree_codec::encode_v2(t, out), "v2 custom encode");
		existing.new_root(tree_payload::make_int(1));
		check(!Ctree_codec::decode_v2(out, existing, &err) && existing.empty(),
			"v2 custom without registry fails and clears out");
		check(err.find("registry") != std::string::npos, "v2 custom registry error");
		check(!Ctree_codec::decode_auto(out, dec, &err) && dec.empty(), "decode_auto v2 custom needs registry");
		check(Ctree_codec::decode_auto(out, dec, &err, 1000000, &reg) && dec.root_count() == 1,
			"decode_auto v2 custom with registry");
	}

	// runtime-only / failing payloads make encode_v2 fail with out cleared
	{
		Ctree t;
		int local = 0;
		Object obj;
		std::wstring ws = L"w";
		Udata u;
		Point pt;
		std::string big(600000, 'q');

		t.new_root(tree_payload::make_int(1));
		t.root(0)->set_payload(tree_payload::make_pointer(&local));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode pointer payload fails");
		t.root(0)->set_payload(tree_payload::make_object(&obj));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode object payload fails");
		t.root(0)->set_payload(tree_payload::make_wstring(L"x"));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode wstring payload fails");
		u = Udata();
		u.type = UdataType::void_p;
		u.data.p = &local;
		t.root(0)->set_payload(tree_payload::make_udata(u));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode udata pointer fails");
		t.root(0)->set_payload(tree_payload::make_custom(&pt, sizeof(Point), &point_no_text_ops, false));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode custom no to_text fails");
		t.root(0)->set_payload(tree_payload::make_string(big));
		check(!Ctree_codec::encode_v2(t, out) && out.empty(), "v2 encode oversized payload fails");
		t.root(0)->set_payload(tree_payload::make_int(2));
		{
			Ctree with_null;

			with_null.new_root(tree_payload::make_int(1));
			with_null.list.push_back(nullptr);
			check(!Ctree_codec::encode_v2(with_null, out) && out.empty(), "v2 encode null root fails");
		}
		(void)ws;
	}

	// malformed v2 documents
	{
		Ctree dec;
		std::string base = "tree-codec/2\nroots 1\nnode 1 0 0 0 - none -\n";

		check(Ctree_codec::decode_v2(base, dec), "v2 minimal valid");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 - none -\n", dec, &err),
			"v2 missing field rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none - extra\n", dec, &err),
			"v2 extra field rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - bogus -\n", dec, &err),
			"v2 bad payload tag rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - i64 x\n", dec, &err),
			"v2 bad payload text rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none x\n", dec, &err),
			"v2 none payload bad text");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none 62 63\n", dec, &err),
			"v2 payload split into extra fields");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 -\n", dec, &err),
			"v2 6-field v1 line rejected");
		check(!Ctree_codec::decode_v2("tree-codec/1\nroots 1\nnode 1 0 0 0 - none -\n", dec, &err),
			"v2 wrong header rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 2\nnode 1 0 0 0 - none -\n", dec, &err),
			"v2 missing root rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none -\nnode 2 0 0 0 - none -\n", dec, &err),
			"v2 extra root rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 2 - none -\nnode 2 1 0 0 - none -\n", dec, &err),
			"v2 missing child rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none -\n", dec, &err, 0),
			"v2 max_nodes limit");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\n node 1 0 0 0 - none -\n", dec, &err),
			"v2 leading whitespace rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 - none - \n", dec, &err),
			"v2 trailing whitespace rejected");
		check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 0 zz none -\n", dec, &err),
			"v2 bad label rejected");
		check(Ctree_codec::decode_v2("tree-codec/2\r\nroots 1\r\nnode 1 0 0 0 - i64 7\r\n", dec) &&
			dec.root(0)->payload == tree_payload::make_int(7), "v2 CRLF accepted");
		check(Ctree_codec::decode_v2("\ntree-codec/2\n\nroots 1\nnode 1 0 0 0 - none -\n", dec),
			"v2 blank lines accepted");
		check(Ctree_codec::decode_auto("tree-codec/1\nroots 1\nnode 1 0 0 0 -\n", dec), "decode_auto v1 minimal");
	}
	// deep chain v2
	{
		Ctree deep;
		tree_node *root = deep.new_root(tree_payload::make_int(0));
		tree_node *cur = root;
		std::string text;
		Ctree dec;
		int i;

		for (i = 1; i < 2000; ++i) cur = deep.new_child(cur, tree_payload::make_int(i));
		check(Ctree_codec::encode_v2(deep, text) && Ctree_codec::decode_v2(text, dec) &&
			dec.size() == 2000 && dec.root(0)->payload == tree_payload::make_int(0),
			"v2 deep chain roundtrip");
	}
}


// ---- G7: tree-db/2 payload persistence ------------------------------------

static void test_db_v2()
{
	tree_payload_registry reg;
	std::string out;
	std::string err;

	check(reg.add(&point_ops), "db v2 registry add point");
	check(std::string(Ctree_db::format()) == "tree-db/1", "db v1 format");
	check(std::string(Ctree_db::format_v2()) == "tree-db/2", "db v2 format");

	// empty store formats
	{
		Ctree_db empty;
		Ctree_db loaded;

		check(empty.serialize(out) && out == "tree-db/1\ncount 0\n", "db v1 empty unchanged");
		check(empty.serialize_v2(out) && out == "tree-db/2\ncount 0\n", "db v2 empty");
		check(empty.deserialize_auto(out, &err) && empty.empty(), "db v2 empty auto");
		check(loaded.deserialize_auto("tree-db/1\ncount 0\n") && loaded.empty(), "db v1 empty auto");
		check(!loaded.deserialize_v2("tree-db/1\ncount 0\n", &err) &&
			err.find("bad header") != std::string::npos, "db deserialize_v2 rejects v1");
		check(!loaded.deserialize("tree-db/2\ncount 0\n", &err) &&
			err.find("bad header") != std::string::npos, "db deserialize rejects v2");
		check(!loaded.deserialize_auto("tree-db/9\ncount 0\n", &err) && err == "bad header",
			"db auto bad header");
	}

	// payload add/get/set/clear/copy + legacy compatibility
	{
		Ctree_db db;
		Ctree_db_node rec;
		Point *pt = new Point();
		long long b = 0;
		long long c = 0;
		long long d = 0;
		Udata ud;
		tree_payload p;

		pt->x = 6;
		pt->y = 7;
		ud = Udata();
		ud.type = UdataType::int_i;
		ud.data.i = -9;
		ud.len = 2;
		b = db.add_root(100, "root", 1, 2);
		c = db.add_child(b, tree_payload::make_int(-7), "a", 3, 4);
		d = db.add_child(b, tree_payload::make_string("hello\n"), "b");
		db.add_child(c, tree_payload::make_udata(ud), "udata");
		db.add_child(c, tree_payload::make_custom(pt, sizeof(Point), &point_ops, true), "custom");
		db.add_child(d, tree_payload::make_bytes(std::string("\x00\xff", 2)), "bytes");
		check(b > 0 && c > 0 && d > 0 && db.size() == 6, "db payload add");
		check(db.get_node(b, rec) && rec.value == 100 && rec.label == "root" &&
			rec.type == 1 && rec.property == 2 && rec.payload.is_none(), "db legacy node payload none");
		check(db.get_node(c, rec) && rec.value == 0 && rec.payload == tree_payload::make_int(-7) &&
			rec.type == 3 && rec.property == 4 && rec.label == "a", "db payload node fields");
		check(db.get_node(d, rec) && rec.payload == tree_payload::make_string("hello\n"),
			"db string payload");
		check(db.get_payload(c, p) && p == tree_payload::make_int(-7), "db get_payload");
		check(db.payload_of(c) != nullptr && *db.payload_of(c) == tree_payload::make_int(-7) &&
			db.payload_of(999) == nullptr, "db payload_of");
		check(db.get_node((long long)(c + 1), rec) && rec.label == "b", "db child ids sequential");
		{
			long long uid = db.add_child(c, tree_payload::make_udata(ud), "u2");
			Ctree_db_node urec;

			check(uid > 0 && db.get_node(uid, urec) && urec.payload.is_udata(), "db add Udata payload");
			{
				Udata uout;

				check(urec.payload.get_udata(uout) && uout.data.i == -9 && uout.len == 2,
					"db stored Udata payload");
			}
		}
		// returned record payload is a copy and does not alias the store
		rec.payload = tree_payload::make_int(12345);
		check(db.get_payload(c, p) && p == tree_payload::make_int(-7), "db get_node payload copy");
		// set/clear payload
		check(db.set_payload(c, tree_payload::make_string("new")), "db set_payload lvalue");
		check(db.get_payload(c, p) && p == tree_payload::make_string("new"), "db set_payload value");
		check(db.set_payload(c, tree_payload::make_string("mv")), "db set_payload rvalue");
		check(db.get_payload(c, p) && p == tree_payload::make_string("mv"), "db set_payload rvalue value");
		check(db.clear_payload(c) && db.get_payload(c, p) && p.is_none(), "db clear_payload");
		check(!db.set_payload(999, tree_payload::make_int(1)) &&
			!db.set_payload(999, tree_payload()) &&
			!db.get_payload(999, p) && !db.clear_payload(999), "db payload accessors unknown");
		// legacy update preserves payload
		check(db.set_payload(c, tree_payload::make_int(-7)), "db restore payload");
		check(db.update_node(c, 55, "a2", 8, 9), "db legacy update payload node");
		check(db.set_value(c, 56) && db.set_label(c, "a3"), "db set value/label payload node");
		check(db.get_node(c, rec) && rec.value == 56 && rec.label == "a3" &&
			rec.payload == tree_payload::make_int(-7), "db legacy updates preserve payload");
		// copy/assignment deep-copy payloads (owned custom cloned)
		{
			Ctree_db copy = db;
			Ctree_db assigned;

			assigned = db;
			check(copy.size() == db.size() && assigned.size() == db.size(), "db payload copy sizes");
			check(copy.set_payload(c, tree_payload::make_string("copy-only")), "db copy set payload");
			check(db.get_payload(c, p) && p == tree_payload::make_int(-7), "db copy independent payload");
			check(assigned.get_payload(c, p) && p == tree_payload::make_int(-7),
				"db assigned independent payload");
		}
	}

	// v1 serialize refuses payloads; v2 roundtrip; v1-only behavior
	{
		Ctree_db db;
		Ctree_db_node rec;
		Point *pt = new Point();
		Udata ud;
		std::string v2a;
		std::string v2b;
		Ctree_db loaded;

		pt->x = -2;
		pt->y = 9;
		ud = Udata();
		ud.type = UdataType::std_string_ss;
		ud.data.ss = nullptr;
		ud.len = 4;
		db.add_root(10, "root", 1, -1);
		{
			long long a = db.add_child(1, tree_payload::make_int(42), "a", 2, 3);

			db.add_child(a, tree_payload::make_udata(ud), "ud-null");
			db.add_child(a, tree_payload::make_custom(pt, sizeof(Point), &point_ops, true), "pt");
		}
		db.add_root(tree_payload::make_bool(false), "bool");
		db.add_root(tree_payload::make_uint(ULLONG_MAX), "uint");
		db.add_root(tree_payload::make_real(-0.0), "real");
		db.add_root(tree_payload::make_string(std::string("x\0y\n", 4)), "str");
		db.add_root(tree_payload::make_bytes(std::string("\xff", 1)), "bytes");
		check(db.size() == 9, "db v2 tree size");
		check(!db.serialize(out) && out.empty(), "db v1 serialize refuses payload store");
		check(db.serialize_v2(v2a) && v2a.find("tree-db/2\ncount 9\n") == 0, "db v2 serialize header");
		{
			Ctree_db fresh;

			check(fresh.deserialize_v2(v2a, &err, 1000000, &reg), "db v2 deserialize");
			check(fresh.size() == 9 && fresh.root_count() == 6, "db v2 shape");
			{
				Ctree_db_node r1;
				Ctree_db_node r2;
				Ctree_db_node r3;

				check(fresh.get_node(1, r1) && r1.value == 10 && r1.label == "root" &&
					r1.payload.is_none() && r1.type == 1 && r1.property == -1, "db v2 legacy root");
				check(fresh.get_node(2, r2) && r2.parent == 1 && r2.payload == tree_payload::make_int(42) &&
					r2.label == "a" && r2.type == 2 && r2.property == 3, "db v2 int child");
				check(fresh.get_node(3, r3) && r3.parent == 2 && r3.payload.is_udata(), "db v2 udata child");
				{
					Udata uout;

					check(r3.payload.get_udata(uout) && uout.type == UdataType::std_string_ss &&
						uout.data.ss == nullptr && uout.len == 4, "db v2 udata null preserved");
				}
				check(fresh.get_node(4, r3) && r3.parent == 2 &&
					r3.payload.kind() == TreePayloadKind::custom && r3.payload.is_owned() &&
					((const Point *)r3.payload.custom_data())->x == -2 &&
					((const Point *)r3.payload.custom_data())->y == 9, "db v2 custom owned preserved");
				check(fresh.get_node(5, r3) && r3.payload == tree_payload::make_bool(false), "db v2 bool");
				check(fresh.get_node(6, r3) && r3.payload == tree_payload::make_uint(ULLONG_MAX), "db v2 uint");
				check(fresh.get_node(7, r3) && r3.payload == tree_payload::make_real(-0.0), "db v2 real");
				check(fresh.get_node(8, r3) && r3.payload == tree_payload::make_string(std::string("x\0y\n", 4)),
					"db v2 string");
				check(fresh.get_node(9, r3) && r3.payload == tree_payload::make_bytes(std::string("\xff", 1)),
					"db v2 bytes");
			}
			check(fresh.serialize_v2(v2b) && v2b == v2a, "db v2 re-serialize canonical");
			check(fresh.validate(), "db v2 loaded validate");
			{
				std::vector<long long> ids;

				check(fresh.find_value(10, ids) == 1 && ids[0] == 1, "db v2 legacy value index");
				check(fresh.find_label("root", ids) == 1 && ids[0] == 1, "db v2 label index");
			}
			check(Ctree_db::format_v2() != nullptr, "db v2 format pointer");
		}
		// missing registry for custom payload fails atomically
		{
			Ctree_db keep;
			Ctree_db target;
			std::string before;

			keep.add_root(tree_payload::make_int(1), "keep");
			target.add_root(tree_payload::make_int(2), "target");
			keep.serialize_v2(before);
			check(!target.deserialize_v2(v2a, &err) && err.find("registry") != std::string::npos,
				"db v2 custom requires registry");
			check(target.size() == 1 && target.get_node(1, rec) && rec.label == "target",
				"db v2 failed decode atomic");
			check(target.serialize_v2(out) && out != before, "db v2 failed decode kept target");
			check(!target.deserialize_auto(v2a, &err) && target.size() == 1 &&
				target.get_node(1, rec) && rec.label == "target", "db auto v2 custom requires registry atomic");
			check(target.deserialize_auto(v2a, &err, 1000000, &reg) && target.size() == 9,
				"db auto v2 with registry");
		}
		// v1 auto compatibility: a legacy DB auto-decodes via deserialize_auto
		{
			Ctree_db legacy;
			Ctree_db target;
			std::string v1;

			legacy.add_root(7, "legacy-root");
			legacy.serialize(v1);
			check(target.deserialize_auto(v1, &err) && target.size() == 1 &&
				target.get_node(1, rec) && rec.value == 7 && rec.payload.is_none(),
				"db auto v1 legacy");
			check(!target.deserialize_v2(v1, &err), "db v2 decode rejects v1");
		}
	}

	// runtime-only payloads: in-memory ok, v2 serialize/save fail cleanly
	{
		Ctree_db db;
		int local = 0;

		db.add_root(tree_payload::make_pointer(&local));
		check(db.serialize_v2(out) == false && out.empty(), "db v2 serialize pointer fails");
		check(!db.save_file("/tmp/iwant_tree_db_g7_should_not_exist.dat", &err) && !err.empty(),
			"db save pointer payload fails");
	}

	// malformed v2 documents
	{
		Ctree_db dec;
		std::string base = "tree-db/2\ncount 1\nnode 1 0 0 0 0 - i64 5\n";

		check(dec.deserialize_v2(base, &err) && dec.size() == 1 &&
			dec.payload_of(1) != nullptr && dec.payload_of(1)->as_int() == 5,
			"db v2 minimal");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - i64\n", &err),
			"db v2 missing payload columns");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - none - extra\n", &err),
			"db v2 extra column");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - bogus -\n", &err),
			"db v2 bad payload tag");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - i64 x\n", &err),
			"db v2 bad payload text");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 -\n", &err),
			"db v2 7-column v1 line");
		check(!dec.deserialize_v2("tree-db/2\ncount 2\nnode 1 0 0 0 0 - none -\n", &err),
			"db v2 missing nodes");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - none -\nnode 2 0 0 0 0 - none -\n", &err),
			"db v2 extra node");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 - none -\n", &err, 0),
			"db v2 max_nodes limit");
		check(!dec.deserialize_v2("tree-db/2\ncount 1\nnode 1 0 0 0 0 zz none -\n", &err),
			"db v2 bad label");
		check(!dec.deserialize_v2(" tree-db/2\ncount 0\n", &err), "db v2 leading space");
		check(dec.deserialize_v2("tree-db/2\r\ncount 1\r\nnode 1 0 0 0 0 - string 6162\r\n", &err) &&
			dec.payload_of(1) != nullptr && dec.payload_of(1)->string_value() == "ab",
			"db v2 CRLF");
		check(dec.deserialize_v2("\ntree-db/2\n\ncount 1\nnode 1 0 0 0 0 - none -\n", &err),
			"db v2 blank lines");
	}

	// save_file/load_file auto-format and registry
	{
		const char *path = "/tmp/iwant_tree_db_g7_payload.dat";
		Ctree_db db;
		Ctree_db loaded;
		Ctree_db legacy;
		Point *pt = new Point();
		std::string text;

		pt->x = 3;
		pt->y = 4;
		std::remove(path);
		db.add_root(1, "root");
		db.add_child(1, tree_payload::make_int(11), "int");
		db.add_child(1, tree_payload::make_custom(pt, sizeof(Point), &point_ops, true), "pt");
		check(db.save_file(path, &err) && err.empty(), "db save payload v2");
		{
			std::FILE *fp = std::fopen(path, "rb");
			char head[16] = { 0 };

			check(fp != nullptr && std::fread(head, 1, 9, fp) == 9 &&
				std::memcmp(head, "tree-db/2", 9) == 0, "db save payload writes v2 header");
			if (fp != nullptr) std::fclose(fp);
		}
		check(!loaded.load_file(path, &err) && err.find("registry") != std::string::npos,
			"db load v2 custom without registry fails");
		check(loaded.load_file(path, &err, &reg) && err.empty() && loaded.size() == 3 &&
			loaded.payload_of(2) != nullptr && loaded.payload_of(2)->as_int() == 11 &&
			loaded.payload_of(3) != nullptr && loaded.payload_of(3)->kind() == TreePayloadKind::custom &&
			((const Point *)loaded.payload_of(3)->custom_data())->x == 3 &&
			((const Point *)loaded.payload_of(3)->custom_data())->y == 4, "db load v2 payload with registry");
		// legacy store still saves as v1 and loads via auto
		legacy.add_root(5, "legacy");
		check(legacy.save_file(path, &err) && err.empty(), "db save legacy v1");
		{
			std::FILE *fp = std::fopen(path, "rb");
			char head[16] = { 0 };

			check(fp != nullptr && std::fread(head, 1, 9, fp) == 9 &&
				std::memcmp(head, "tree-db/1", 9) == 0, "db save legacy writes v1 header");
			if (fp != nullptr) std::fclose(fp);
		}
		check(loaded.load_file(path, &err, &reg) && loaded.size() == 1 &&
			loaded.payload_of(1)->is_none(), "db load legacy v1 auto");
		// overwrite existing file with payload v2 through load and re-save
		check(db.save_file(path, &err) && loaded.load_file(path, &err, &reg) &&
			loaded.serialize_v2(text) && db.serialize_v2(out) && text == out,
			"db save/load v2 roundtrip canonical");
		std::remove(path);
		check(!db.save_file("", &err) && !err.empty() && !loaded.load_file("", &err) && !err.empty(),
			"db v2 empty path errors");
	}
}



// ---- G9: generic ordered map Ctree_map<K,V,Compare> + Ctree_payload_map ----

struct MapDescLess
{
	bool operator () (long long a, long long b) const { return a > b; }
};

struct MapPointLess
{
	bool operator () (const Point &a, const Point &b) const
	{
		if (a.x != b.x) return a.x < b.x;
		return a.y < b.y;
	}
};

static int map_payload_point_yx_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	const Point *pa = (const Point *)a.custom_data();
	const Point *pb = (const Point *)b.custom_data();

	(void)ctx;
	if (a.kind() != TreePayloadKind::custom || b.kind() != TreePayloadKind::custom ||
		a.custom_size() != sizeof(Point) || b.custom_size() != sizeof(Point) ||
		pa == nullptr || pb == nullptr)
	{
		return a.compare(b);
	}
	if (pa->y != pb->y) return (pa->y < pb->y) ? -1 : 1;
	if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
	return 0;
}

static int map_payload_object_name_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	Object *oa = a.object();
	Object *ob = b.object();

	(void)ctx;
	if (oa == nullptr || ob == nullptr) return a.compare(b);
	if (oa->name != ob->name) return (oa->name < ob->name) ? -1 : 1;
	return a.compare(b);
}

static int map_payload_intptr_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	const int *pa = (const int *)a.pointer();
	const int *pb = (const int *)b.pointer();

	(void)ctx;
	if (a.kind() != TreePayloadKind::pointer || b.kind() != TreePayloadKind::pointer ||
		pa == nullptr || pb == nullptr)
	{
		return a.compare(b);
	}
	if (*pa != *pb) return (*pa < *pb) ? -1 : 1;
	return a.compare(b);
}

static tree_payload make_map_key(long long k, int form)
{
	if (form == 1 && k >= 0) return tree_payload::make_uint((unsigned long long)k);
	if (form == 2)
	{
		Udata u;

		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = (int)k;
		return tree_payload::make_udata(u);
	}
	return tree_payload::make_int(k);
}

static void test_generic_map()
{
	typedef Ctree_map<int, std::string> IntMap;

	// ---- basic int -> string map ----
	{
		IntMap m;
		std::string sv;
		int ik = 0;

		check(m.empty() && m.size() == 0 && m.height() == 0 && m.validate(), "map: empty state");
		check(!m.find(1) && !m.contains(1) && m.count(1) == 0, "map: empty queries");
		check(!m.get(1, sv) && !m.min(ik, sv) && !m.max(ik, sv) && !m.kth(0, ik, sv),
			"map: empty outs");
		check(!m.erase(1), "map: empty erase");
		check(m.insert(2, "two") && m.insert(1, "one") && m.insert(3, "three"), "map: insert");
		check(!m.insert(2, "TWO"), "map: duplicate insert rejected");
		check(m.get(2, sv) && sv == "two" && m.contains(2) && m.find(2) != nullptr &&
			*m.find(2) == "two", "map: duplicate keeps value");
		check(m.size() == 3 && m.height() == 2 && m.validate(), "map: size/height/validate");
		check(m.insert_or_assign(2, "deux") == false && m.get(2, sv) && sv == "deux",
			"map: insert_or_assign replace");
		check(m.insert_or_assign(4, "four") == true && m.size() == 4 && m.validate(),
			"map: insert_or_assign insert");
		check(m[1] == "one", "map: operator[] existing");
		m[5] = "five";
		check(m.size() == 5 && m[5] == "five" && m.validate(), "map: operator[] insert");
		check(m.min(ik, sv) && ik == 1 && sv == "one" && m.max(ik, sv) && ik == 5 &&
			sv == "five", "map: min/max");
		check(m.floor(3, ik, sv) && ik == 3 && sv == "three" && !m.floor(0, ik, sv), "map: floor");
		check(m.ceil(3, ik, sv) && ik == 3 && !m.ceil(6, ik, sv), "map: ceil");
		check(m.predecessor(3, ik, sv) && ik == 2 && sv == "deux" &&
			!m.predecessor(1, ik, sv), "map: predecessor");
		check(m.successor(3, ik, sv) && ik == 4 && !m.successor(5, ik, sv), "map: successor");
		check(m.kth(0, ik, sv) && ik == 1 && m.kth(4, ik, sv) && ik == 5 &&
			!m.kth(5, ik, sv), "map: kth");
		check(m.rank(3) == 2 && m.rank(0) == 0 && m.rank(99) == 5, "map: rank");
		{
			std::vector<std::pair<int, std::string> > pairs;
			std::vector<int> keys;
			std::vector<std::string> vals;

			m.inorder(pairs);
			m.inorder_keys(keys);
			m.inorder_values(vals);
			check(pairs.size() == 5 && keys.size() == 5 && vals.size() == 5 &&
				keys[0] == 1 && keys[1] == 2 && keys[2] == 3 && keys[3] == 4 &&
				keys[4] == 5 && pairs[1].second == "deux" && vals[4] == "five",
				"map: inorder/keys/values");
		}
		{
			int before_key = 12345;
			std::string before_val = "keep";

			check(!m.floor(0, before_key, before_val) && before_key == 12345 &&
				before_val == "keep", "map: floor failure keeps out");
			check(!m.ceil(99, before_key, before_val) && before_key == 12345 &&
				before_val == "keep", "map: ceil failure keeps out");
		}
		{
			IntMap copy = m;
			IntMap assigned;
			IntMap moved(std::move(copy));
			IntMap moved2;

			check(assigned.empty(), "map: default empty for assign");
			assigned = m;
			check(copy.empty() && moved.size() == 5 && moved.validate() &&
				moved.get(3, sv) && sv == "three", "map: move ctor");
			check(assigned.size() == 5 && assigned.validate() && assigned.get(4, sv) &&
				sv == "four", "map: copy assign");
			check(assigned.erase(4) && !assigned.contains(4) && m.contains(4) &&
				m.validate() && assigned.validate(), "map: copy independence");
			moved2 = std::move(moved);
			check(moved.empty() && moved2.size() == 5 && moved2.validate(), "map: move assign");
			assigned = assigned;
			check(assigned.size() == 4 && assigned.validate(), "map: self assign");
		}
		check(m.erase(1) && m.erase(5) && m.validate(), "map: erase leaves");
		check(m.erase(2) && m.validate() && m.size() == 2, "map: erase with children");
		check(m.erase(3) && m.validate() && m.erase(4) && m.empty() && m.validate(),
			"map: erase all");
	}
	// ---- sorted inserts (AVL bound) and erase all ----
	{
		Ctree_map<int, int> m;
		int i;

		for (i = 1; i <= 31; ++i) check(m.insert(i, i * 10), "map: sorted insert");
		check(m.size() == 31 && m.height() <= 6 && m.validate(), "map: sorted AVL bound");
		for (i = 1; i <= 31; i += 2) check(m.erase(i) && m.validate(), "map: erase odd");
		for (i = 2; i <= 31; i += 2) check(m.erase(i) && m.validate(), "map: erase even");
		check(m.empty() && m.height() == 0, "map: erase all sorted");
	}
	// ---- descending comparator ----
	{
		Ctree_map<long long, long long, MapDescLess> m;
		long long k = 0;
		long long v = 0;
		std::vector<long long> keys;

		check(m.insert(3, 30) && m.insert(1, 10) && m.insert(5, 50) && m.insert(2, 20) &&
			m.insert(4, 40) && m.validate(), "map: desc insert");
		m.inorder_keys(keys);
		check(keys.size() == 5 && keys[0] == 5 && keys[1] == 4 && keys[2] == 3 &&
			keys[3] == 2 && keys[4] == 1, "map: desc inorder");
		check(m.min(k, v) && k == 5 && m.max(k, v) && k == 1, "map: desc min/max");
		check(m.kth(0, k, v) && k == 5 && m.kth(4, k, v) && k == 1, "map: desc kth");
		check(m.rank(3) == 2 && m.rank(5) == 0 && m.rank(1) == 4, "map: desc rank");
		check(m.predecessor(3, k, v) && k == 4, "map: desc predecessor");
		check(m.successor(3, k, v) && k == 2, "map: desc successor");
		check(m.floor(3, k, v) && k == 3 && m.ceil(3, k, v) && k == 3,
			"map: desc floor/ceil present");
		check(m.erase(3) && m.validate(), "map: desc erase");
	}
	// ---- string keys + Point keys/values ----
	{
		Ctree_map<std::string, int> m;
		std::string sk;
		int iv = 0;

		check(m.insert("banana", 2) && m.insert("apple", 1) && m.insert("cherry", 3) &&
			m.validate(), "map: string insert");
		check(m.get("banana", iv) && iv == 2, "map: string get");
		check(m.floor("b", sk, iv) && sk == "apple", "map: string floor");
		check(m.ceil("b", sk, iv) && sk == "banana", "map: string ceil");
		check(m.predecessor("banana", sk, iv) && sk == "apple", "map: string predecessor");
		check(m.successor("banana", sk, iv) && sk == "cherry", "map: string successor");
		check(m.rank("banana") == 1 && m.kth(2, sk, iv) && sk == "cherry",
			"map: string rank/kth");
	}
	{
		Ctree_map<Point, int, MapPointLess> m;
		Point p1, p2, p3, p4;
		Point ok;
		int v = 0;
		std::vector<std::pair<Point, int> > out;

		p1.x = 2; p1.y = 1;
		p2.x = 1; p2.y = 3;
		p3.x = 2; p3.y = 1;
		p4.x = 2; p4.y = 0;
		check(m.insert(p1, 10) && m.insert(p2, 20) && !m.insert(p3, 30) &&
			m.insert(p4, 40) && m.size() == 3 && m.validate(), "map: Point insert/duplicate");
		check(m.get(p3, v) && v == 10 && m.find(p2) != nullptr && *m.find(p2) == 20,
			"map: Point get/find");
		m.inorder(out);
		check(out.size() == 3 && out[0].first.x == 1 && out[0].first.y == 3 &&
			out[1].first.x == 2 && out[1].first.y == 0 && out[2].first.x == 2 &&
			out[2].first.y == 1, "map: Point ordering");
		check(m.predecessor(p4, ok, v) && ok.x == 1 && ok.y == 3, "map: Point predecessor");
		check(m.floor(p1, ok, v) && ok.x == 2 && ok.y == 1, "map: Point floor");
		check(m.erase(p2) && m.size() == 2 && m.validate(), "map: Point erase");
	}
	// ---- validate detects corruption (repair afterwards) ----
	{
		IntMap m;
		IntMap::Node *r;
		int i;

		for (i = 1; i <= 7; ++i) m.insert(i, std::to_string(i));
		check(m.validate(), "map: validate base");
		r = m.root;
		check(r != nullptr, "map: root present");
		if (r != nullptr && r->left != nullptr && r->right != nullptr &&
			r->right->right != nullptr)
		{
			IntMap::Node *left = r->left;
			IntMap::Node *leaf = r->right->right;
			int saved_height = r->height;
			size_t saved_size = r->size;
			int saved_key = leaf->key;

			r->height = saved_height + 1;
			check(!m.validate(), "map: validate bad height");
			r->height = saved_height;
			r->size = saved_size + 1;
			check(!m.validate(), "map: validate bad size");
			r->size = saved_size;
			check(m.validate(), "map: validate repaired size");
			left->parent = nullptr;
			check(!m.validate(), "map: validate bad parent");
			left->parent = r;
			leaf->key = 1;
			check(!m.validate(), "map: validate bad order");
			leaf->key = saved_key;
			check(m.validate(), "map: validate repaired order");
			leaf->left = r;
			check(!m.validate(), "map: validate cycle");
			leaf->left = nullptr;
			leaf->left = left;
			check(!m.validate(), "map: validate shared node");
			leaf->left = nullptr;
			check(m.validate(), "map: validate fully repaired");
		}
	}
	// ---- random differential vs std::map ----
	{
		Ctree_map<long long, long long> m;
		std::map<long long, long long> ref;
		int iter;
		bool ok = true;

		for (iter = 0; iter < 5000 && ok; ++iter)
		{
			int op = (int)(rng_next() % 12);
			long long key = (long long)(rng_next() % 61) - 30;
			long long val = (long long)(rng_next() % 10000) - 5000;
			long long k = 0;
			long long v = -777;

			switch (op)
			{
				case 0:
				case 1:
				case 2:
					if (m.insert(key, val) != ref.insert(std::make_pair(key, val)).second) ok = false;
					break;
				case 3:
				{
					bool exp_new = (ref.find(key) == ref.end());

					if (m.insert_or_assign(key, val) != exp_new) ok = false;
					ref[key] = val;
					break;
				}
				case 4:
					if (m.erase(key) != (ref.erase(key) > 0)) ok = false;
					break;
				case 5:
				{
					bool exp = (ref.find(key) != ref.end());

					if (m.contains(key) != exp || m.get(key, v) != exp) ok = false;
					if (exp && v != ref[key]) ok = false;
					break;
				}
				case 6:
				{
					size_t idx = (size_t)(rng_next() % (unsigned long long)(ref.size() + 2));
					bool got = m.kth(idx, k, v);
					bool exp = idx < ref.size();

					if (got != exp) ok = false;
					if (exp)
					{
						std::map<long long, long long>::iterator it = ref.begin();

						std::advance(it, (long)idx);
						if (k != it->first || v != it->second) ok = false;
					}
					break;
				}
				case 7:
					if (m.rank(key) != (size_t)std::distance(ref.begin(), ref.lower_bound(key)))
						ok = false;
					break;
				case 8:
				{
					std::map<long long, long long>::iterator it = ref.upper_bound(key);
					bool exp = (it != ref.begin());
					bool got = m.floor(key, k, v);

					if (got != exp) ok = false;
					if (exp)
					{
						--it;
						if (k != it->first || v != it->second) ok = false;
					}
					break;
				}
				case 9:
				{
					std::map<long long, long long>::iterator it = ref.lower_bound(key);
					bool exp = (it != ref.end());
					bool got = m.ceil(key, k, v);

					if (got != exp) ok = false;
					if (exp && (k != it->first || v != it->second)) ok = false;
					break;
				}
				case 10:
				{
					std::map<long long, long long>::iterator it = ref.lower_bound(key);
					bool exp = (it != ref.begin());
					bool got = m.predecessor(key, k, v);

					if (got != exp) ok = false;
					if (exp)
					{
						--it;
						if (k != it->first || v != it->second) ok = false;
					}
					break;
				}
				default:
				{
					std::map<long long, long long>::iterator it = ref.upper_bound(key);
					bool exp = (it != ref.end());
					bool got = m.successor(key, k, v);

					if (got != exp) ok = false;
					if (exp && (k != it->first || v != it->second)) ok = false;
					break;
				}
			}
			if (iter % 5 == 0 && ok)
			{
				std::vector<long long> keys;
				std::vector<long long> vals;
				std::map<long long, long long>::iterator it;
				size_t idx = 0;
				int maxh;

				if (!m.validate() || m.size() != ref.size()) { ok = false; break; }
				maxh = 3 * (int)(std::log((double)(ref.size() + 2)) / std::log(2.0)) + 3;
				if (m.height() > maxh) { ok = false; break; }
				m.inorder_keys(keys);
				m.inorder_values(vals);
				if (keys.size() != ref.size() || vals.size() != ref.size()) { ok = false; break; }
				for (it = ref.begin(); it != ref.end(); ++it, ++idx)
				{
					if (keys[idx] != it->first || vals[idx] != it->second)
					{
						ok = false;
						break;
					}
				}
				if (!ok) break;
				if (iter % 500 == 0)
				{
					Ctree_map<long long, long long> copy = m;

					if (!copy.validate() || copy.size() != m.size()) { ok = false; break; }
					if (!ref.empty())
					{
						long long first = ref.begin()->first;

						if (!copy.erase(first) || !m.contains(first)) { ok = false; break; }
					}
				}
			}
		}
		check(ok, "map: random differential vs std::map");
		check(m.validate(), "map: random final validate");
		m.clear();
		check(m.empty() && m.validate(), "map: clear after random");
	}
}

static void test_payload_map()
{
	// ---- numeric/Udata equivalence + query surface ----
	{
		Ctree_payload_map pm;
		tree_payload key;
		tree_payload val;
		tree_payload out;
		Udata u;

		check(pm.name == "Ctree_payload_map" && pm.alias == "tree_payload_map" &&
			pm.my_size() > 0 && pm.empty() && pm.size() == 0 && pm.height() == 0 &&
			pm.validate() && pm.key_comparator() == nullptr && pm.key_comparator_ctx() == nullptr,
			"pmap: empty state");
		check(pm.insert(tree_payload::make_int(1), tree_payload::make_string("one")) &&
			pm.insert(tree_payload::make_int(3), tree_payload::make_string("three")) &&
			pm.insert(tree_payload::make_int(5), tree_payload::make_string("five")),
			"pmap: insert int keys");
		check(!pm.insert(tree_payload::make_uint(5), tree_payload::make_string("dup")) &&
			pm.size() == 3, "pmap: uint duplicate of int key");
		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = 3;
		check(!pm.insert(tree_payload::make_udata(u), tree_payload::make_string("dup")) &&
			pm.contains(tree_payload::make_uint(3)) && pm.contains(tree_payload::make_udata(u)),
			"pmap: Udata key equivalence");
		check(pm.get_value(tree_payload::make_uint(3), out) &&
			out == tree_payload::make_string("three"), "pmap: get_value by uint");
		check(pm.get_value(tree_payload::make_udata(u), out) &&
			out == tree_payload::make_string("three"), "pmap: get_value by Udata");
		check(pm.find_value(tree_payload::make_int(5)) != nullptr &&
			*pm.find_value(tree_payload::make_int(5)) == tree_payload::make_string("five"),
			"pmap: find_value");
		check(pm.min(key, val) && key == tree_payload::make_int(1) &&
			val == tree_payload::make_string("one") && pm.max(key, val) &&
			key == tree_payload::make_int(5), "pmap: min/max");
		check(pm.floor(tree_payload::make_int(4), key, val) &&
			key == tree_payload::make_int(3) && pm.ceil(tree_payload::make_int(4), key, val) &&
			key == tree_payload::make_int(5), "pmap: floor/ceil");
		check(pm.floor(tree_payload::make_uint(3), key, val) &&
			key == tree_payload::make_int(3), "pmap: floor cross numeric");
		check(pm.predecessor(tree_payload::make_int(3), key, val) &&
			key == tree_payload::make_int(1) &&
			pm.successor(tree_payload::make_int(3), key, val) &&
			key == tree_payload::make_int(5), "pmap: predecessor/successor");
		check(pm.kth(1, key, val) && key == tree_payload::make_int(3) &&
			!pm.kth(3, key, val), "pmap: kth");
		check(pm.rank(tree_payload::make_int(3)) == 1 &&
			pm.rank(tree_payload::make_int(4)) == 2 &&
			pm.rank(tree_payload::make_int(0)) == 0, "pmap: rank");
		check(pm.insert_or_assign(tree_payload::make_int(3), tree_payload::make_string("three2")) == false &&
			pm.get_value(tree_payload::make_int(3), val) &&
			val == tree_payload::make_string("three2"), "pmap: insert_or_assign existing");
		check(pm.insert_or_assign(tree_payload::make_int(7), tree_payload::make_string("seven")) == true &&
			pm.size() == 4 && pm.validate(), "pmap: insert_or_assign new");
		pm[tree_payload::make_int(9)] = tree_payload::make_string("nine");
		check(pm.size() == 5 && pm.get_value(tree_payload::make_int(9), val) &&
			val == tree_payload::make_string("nine"), "pmap: operator[] insert");
		{
			tree_payload *vp = pm.find_value(tree_payload::make_int(9));

			check(vp != nullptr, "pmap: mutable find_value");
			if (vp != nullptr)
			{
				*vp = tree_payload::make_string("NINE");
				check(pm.get_value(tree_payload::make_int(9), val) &&
					val == tree_payload::make_string("NINE") && pm.validate(),
					"pmap: mutate through find_value");
			}
		}
		check(pm.erase(tree_payload::make_uint(3)) && !pm.contains(tree_payload::make_int(3)) &&
			pm.size() == 4 && pm.validate(), "pmap: erase cross numeric");
		{
			Ctree_payload_map copy = pm;
			Ctree_payload_map assigned;
			Ctree_payload_map moved(std::move(copy));
			Ctree_payload_map moved2;

			check(copy.empty() && moved.size() == 4 && moved.validate() &&
				moved.get_value(tree_payload::make_int(5), val) &&
				val == tree_payload::make_string("five"), "pmap: move ctor");
			assigned = pm;
			check(assigned.size() == 4 && assigned.validate(), "pmap: copy assign");
			check(assigned.erase(tree_payload::make_int(5)) &&
				!assigned.contains(tree_payload::make_int(5)) &&
				pm.contains(tree_payload::make_int(5)) && pm.validate() && assigned.validate(),
				"pmap: copy independence");
			moved2 = std::move(moved);
			check(moved.empty() && moved2.size() == 4 && moved2.validate(), "pmap: move assign");
			assigned = assigned;
			check(assigned.size() == 3 && assigned.validate(), "pmap: self assign");
		}
		{
			tree_payload k0 = tree_payload::make_string("keep-k");
			tree_payload v0 = tree_payload::make_string("keep-v");

			check(!pm.floor(tree_payload::make_int(-10), k0, v0) &&
				k0 == tree_payload::make_string("keep-k") &&
				v0 == tree_payload::make_string("keep-v"), "pmap: floor failure keeps outs");
			check(pm.get_value(tree_payload::make_int(9), out) &&
				out == tree_payload::make_string("NINE"), "pmap: get NINE baseline");
			check(!pm.get_value(tree_payload::make_int(100), out) &&
				out == tree_payload::make_string("NINE"), "pmap: get failure keeps out");
		}
		pm.clear();
		check(pm.empty() && pm.validate(), "pmap: clear");
	}

	// ---- strings, bytes, custom keys; mixed canonical order ----
	{
		Ctree_payload_map pm;
		tree_payload outk;
		tree_payload outv;
		std::vector<tree_payload> keys;
		std::string str_s = "s";
		Udata su;

		su = Udata();
		su.type = UdataType::std_string_ss;
		su.data.ss = &str_s;
		su.len = 1;
		check(pm.insert(tree_payload::make_string("s"), tree_payload::make_string("sv")) &&
			!pm.insert(tree_payload::make_udata(su), tree_payload::make_string("dup")) &&
			pm.insert(tree_payload::make_bytes("s"), tree_payload::make_string("bv")) &&
			pm.size() == 2, "pmap: string/Udata duplicate; bytes distinct");
		{
			Point *p1 = new Point();
			Point *p2 = new Point();
			Point *p1dup = new Point();
			Point *v1 = new Point();
			Point *v2 = new Point();

			p1->x = 1; p1->y = 2;
			p2->x = 3; p2->y = 4;
			p1dup->x = 1; p1dup->y = 2;
			v1->x = 10; v1->y = 20;
			v2->x = 30; v2->y = 40;
			check(pm.insert(tree_payload::make_custom(p1, sizeof(Point), &point_ops, true),
				tree_payload::make_custom(v1, sizeof(Point), &point_ops, true)) &&
				pm.insert(tree_payload::make_custom(p2, sizeof(Point), &point_ops, true),
					tree_payload::make_custom(v2, sizeof(Point), &point_ops, true)) &&
				!pm.insert(tree_payload::make_custom(p1dup, sizeof(Point), &point_ops, true),
					tree_payload::make_string("dup")) && pm.size() == 4 && pm.validate(),
				"pmap: owned custom insert/duplicate");
			{
				Point q1;
				Point q2;

				q1.x = 1; q1.y = 2;
				q2.x = 3; q2.y = 4;
				check(pm.contains(tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false)) &&
					pm.contains(tree_payload::make_custom(&q2, sizeof(Point), &point_ops, false)) &&
					!pm.insert(tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false),
						tree_payload::make_string("dup2")), "pmap: custom contains/borrowed");
				{
					Point *uv = new Point();

					uv->x = 11;
					uv->y = 21;
					check(pm.insert_or_assign(
						tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false),
						tree_payload::make_custom(uv, sizeof(Point), &point_ops, true)) == false,
						"pmap: custom update by borrowed key");
				}
				{
					Point got;

					check(pm.get_value(tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false),
						outv) && outv.kind() == TreePayloadKind::custom &&
						outv.custom_size() == sizeof(Point), "pmap: custom value get");
					got = *((const Point *)outv.custom_data());
					check(got.x == 11 && got.y == 21, "pmap: custom value intact");
				}
			}
			{
				Point q1;
				Point *nv = new Point();

				Ctree_payload_map copy = pm;

				q1.x = 1; q1.y = 2;
				nv->x = 99; nv->y = 98;
				check(copy.size() == 4 && copy.validate(), "pmap: custom copy size");
				check(copy.insert_or_assign(
					tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false),
					tree_payload::make_custom(nv, sizeof(Point), &point_ops, true)) == false &&
					copy.validate(), "pmap: custom copy update");
				check(pm.get_value(tree_payload::make_custom(&q1, sizeof(Point), &point_ops, false),
					outv) && outv.custom_data() != nullptr &&
					((const Point *)outv.custom_data())->x == 11,
					"pmap: custom copy independence");
			}
		}
		{
			Ctree_payload_map mix;
			Point *cp = new Point();

			cp->x = 0; cp->y = 0;
			check(mix.insert(tree_payload::make_int(2), tree_payload::make_string("num")) &&
				mix.insert(tree_payload::make_string("a"), tree_payload::make_string("str")) &&
				mix.insert(tree_payload::make_bytes("a"), tree_payload::make_string("bytes")) &&
				mix.insert(tree_payload::make_custom(cp, sizeof(Point), &point_ops, true),
					tree_payload::make_string("custom")) && mix.size() == 4 && mix.validate(),
				"pmap: mixed insert");
			mix.inorder_keys(keys);
			check(keys.size() == 4 && keys[0].kind() == TreePayloadKind::integer &&
				keys[1].kind() == TreePayloadKind::string &&
				keys[2].kind() == TreePayloadKind::bytes &&
				keys[3].kind() == TreePayloadKind::custom, "pmap: canonical mixed order");
			check(mix.min(outk, outv) && outk == tree_payload::make_int(2) &&
				mix.max(outk, outv) && outk.kind() == TreePayloadKind::custom,
				"pmap: mixed min/max");
		}
	}

	// ---- pointer / Object keys: default identity + custom comparators ----
	{
		int a = 10;
		int b = 20;
		int c = 15;
		Ctree_payload_map pm;
		tree_payload outk;
		tree_payload outv;

		check(pm.insert(tree_payload::make_pointer(&a), tree_payload::make_string("a")) &&
			pm.insert(tree_payload::make_pointer(&b), tree_payload::make_string("b")) &&
			!pm.insert(tree_payload::make_pointer(&a), tree_payload::make_string("dup")) &&
			pm.size() == 2 && pm.validate(), "pmap: pointer keys");
		check(pm.contains(tree_payload::make_pointer(&b)) &&
			!pm.contains(tree_payload::make_pointer(&c)), "pmap: pointer contains");
		check(pm.get_value(tree_payload::make_pointer(&a), outv) &&
			outv == tree_payload::make_string("a"), "pmap: pointer get");
		{
			Ctree_payload_map ord(map_payload_intptr_cmp, nullptr);
			std::vector<tree_payload> keys;

			check(ord.key_comparator() == map_payload_intptr_cmp &&
				ord.key_comparator_ctx() == nullptr, "pmap: custom comparator getters");
			check(ord.insert(tree_payload::make_pointer(&b), tree_payload::make_string("b20")) &&
				ord.insert(tree_payload::make_pointer(&a), tree_payload::make_string("a10")) &&
				ord.insert(tree_payload::make_pointer(&c), tree_payload::make_string("c15")) &&
				ord.size() == 3 && ord.validate(), "pmap: pointer custom insert");
			ord.inorder_keys(keys);
			check(keys.size() == 3 && *(const int *)keys[0].pointer() == 10 &&
				*(const int *)keys[1].pointer() == 15 &&
				*(const int *)keys[2].pointer() == 20, "pmap: pointer custom order");
			check(ord.kth(1, outk, outv) && *(const int *)outk.pointer() == 15 &&
				outv == tree_payload::make_string("c15"), "pmap: pointer custom kth");
			check(ord.erase(tree_payload::make_pointer(&c)) && ord.size() == 2 &&
				ord.validate(), "pmap: pointer custom erase");
		}
		{
			Object oa;
			Object ob;
			Object oc;
			Ctree_payload_map ord(map_payload_object_name_cmp, nullptr);
			std::vector<tree_payload> keys;

			oa.name = "beta";
			ob.name = "alpha";
			oc.name = "gamma";
			check(ord.insert(tree_payload::make_object(&oa), tree_payload::make_string("B")) &&
				ord.insert(tree_payload::make_object(&ob), tree_payload::make_string("A")) &&
				ord.insert(tree_payload::make_object(&oc), tree_payload::make_string("G")) &&
				!ord.insert(tree_payload::make_object(&oa), tree_payload::make_string("dup")) &&
				ord.size() == 3 && ord.validate(), "pmap: object key custom insert");
			ord.inorder_keys(keys);
			check(keys.size() == 3 &&
				((const Object *)keys[0].object())->name == "alpha" &&
				((const Object *)keys[1].object())->name == "beta" &&
				((const Object *)keys[2].object())->name == "gamma", "pmap: object name order");
			check(ord.get_value(tree_payload::make_object(&oa), outv) &&
				outv == tree_payload::make_string("B"), "pmap: object get");
		}
	}

	// ---- custom Point key order by (y,x) ----
	{
		Ctree_payload_map pm(map_payload_point_yx_cmp, nullptr);
		Point *p1 = new Point();
		Point *p2 = new Point();
		Point *p3 = new Point();
		std::vector<tree_payload> keys;

		p1->x = 9; p1->y = 1;
		p2->x = 1; p2->y = 2;
		p3->x = 2; p3->y = 1;
		check(pm.insert(tree_payload::make_custom(p1, sizeof(Point), &point_ops, true),
			tree_payload::make_string("p1")) &&
			pm.insert(tree_payload::make_custom(p2, sizeof(Point), &point_ops, true),
				tree_payload::make_string("p2")) &&
			pm.insert(tree_payload::make_custom(p3, sizeof(Point), &point_ops, true),
				tree_payload::make_string("p3")) && pm.size() == 3 && pm.validate(),
			"pmap: Point yx insert");
		pm.inorder_keys(keys);
		check(keys.size() == 3 && ((const Point *)keys[0].custom_data())->x == 2 &&
			((const Point *)keys[0].custom_data())->y == 1 &&
			((const Point *)keys[1].custom_data())->x == 9 &&
			((const Point *)keys[1].custom_data())->y == 1 &&
			((const Point *)keys[2].custom_data())->x == 1 &&
			((const Point *)keys[2].custom_data())->y == 2, "pmap: Point yx order");
		{
			Point q;

			q.x = 9; q.y = 1;
			check(pm.erase(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false)) &&
				pm.size() == 2 && pm.validate(), "pmap: Point yx erase by value");
		}
	}
	// ---- random differential: payload map vs std::map<long long, string> ----
	{
		Ctree_payload_map pm;
		std::map<long long, std::string> ref;
		int iter;
		bool ok = true;

		for (iter = 0; iter < 3000 && ok; ++iter)
		{
			int op = (int)(rng_next() % 11);
			long long key = (long long)(rng_next() % 41) - 20;
			int form = (int)(rng_next() % 3);
			tree_payload pk = make_map_key(key, form);
			std::string sv = "v" + std::to_string((long long)(rng_next() % 50));
			tree_payload val = tree_payload::make_string(sv);
			tree_payload outk;
			tree_payload outv;

			switch (op)
			{
				case 0:
				case 1:
					if (pm.insert(pk, val) != ref.insert(std::make_pair(key, sv)).second) ok = false;
					break;
				case 2:
				{
					bool exp_new = (ref.find(key) == ref.end());

					if (pm.insert_or_assign(pk, val) != exp_new) ok = false;
					ref[key] = sv;
					break;
				}
				case 3:
					if (pm.erase(pk) != (ref.erase(key) > 0)) ok = false;
					break;
				case 4:
				{
					bool exp = (ref.find(key) != ref.end());

					if (pm.contains(pk) != exp || pm.get_value(pk, outv) != exp) ok = false;
					if (exp && outv != tree_payload::make_string(ref[key])) ok = false;
					break;
				}
				case 5:
				{
					size_t idx = (size_t)(rng_next() % (unsigned long long)(ref.size() + 2));
					bool got = pm.kth(idx, outk, outv);
					bool exp = idx < ref.size();

					if (got != exp) ok = false;
					if (exp)
					{
						std::map<long long, std::string>::iterator it = ref.begin();

						std::advance(it, (long)idx);
						if (outk.as_int() != it->first ||
							outv != tree_payload::make_string(it->second)) ok = false;
					}
					break;
				}
				case 6:
					if (pm.rank(pk) != (size_t)std::distance(ref.begin(), ref.lower_bound(key)))
						ok = false;
					break;
				case 7:
				{
					std::map<long long, std::string>::iterator it = ref.upper_bound(key);
					bool exp = (it != ref.begin());
					bool got = pm.floor(pk, outk, outv);

					if (got != exp) ok = false;
					if (exp)
					{
						--it;
						if (outk.as_int() != it->first ||
							outv != tree_payload::make_string(it->second)) ok = false;
					}
					break;
				}
				case 8:
				{
					std::map<long long, std::string>::iterator it = ref.lower_bound(key);
					bool exp = (it != ref.end());
					bool got = pm.ceil(pk, outk, outv);

					if (got != exp) ok = false;
					if (exp && (outk.as_int() != it->first ||
						outv != tree_payload::make_string(it->second))) ok = false;
					break;
				}
				case 9:
				{
					std::map<long long, std::string>::iterator it = ref.lower_bound(key);
					bool exp = (it != ref.begin());
					bool got = pm.predecessor(pk, outk, outv);

					if (got != exp) ok = false;
					if (exp)
					{
						--it;
						if (outk.as_int() != it->first ||
							outv != tree_payload::make_string(it->second)) ok = false;
					}
					break;
				}
				default:
				{
					std::map<long long, std::string>::iterator it = ref.upper_bound(key);
					bool exp = (it != ref.end());
					bool got = pm.successor(pk, outk, outv);

					if (got != exp) ok = false;
					if (exp && (outk.as_int() != it->first ||
						outv != tree_payload::make_string(it->second))) ok = false;
					break;
				}
			}
			if (iter % 7 == 0 && ok)
			{
				std::vector<tree_payload> keys;
				std::vector<tree_payload> vals;
				std::map<long long, std::string>::iterator it;
				size_t idx = 0;
				int maxh;

				if (!pm.validate() || pm.size() != ref.size()) { ok = false; break; }
				maxh = 3 * (int)(std::log((double)(ref.size() + 2)) / std::log(2.0)) + 3;
				if (pm.height() > maxh) { ok = false; break; }
				pm.inorder_keys(keys);
				pm.inorder_values(vals);
				if (keys.size() != ref.size() || vals.size() != ref.size()) { ok = false; break; }
				for (it = ref.begin(); it != ref.end(); ++it, ++idx)
				{
					if (keys[idx].as_int() != it->first ||
						vals[idx] != tree_payload::make_string(it->second))
					{
						ok = false;
						break;
					}
				}
				if (!ok) break;
				if (iter % 700 == 0)
				{
					Ctree_payload_map copy = pm;
					std::vector<tree_payload> ckeys;

					if (!copy.validate() || copy.size() != pm.size()) { ok = false; break; }
					copy.inorder_keys(ckeys);
					if (ckeys.size() != keys.size()) { ok = false; break; }
					for (idx = 0; idx < ckeys.size(); ++idx)
					{
						if (ckeys[idx].as_int() != keys[idx].as_int()) { ok = false; break; }
					}
				}
			}
		}
		check(ok, "pmap: random differential vs std::map");
		check(pm.validate(), "pmap: random final validate");
		pm.clear();
		check(pm.empty() && pm.validate(), "pmap: clear after random");
	}
}



// ---- G10: map iterators/ranges + advanced payload keys ---------------------

struct MapNameCtx
{
	bool reverse;
};

static int map_payload_object_name_ctx_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	const MapNameCtx *mc = (const MapNameCtx *)ctx;
	Object *oa = a.object();
	Object *ob = b.object();
	int c;

	if (oa == nullptr || ob == nullptr) return a.compare(b);
	if (oa->name == ob->name) c = 0;
	else c = (oa->name < ob->name) ? -1 : 1;
	if (mc != nullptr && mc->reverse) c = -c;
	if (c != 0) return c;
	return a.compare(b);
}

struct MapPtrCtx
{
	int sign;
};

static int map_payload_intptr_ctx_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	const int *pa = (const int *)a.pointer();
	const int *pb = (const int *)b.pointer();
	const MapPtrCtx *mc = (const MapPtrCtx *)ctx;
	int c;

	if (a.kind() != TreePayloadKind::pointer || b.kind() != TreePayloadKind::pointer ||
		pa == nullptr || pb == nullptr)
	{
		return a.compare(b);
	}
	c = (*pa == *pb) ? 0 : ((*pa < *pb) ? -1 : 1);
	if (mc != nullptr && mc->sign < 0) c = -c;
	if (c != 0) return c;
	return a.compare(b);
}

static void test_map_iterators()
{
	typedef Ctree_map<int, std::string> IntMap;

	// ---- basic iteration / reverse / const / conversion / value mutation ----
	{
		IntMap m;
		std::string sv;
		int i;

		for (i = 1; i <= 10; ++i) m.insert(i, "v" + std::to_string((long long)i));
		check(m.validate(), "mit: validate base");
		check(std::distance(m.begin(), m.end()) == 10, "mit: std::distance");
		{
			IntMap::iterator it = m.begin();
			IntMap::iterator last = m.end();
			int expect = 1;
			bool ok = true;

			for (; it != last; ++it, ++expect)
			{
				std::string want = "v" + std::to_string((long long)expect);

				if (it->first != expect || it->second != want || it->key != expect ||
					it->value != want || (*it).first != expect || (*it).key != expect)
				{
					ok = false;
				}
			}
			check(ok && expect == 11, "mit: forward walk fields");
		}
		{
			IntMap::iterator it = m.end();
			int expect = 10;
			bool ok = true;

			while (it != m.begin())
			{
				--it;
				if (it->first != expect ||
					it->second != "v" + std::to_string((long long)expect)) ok = false;
				--expect;
			}
			check(ok && expect == 0, "mit: reverse walk from end");
		}
		{
			IntMap::iterator it = m.begin();
			IntMap::iterator post = it++;
			IntMap::iterator post2;

			check(post->first == 1 && it->first == 2, "mit: postfix ++");
			post2 = it--;
			check(post2->first == 2 && it->first == 1, "mit: postfix --");
			{
				IntMap::iterator jt = m.begin();
				IntMap::iterator kt;

				++jt;
				++jt;
				kt = jt;
				--kt;
				check(kt->first == 2 && jt->first == 3, "mit: decrement mid");
			}
		}
		{
			const IntMap &cm = m;
			IntMap::const_iterator cit = cm.begin();
			IntMap::iterator it = m.begin();

			check(cit == it && it == cit && cit->first == 1, "mit: const conversion/compare");
			++cit;
			check(cit->first == 2 && cit->second == "v2", "mit: const walk");
			check(std::distance(cm.begin(), cm.end()) == 10 &&
				std::distance(cm.cbegin(), cm.cend()) == 10, "mit: const distance");
		}
		{
			IntMap::iterator it = m.find_it(3);

			check(it != m.end() && it->first == 3 && it->second == "v3", "mit: find_it");
			it->second = "changed";
			check(m.get(3, sv) && sv == "changed", "mit: mutate second");
			it->value = "v3b";
			check(m.get(3, sv) && sv == "v3b", "mit: mutate value alias");
			(*it).second = "v3c";
			check(m.get(3, sv) && sv == "v3c" && m.validate(), "mit: mutate deref second");
		}
		// lower_bound / upper_bound / equal_range / find_it
		{
			check(m.find_it(5)->first == 5, "mit: find_it present");
			check(m.find_it(5) != m.end(), "mit: find_it end compare");
			check(m.find_it(99) == m.end() && m.find_it(0) == m.end(), "mit: find_it absent");
			check(m.lower_bound(5)->first == 5 && m.lower_bound(4)->first == 4 &&
				m.lower_bound(0)->first == 1 && m.lower_bound(11) == m.end(), "mit: lower_bound");
			check(m.upper_bound(5)->first == 6 && m.upper_bound(10) == m.end() &&
				m.upper_bound(0)->first == 1, "mit: upper_bound");
			{
				std::pair<IntMap::iterator, IntMap::iterator> er = m.equal_range(5);
				std::pair<IntMap::iterator, IntMap::iterator> er2 = m.equal_range(0);

				check(er.first->first == 5 && er.second->first == 6 &&
					std::distance(er.first, er.second) == 1, "mit: equal_range present");
				check(er2.first == er2.second && er2.first->first == 1, "mit: equal_range absent");
			}
			{
				const IntMap &cm = m;

				check(cm.find_it(5)->first == 5 && cm.find_it(5)->second == "v5",
					"mit: const find_it");
				check(cm.lower_bound(5)->first == 5 && cm.upper_bound(5)->first == 6,
					"mit: const bounds");
				check(std::distance(cm.equal_range(5).first, cm.equal_range(5).second) == 1,
					"mit: const equal_range");
			}
		}
		// ranges
		{
			std::pair<IntMap::iterator, IntMap::iterator> r = m.range(3, 6);
			std::pair<IntMap::iterator, IntMap::iterator> r1 = m.range(3, 3);
			std::pair<IntMap::iterator, IntMap::iterator> re = m.range(8, 2);
			std::pair<IntMap::iterator, IntMap::iterator> ra = m.range(0, 100);
			const IntMap &cm = m;

			check(std::distance(r.first, r.second) == 4 && r.first->first == 3 &&
				r.second->first == 7 && m.range_count(3, 6) == 4, "mit: range inclusive");
			check(std::distance(r1.first, r1.second) == 1 && r1.first->first == 3 &&
				m.range_count(3, 3) == 1, "mit: range single");
			check(re.first == re.second && m.range_count(8, 2) == 0, "mit: range inverted empty");
			check(std::distance(ra.first, ra.second) == 10 && m.range_count(0, 100) == 10,
				"mit: range wide");
			check(m.range(11, 20).first == m.end() && m.range_count(11, 20) == 0 &&
				m.range(-5, 0).first == m.range(-5, 0).second &&
				m.range(-5, 0).first->first == 1 && m.range_count(-5, 0) == 0,
				"mit: range outside");
			check(std::distance(cm.range(3, 6).first, cm.range(3, 6).second) == 4 &&
				cm.range_count(3, 6) == 4, "mit: const range");
		}
		// iterator stability across other insert/erase
		{
			IntMap::iterator it5 = m.find_it(5);

			check(m.insert(100, "v100") && m.erase(2) && it5 != m.end() &&
				it5->first == 5 && it5->second == "v5", "mit: iterator stable");
			++it5;
			check(it5->first == 6, "mit: iterator increment after mutation");
			check(it5->second == "v6" && m.erase(100) && m.insert(2, "v2") && m.validate(),
				"mit: restore set");
		}
		// erase by iterator / range / const
		{
			IntMap::iterator it3 = m.find_it(3);
			IntMap::iterator next = m.erase(it3);

			check(next->first == 4 && !m.contains(3) && m.size() == 9 && m.validate(),
				"mit: erase iterator");
		}
		{
			std::pair<IntMap::iterator, IntMap::iterator> r = m.range(5, 7);
			IntMap::iterator after = m.erase(r.first, r.second);

			check(after->first == 8 && !m.contains(5) && !m.contains(6) && !m.contains(7) &&
				m.size() == 6 && m.validate(), "mit: erase range");
		}
		{
			IntMap::iterator after = m.erase(m.cbegin());

			check(after->first == 2 && !m.contains(1) && m.size() == 5 && m.validate(),
				"mit: erase const_iterator");
			check(m.erase(m.end()) == m.end() && m.size() == 5, "mit: erase end");
			check(m.erase(m.begin(), m.begin()) == m.begin() && m.size() == 5,
				"mit: erase empty range");
			m.erase(m.cbegin(), m.cend());
			check(m.empty() && m.validate(), "mit: erase all by const range");
		}
	}
	// ---- descending comparator iterator semantics ----
	{
		Ctree_map<long long, long long, MapDescLess> m;
		Ctree_map<long long, long long, MapDescLess>::iterator it;
		std::vector<long long> keys;
		long long i;

		for (i = 1; i <= 5; ++i) m.insert(i, i * 10);
		for (it = m.begin(); it != m.end(); ++it) keys.push_back(it->first);
		check(keys.size() == 5 && keys[0] == 5 && keys[1] == 4 && keys[2] == 3 &&
			keys[3] == 2 && keys[4] == 1, "mit: desc iteration");
		it = m.end();
		--it;
		check(it->first == 1, "mit: desc --end");
		check(m.lower_bound(3)->first == 3 && m.upper_bound(3)->first == 2,
			"mit: desc bounds");
		{
			std::pair<Ctree_map<long long, long long, MapDescLess>::iterator,
				Ctree_map<long long, long long, MapDescLess>::iterator> er = m.equal_range(3);

			check(er.first->first == 3 && er.second->first == 2 &&
				std::distance(er.first, er.second) == 1, "mit: desc equal_range");
		}
		{
			std::pair<Ctree_map<long long, long long, MapDescLess>::iterator,
				Ctree_map<long long, long long, MapDescLess>::iterator> r = m.range(4, 2);

			check(std::distance(r.first, r.second) == 3 && r.first->first == 4 &&
				r.second->first == 1 && m.range_count(4, 2) == 3, "mit: desc range");
			check(m.range(2, 4).first == m.range(2, 4).second && m.range_count(2, 4) == 0,
				"mit: desc inverted range");
		}
		it = m.find_it(3);
		check(it->first == 3 && (++it)->first == 2, "mit: desc find_it/++");
		it = m.erase(m.find_it(3));
		check(it->first == 2 && m.size() == 4 && m.validate(), "mit: desc erase iterator");
	}
	// ---- string keys iterator ranges ----
	{
		Ctree_map<std::string, int> m;

		check(m.insert("banana", 2) && m.insert("apple", 1) && m.insert("cherry", 3),
			"mit: string insert");
		check(m.begin()->first == "apple" && m.lower_bound("b")->first == "banana" &&
			m.upper_bound("banana")->first == "cherry", "mit: string bounds");
		{
			std::pair<Ctree_map<std::string, int>::iterator,
				Ctree_map<std::string, int>::iterator> r = m.range("apple", "banana");

			check(std::distance(r.first, r.second) == 2 && r.first->first == "apple" &&
				r.second->first == "cherry" && m.range_count("a", "b") == 1,
				"mit: string range");
		}
		check(m.find_it("cherry")->second == 3 && m.find_it("z") == m.end(), "mit: string find_it");
	}
	// ---- random iterator differential vs std::map ----
	{
		Ctree_map<long long, long long> m;
		std::map<long long, long long> ref;
		int iter;
		bool ok = true;

		for (iter = 0; iter < 2000 && ok; ++iter)
		{
			int op = (int)(rng_next() % 8);
			long long key = (long long)(rng_next() % 101) - 50;
			long long val = (long long)(rng_next() % 10000) - 5000;

			if (op == 0 || op == 1)
			{
				if (m.insert(key, val) != ref.insert(std::make_pair(key, val)).second) ok = false;
			}
			else if (op == 2)
			{
				bool exp_new = (ref.find(key) == ref.end());

				if (m.insert_or_assign(key, val) != exp_new) ok = false;
				ref[key] = val;
			}
			else if (op == 3)
			{
				if (m.erase(key) != (ref.erase(key) > 0)) ok = false;
			}
			else if (op == 4)
			{
				if (!ref.empty())
				{
					size_t idx = (size_t)(rng_next() % (unsigned long long)ref.size());
					Ctree_map<long long, long long>::iterator it = m.begin();
					size_t k;

					for (k = 0; k < idx; ++k) ++it;
					{
						long long erased_key = it->first;
						Ctree_map<long long, long long>::iterator next = m.erase(it);
						std::map<long long, long long>::iterator exp = ref.upper_bound(erased_key);

						ref.erase(erased_key);
						if (exp == ref.end())
						{
							if (next != m.end()) ok = false;
						}
						else if (next == m.end() || next->first != exp->first)
						{
							ok = false;
						}
					}
				}
			}
			else if (op == 5)
			{
				Ctree_map<long long, long long>::iterator it = m.find_it(key);
				std::map<long long, long long>::iterator exp = ref.find(key);
				Ctree_map<long long, long long>::iterator lb = m.lower_bound(key);
				std::map<long long, long long>::iterator elb = ref.lower_bound(key);
				Ctree_map<long long, long long>::iterator ub = m.upper_bound(key);
				std::map<long long, long long>::iterator eub = ref.upper_bound(key);

				if ((it == m.end()) != (exp == ref.end())) ok = false;
				if (exp != ref.end() && (it->first != exp->first || it->second != exp->second))
					ok = false;
				if ((lb == m.end()) != (elb == ref.end())) ok = false;
				if (elb != ref.end() && (lb->first != elb->first || lb->second != elb->second))
					ok = false;
				if ((ub == m.end()) != (eub == ref.end())) ok = false;
				if (eub != ref.end() && (ub->first != eub->first || ub->second != eub->second))
					ok = false;
			}
			else if (op == 6)
			{
				long long lo = (long long)(rng_next() % 141) - 70;
				long long hi = (long long)(rng_next() % 141) - 70;
				std::pair<Ctree_map<long long, long long>::iterator,
					Ctree_map<long long, long long>::iterator> r = m.range(lo, hi);
				size_t n = 0;
				size_t exp_n = 0;

				if (lo <= hi)
				{
					std::map<long long, long long>::iterator it = ref.lower_bound(lo);

					for (; it != ref.end() && it->first <= hi; ++it) ++exp_n;
				}
				for (; r.first != r.second; ++r.first) ++n;
				if (n != exp_n || m.range_count(lo, hi) != exp_n) ok = false;
			}
			else
			{
				Ctree_map<long long, long long>::iterator it = m.begin();
				std::map<long long, long long>::iterator sit = ref.begin();

				for (; it != m.end() && sit != ref.end(); ++it, ++sit)
				{
					if (it->first != sit->first || it->second != sit->second) ok = false;
				}
				if (it != m.end() || sit != ref.end()) ok = false;
			}
			if (iter % 10 == 0 && ok)
			{
				if (!m.validate() || m.size() != ref.size()) { ok = false; break; }
			}
			if (iter % 40 == 0 && ok)
			{
				Ctree_map<long long, long long>::iterator it = m.end();
				std::map<long long, long long>::iterator sit = ref.end();

				while (it != m.begin() && sit != ref.begin())
				{
					--it;
					--sit;
					if (it->first != sit->first || it->second != sit->second) { ok = false; break; }
				}
				if (it != m.begin() || sit != ref.begin()) ok = false;
			}
		}
		check(ok, "mit: random iterator differential vs std::map");
		check(m.validate(), "mit: random final validate");
	}
}

static void test_payload_map_advanced()
{
	// ---- iterators/range on payload map ----
	{
		Ctree_payload_map pm;
		std::vector<tree_payload> keys;
		tree_payload out;

		check(pm.insert(tree_payload::make_int(1), tree_payload::make_string("one")) &&
			pm.insert(tree_payload::make_int(3), tree_payload::make_string("three")) &&
			pm.insert(tree_payload::make_int(5), tree_payload::make_string("five")) &&
			pm.insert(tree_payload::make_int(7), tree_payload::make_string("seven")) &&
			pm.insert(tree_payload::make_int(9), tree_payload::make_string("nine")) &&
			pm.validate(), "pmit: base insert");
		check(std::distance(pm.begin(), pm.end()) == 5, "pmit: distance");
		{
			Ctree_payload_map::iterator it = pm.begin();
			int expect = 1;
			bool ok = true;

			for (; it != pm.end(); ++it, expect += 2)
			{
				if (it->first.as_int() != expect || it->key.as_int() != expect ||
					it->second != tree_payload::make_string(expect == 1 ? "one" :
						expect == 3 ? "three" : expect == 5 ? "five" :
						expect == 7 ? "seven" : "nine") ||
					it->value != it->second)
				{
					ok = false;
				}
			}
			check(ok && expect == 11, "pmit: forward walk");
		}
		{
			Ctree_payload_map::iterator it = pm.end();
			int expect = 9;
			bool ok = true;

			while (it != pm.begin())
			{
				--it;
				if (it->first.as_int() != expect) ok = false;
				expect -= 2;
			}
			check(ok && expect == -1, "pmit: reverse walk");
		}
		{
			const Ctree_payload_map &cpm = pm;
			Ctree_payload_map::const_iterator cit = cpm.begin();
			Ctree_payload_map::iterator it = pm.begin();

			check(cit == it && it == cit && cit->first.as_int() == 1, "pmit: const conversion");
			check(std::distance(cpm.begin(), cpm.end()) == 5, "pmit: const distance");
		}
		{
			Ctree_payload_map::iterator it = pm.find_it(tree_payload::make_int(5));

			check(it != pm.end() && it->first.as_int() == 5, "pmit: find_it");
			it->second = tree_payload::make_string("FIVE");
			check(pm.get_value(tree_payload::make_int(5), out) &&
				out == tree_payload::make_string("FIVE"), "pmit: mutate second");
			it->value = tree_payload::make_string("five");
			check(pm.get_value(tree_payload::make_int(5), out) &&
				out == tree_payload::make_string("five") && pm.validate(),
				"pmit: mutate value alias");
		}
		// bounds via int/uint/Udata key forms
		{
			Udata u;

			u = Udata();
			u.type = UdataType::int_i;
			u.data.i = 3;
			check(pm.lower_bound(tree_payload::make_uint(3))->first.as_int() == 3 &&
				pm.upper_bound(tree_payload::make_int(3))->first.as_int() == 5,
				"pmit: bounds cross numeric");
			{
				std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator> er =
					pm.equal_range(tree_payload::make_udata(u));

				check(std::distance(er.first, er.second) == 1 &&
					er.first->first.as_int() == 3, "pmit: equal_range Udata");
			}
			check(pm.find_it(tree_payload::make_udata(u))->second ==
				tree_payload::make_string("three"), "pmit: find_it Udata");
			check(pm.find_it(tree_payload::make_int(100)) == pm.end() &&
				pm.lower_bound(tree_payload::make_int(10)) == pm.end(),
				"pmit: absent bounds");
		}
		// range
		{
			std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator> r =
				pm.range(tree_payload::make_int(3), tree_payload::make_int(7));
			const Ctree_payload_map &cpm = pm;

			check(std::distance(r.first, r.second) == 3 && r.first->first.as_int() == 3 &&
				r.second->first.as_int() == 9 && pm.range_count(tree_payload::make_int(3),
					tree_payload::make_uint(7)) == 3, "pmit: range");
			check(pm.range(tree_payload::make_int(7), tree_payload::make_int(3)).first ==
				pm.range(tree_payload::make_int(7), tree_payload::make_int(3)).second &&
				pm.range_count(tree_payload::make_int(7), tree_payload::make_int(3)) == 0,
				"pmit: inverted range");
			check(std::distance(cpm.range(tree_payload::make_int(1), tree_payload::make_int(9)).first,
				cpm.range(tree_payload::make_int(1), tree_payload::make_int(9)).second) == 5,
				"pmit: const range");
		}
		// iterator stability + erase iterator/range/const
		{
			Ctree_payload_map::iterator it5 = pm.find_it(tree_payload::make_int(5));

			check(pm.insert(tree_payload::make_int(11), tree_payload::make_string("eleven")) &&
				pm.erase(tree_payload::make_int(1)) && it5 != pm.end() &&
				it5->first.as_int() == 5 && it5->second == tree_payload::make_string("five"),
				"pmit: stable iterator");
			++it5;
			check(it5->first.as_int() == 7, "pmit: increment stable");
			check(pm.erase(tree_payload::make_int(11)) && pm.validate(), "pmit: cleanup 11");
		}
		{
			Ctree_payload_map::iterator it3 = pm.find_it(tree_payload::make_int(3));
			Ctree_payload_map::iterator next = pm.erase(it3);

			check(next->first.as_int() == 5 && !pm.contains(tree_payload::make_int(3)) &&
				pm.size() == 3 && pm.validate(), "pmit: erase iterator");
		}
		{
			std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator> r =
				pm.range(tree_payload::make_int(5), tree_payload::make_int(9));
			Ctree_payload_map::iterator after = pm.erase(r.first, r.second);

			check(after == pm.end() && pm.empty() && pm.validate(), "pmit: erase range to end");
		}
		pm.clear();
		check(pm.insert(tree_payload::make_int(1), tree_payload::make_string("a")) &&
			pm.insert(tree_payload::make_int(2), tree_payload::make_string("b")) &&
			pm.validate(), "pmit: reinsert");
		check(pm.erase(pm.cbegin())->first.as_int() == 2 && pm.size() == 1 &&
			pm.erase(pm.cbegin(), pm.cend()) == pm.end() && pm.empty() && pm.validate(),
			"pmit: const erase/range");
	}
	// ---- random payload map iterator differential ----
	{
		Ctree_payload_map pm;
		std::map<long long, std::string> ref;
		int iter;
		bool ok = true;

		for (iter = 0; iter < 1500 && ok; ++iter)
		{
			int op = (int)(rng_next() % 7);
			long long key = (long long)(rng_next() % 41) - 20;
			int form = (int)(rng_next() % 3);
			tree_payload pk = make_map_key(key, form);
			std::string sv = "v" + std::to_string((long long)(rng_next() % 100));

			if (op == 0 || op == 1)
			{
				if (pm.insert(pk, tree_payload::make_string(sv)) !=
					ref.insert(std::make_pair(key, sv)).second) ok = false;
			}
			else if (op == 2)
			{
				bool exp_new = (ref.find(key) == ref.end());

				if (pm.insert_or_assign(pk, tree_payload::make_string(sv)) != exp_new) ok = false;
				ref[key] = sv;
			}
			else if (op == 3)
			{
				if (pm.erase(pk) != (ref.erase(key) > 0)) ok = false;
			}
			else if (op == 4)
			{
				if (!ref.empty())
				{
					size_t idx = (size_t)(rng_next() % (unsigned long long)ref.size());
					long long lo = (long long)(rng_next() % 61) - 30;
					long long hi = (long long)(rng_next() % 61) - 30;
					Ctree_payload_map::iterator it = pm.begin();
					size_t k;

					for (k = 0; k < idx; ++k) ++it;
					{
						long long erased_key = it->first.as_int();
						Ctree_payload_map::iterator next = pm.erase(it);
						std::map<long long, std::string>::iterator exp = ref.upper_bound(erased_key);

						ref.erase(erased_key);
						if (exp == ref.end())
						{
							if (next != pm.end()) ok = false;
						}
						else if (next == pm.end() || next->first.as_int() != exp->first)
						{
							ok = false;
						}
					}
					{
						std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator> r =
							pm.range(make_map_key(lo, 0), make_map_key(hi, 1));
						size_t n = 0;
						size_t exp_n = 0;

						if (lo <= hi)
						{
							std::map<long long, std::string>::iterator it2 = ref.lower_bound(lo);

							for (; it2 != ref.end() && it2->first <= hi; ++it2) ++exp_n;
						}
						for (; r.first != r.second; ++r.first) ++n;
						if (n != exp_n || pm.range_count(make_map_key(lo, 0),
							make_map_key(hi, 1)) != exp_n) ok = false;
					}
				}
			}
			else if (op == 5)
			{
				Ctree_payload_map::iterator it = pm.find_it(pk);
				std::map<long long, std::string>::iterator exp = ref.find(key);
				Ctree_payload_map::iterator lb = pm.lower_bound(pk);
				std::map<long long, std::string>::iterator elb = ref.lower_bound(key);

				if ((it == pm.end()) != (exp == ref.end())) ok = false;
				if (exp != ref.end() && (it->first.as_int() != exp->first ||
					it->second != tree_payload::make_string(exp->second))) ok = false;
				if ((lb == pm.end()) != (elb == ref.end())) ok = false;
				if (elb != ref.end() && (lb->first.as_int() != elb->first ||
					lb->second != tree_payload::make_string(elb->second))) ok = false;
			}
			else
			{
				Ctree_payload_map::iterator it = pm.begin();
				std::map<long long, std::string>::iterator sit = ref.begin();

				for (; it != pm.end() && sit != ref.end(); ++it, ++sit)
				{
					if (it->first.as_int() != sit->first ||
						it->second != tree_payload::make_string(sit->second)) ok = false;
				}
				if (it != pm.end() || sit != ref.end()) ok = false;
			}
			if (iter % 5 == 0 && ok)
			{
				if (!pm.validate() || pm.size() != ref.size()) { ok = false; break; }
			}
		}
		check(ok, "pmit: random differential vs std::map");
		check(pm.validate(), "pmit: random final validate");
	}

	// ---- advanced keys: numeric / Udata families / wstring / pointer-array ----
	{
		Ctree_payload_map pm;
		Udata u;
		std::vector<tree_payload> keys;
		tree_payload out;

		check(pm.insert(tree_payload::make_int(2), tree_payload::make_string("two")) &&
			!pm.insert(tree_payload::make_real(2.0), tree_payload::make_string("dup")) &&
			!pm.insert(tree_payload::make_uint(2), tree_payload::make_string("dup")) &&
			pm.insert(tree_payload::make_real(2.5), tree_payload::make_string("2.5")) &&
			pm.insert(tree_payload::make_int(-1), tree_payload::make_string("-1")) &&
			pm.insert(tree_payload::make_uint(ULLONG_MAX), tree_payload::make_string("umax")) &&
			pm.size() == 4 && pm.validate(), "pma: numeric key equivalence");
		u = Udata();
		u.type = UdataType::double_d;
		u.data.d = 2.0;
		check(!pm.insert(tree_payload::make_udata(u), tree_payload::make_string("dup")) &&
			pm.contains(tree_payload::make_udata(u)) &&
			pm.contains(tree_payload::make_real(2.0)) &&
			pm.get_value(tree_payload::make_int(2), out) && out == tree_payload::make_string("two"),
			"pma: Udata double equals int key");
		u = Udata();
		u.type = UdataType::long_long_ll;
		u.data.ll = 2;
		check(pm.contains(tree_payload::make_udata(u)), "pma: Udata llong equals int key");
		check(pm.rank(tree_payload::make_int(2)) == 1 &&
			pm.rank(tree_payload::make_real(2.5)) == 2 &&
			pm.rank(tree_payload::make_uint(ULLONG_MAX)) == 3, "pma: numeric rank order");
		{
			tree_payload k;
			tree_payload v;

			check(pm.kth(0, k, v) && k == tree_payload::make_int(-1) &&
				v == tree_payload::make_string("-1") && pm.kth(3, k, v) &&
				k == tree_payload::make_uint(ULLONG_MAX), "pma: numeric kth");
		}
	}
	{
		Ctree_payload_map pm;
		std::string s_x = "x";
		Udata su;
		std::vector<tree_payload> keys;

		su = Udata();
		su.type = UdataType::std_string_ss;
		su.data.ss = nullptr;
		check(pm.insert(tree_payload::make_udata(su), tree_payload::make_string("null")) &&
			pm.size() == 1, "pma: udata null string key");
		su.data.ss = &s_x;
		su.len = 0;
		{
			std::string empty;

			su.data.ss = &empty;
			check(pm.insert(tree_payload::make_udata(su), tree_payload::make_string("empty")) &&
				pm.size() == 2 && !pm.insert(tree_payload::make_string(""),
					tree_payload::make_string("dup")), "pma: udata empty string equals native empty");
		}
		su.data.ss = &s_x;
		su.len = 1;
		check(pm.insert(tree_payload::make_udata(su), tree_payload::make_string("x")) &&
			pm.size() == 3 && !pm.insert(tree_payload::make_string("x"),
				tree_payload::make_string("dup")) && pm.contains(tree_payload::make_string("x")),
			"pma: udata string equals native string");
		check(pm.contains(tree_payload::make_udata(su)) && pm.validate(), "pma: udata string contains");
		pm.inorder_keys(keys);
		check(keys.size() == 3, "pma: udata string keys size");
	}
	{
		Ctree_payload_map pm;
		char buf[2] = { 'a', 'b' };
		char anchor = 0;
		Udata bu;
		std::vector<tree_payload> keys;

		bu = Udata();
		bu.type = UdataType::buffer;
		bu.data.buffer.start = nullptr;
		bu.data.buffer.end = nullptr;
		check(pm.insert(tree_payload::make_udata(bu), tree_payload::make_string("null")) &&
			pm.size() == 1, "pma: buffer null key");
		bu.data.buffer.start = &anchor;
		bu.data.buffer.end = &anchor;
		check(pm.insert(tree_payload::make_udata(bu), tree_payload::make_string("empty")) &&
			pm.size() == 2 && !pm.insert(tree_payload::make_bytes(""),
				tree_payload::make_string("dup")), "pma: empty buffer equals bytes empty");
		bu.data.buffer.start = buf;
		bu.data.buffer.end = buf + 2;
		check(pm.insert(tree_payload::make_udata(bu), tree_payload::make_string("ab")) &&
			pm.size() == 3 && !pm.insert(tree_payload::make_bytes("ab"),
				tree_payload::make_string("dup")) &&
			pm.contains(tree_payload::make_bytes("ab")), "pma: buffer equals bytes");
		check(pm.contains(tree_payload::make_udata(bu)) && pm.validate(), "pma: buffer contains");
		pm.inorder_keys(keys);
		check(keys.size() == 3, "pma: buffer keys size");
	}
	{
		Ctree_payload_map wm;
		std::vector<tree_payload> keys;

		check(wm.insert(tree_payload::make_wstring(L"beta"), tree_payload::make_string("b")) &&
			wm.insert(tree_payload::make_wstring(L"alpha"), tree_payload::make_string("a")) &&
			wm.size() == 2 && wm.validate(), "pma: wstring keys");
		wm.inorder_keys(keys);
		check(keys.size() == 2 && keys[0] < keys[1] &&
			wm.contains(tree_payload::make_wstring(L"alpha")), "pma: wstring order/contains");
	}
	{
		int arr[2] = { 1, 2 };
		Udata ua;
		tree_payload pk;
		Ctree_payload_map am;

		ua = Udata();
		ua.type = UdataType::int_ip;
		ua.data.ip = arr;
		ua.len = 2;
		pk = tree_payload::make_udata(ua);
		check(!pk.is_none(), "pma: typed pointer array payload");
		check(am.insert(pk, tree_payload::make_string("arr")) && am.size() == 1 &&
			am.contains(pk) && am.validate(), "pma: typed pointer array key");
		check(am.erase(pk) && am.empty() && am.validate(), "pma: typed pointer array erase");
	}
	// ---- mixed canonical keys strictly ordered ----
	{
		Ctree_payload_map mix;
		Object obj;
		Point *cp = new Point();
		std::vector<tree_payload> keys;
		int a = 1;
		size_t i;
		bool ordered = true;

		obj.name = "obj";
		cp->x = 4;
		cp->y = 5;
		check(mix.insert(tree_payload::make_none(), tree_payload::make_string("none")) &&
			mix.insert(tree_payload::make_bool(false), tree_payload::make_string("bf")) &&
			mix.insert(tree_payload::make_bool(true), tree_payload::make_string("bt")) &&
			mix.insert(tree_payload::make_int(-5), tree_payload::make_string("int")) &&
			mix.insert(tree_payload::make_string("s"), tree_payload::make_string("str")) &&
			mix.insert(tree_payload::make_bytes("b"), tree_payload::make_string("bytes")) &&
			mix.insert(tree_payload::make_wstring(L"w"), tree_payload::make_string("wstr")) &&
			mix.insert(tree_payload::make_pointer(&a), tree_payload::make_string("ptr")) &&
			mix.insert(tree_payload::make_object(&obj), tree_payload::make_string("obj")) &&
			mix.insert(tree_payload::make_custom(cp, sizeof(Point), &point_ops, true),
				tree_payload::make_string("custom")) && mix.size() == 10 && mix.validate(),
			"pma: mixed keys insert");
		mix.inorder_keys(keys);
		for (i = 1; i < keys.size(); ++i)
		{
			if (!(keys[i - 1].compare(keys[i]) < 0)) ordered = false;
		}
		check(keys.size() == 10 && ordered, "pma: mixed keys strictly ordered");
		check(mix.contains(tree_payload::make_none()) &&
			mix.contains(tree_payload::make_object(&obj)) &&
			mix.contains(tree_payload::make_pointer(&a)), "pma: mixed contains");
		{
			Point q;
			tree_payload out;

			q.x = 4; q.y = 5;
			check(mix.get_value(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false),
				out) && out == tree_payload::make_string("custom"), "pma: mixed custom get");
		}
	}
	// ---- custom comparators with ctx + Object/pointer key semantics ----
	{
		MapNameCtx nctx;
		Object oa;
		Object ob;
		Object oc;
		Object od;
		Ctree_payload_map om;
		std::vector<tree_payload> keys;

		nctx.reverse = true;
		oa.name = "alpha";
		ob.name = "beta";
		oc.name = "alpha";
		od.name = "gamma";
		om = Ctree_payload_map(map_payload_object_name_ctx_cmp, &nctx);
		check(om.key_comparator() == map_payload_object_name_ctx_cmp &&
			om.key_comparator_ctx() == &nctx, "pma: object ctx accessor");
		check(om.insert(tree_payload::make_object(&oa), tree_payload::make_string("A")) &&
			om.insert(tree_payload::make_object(&ob), tree_payload::make_string("B")) &&
			om.insert(tree_payload::make_object(&oc), tree_payload::make_string("C")) &&
			om.insert(tree_payload::make_object(&od), tree_payload::make_string("D")) &&
			om.size() == 4 && om.validate(), "pma: object reverse insert");
		om.inorder_keys(keys);
		check(keys.size() == 4 &&
			((const Object *)keys[0].object())->name == "gamma" &&
			((const Object *)keys[1].object())->name == "beta" &&
			((const Object *)keys[2].object())->name == "alpha" &&
			((const Object *)keys[3].object())->name == "alpha" &&
			keys[2].object() != keys[3].object(), "pma: object reverse order + same-name distinct");
		{
			tree_payload out;

			check(om.get_value(tree_payload::make_object(&oa), out) &&
				out == tree_payload::make_string("A") &&
				om.get_value(tree_payload::make_object(&oc), out) &&
				out == tree_payload::make_string("C"), "pma: same-name object lookup");
		}
		{
			Ctree_payload_map copy = om;

			check(copy.key_comparator_ctx() == &nctx && copy.size() == 4 && copy.validate(),
				"pma: object comparator copy");
			check(copy.erase(tree_payload::make_object(&od)) && om.contains(tree_payload::make_object(&od)),
				"pma: object copy independence");
		}
	}
	{
		MapPtrCtx pctx;
		int a = 10;
		int b = 20;
		int c = 15;
		Ctree_payload_map pm(map_payload_intptr_ctx_cmp, &pctx);
		std::vector<tree_payload> keys;
		Ctree_payload_map moved;

		pctx.sign = -1;
		check(pm.insert(tree_payload::make_pointer(&a), tree_payload::make_string("a")) &&
			pm.insert(tree_payload::make_pointer(&b), tree_payload::make_string("b")) &&
			pm.insert(tree_payload::make_pointer(&c), tree_payload::make_string("c")) &&
			pm.size() == 3 && pm.validate(), "pma: ptr ctx insert");
		pm.inorder_keys(keys);
		check(keys.size() == 3 && *(const int *)keys[0].pointer() == 20 &&
			*(const int *)keys[1].pointer() == 15 &&
			*(const int *)keys[2].pointer() == 10, "pma: ptr ctx descending by value");
		{
			tree_payload out;

			check(pm.get_value(tree_payload::make_pointer(&c), out) &&
				out == tree_payload::make_string("c") && pm.validate(), "pma: ptr ctx get");
		}
		moved = std::move(pm);
		check(pm.empty() && moved.size() == 3 && moved.key_comparator_ctx() == &pctx &&
			moved.validate(), "pma: ptr ctx move keeps comparator");
		{
			std::vector<tree_payload> mkeys;

			moved.inorder_keys(mkeys);
			check(mkeys.size() == 3 && *(const int *)mkeys[0].pointer() == 20,
				"pma: moved ordering kept");
		}
	}
	// ---- borrowed/owned custom key lifetime ----
	{
		Ctree_payload_map pm;
		Point *kp = new Point();
		Point q;
		tree_payload out;

		kp->x = 7;
		kp->y = 8;
		q.x = 7;
		q.y = 8;
		check(pm.insert(tree_payload::make_custom(kp, sizeof(Point), &point_ops, true),
			tree_payload::make_string("v")) && pm.size() == 1, "pma: owned custom key");
		check(pm.contains(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false)) &&
			pm.get_value(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false), out) &&
			out == tree_payload::make_string("v"), "pma: borrowed lookup custom key");
		{
			Ctree_payload_map copy = pm;

			check(copy.validate() && copy.contains(tree_payload::make_custom(&q, sizeof(Point),
				&point_ops, false)), "pma: custom copy lookup");
			check(copy.erase(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false)) &&
				pm.size() == 1, "pma: custom copy erase by borrowed");
		}
		check(pm.erase(tree_payload::make_custom(&q, sizeof(Point), &point_ops, false)) &&
			pm.empty() && pm.validate(), "pma: custom erase by borrowed");
	}
}



// ---- G11: value transforms, pruning, zip, compare, canonical hashing -------

struct G11IncCtx
{
	long long delta;
	int fail_at;
	int calls;
	G11IncCtx() : delta(0), fail_at(-1), calls(0) {}
};

static bool g11_map_inc(void *vctx, const tree_node *node, tree_payload &out)
{
	G11IncCtx *c = (G11IncCtx *)vctx;
	tree_payload v = Ctree_generic::value_of(node);
	long long x = 0;

	++c->calls;
	if (c->fail_at >= 0 && v.is_numeric() && v.as_int() == c->fail_at) return false;
	if (!v.to_int(x)) return false;
	out = tree_payload::make_int(x + c->delta);
	return true;
}

static tree_payload g11_describe_value(const tree_node *node)
{
	tree_payload v = Ctree_generic::value_of(node);

	if (v.kind() == TreePayloadKind::custom && v.ops() != nullptr &&
		v.ops()->to_text != nullptr)
	{
		std::string text;

		if (v.ops()->to_text(v.custom_data(), v.custom_size(), text))
		{
			return tree_payload::make_string(text);
		}
	}
	return tree_payload::make_string(v.format());
}

static bool g11_map_describe(void *vctx, const tree_node *node, tree_payload &out)
{
	(void)vctx;
	out = g11_describe_value(node);
	return true;
}

static bool g11_map_fail_always(void *vctx, const tree_node *node, tree_payload &out)
{
	(void)vctx;
	(void)node;
	out = tree_payload::make_string("unused");
	return false;
}

static bool g11_keep_all(void *vctx, const tree_node *node)
{
	(void)vctx;
	(void)node;
	return true;
}

static bool g11_keep_even(void *vctx, const tree_node *node)
{
	(void)vctx;
	return (Ctree_generic::value_of(node).as_int() % 2) == 0;
}

static bool g11_keep_startswith(void *vctx, const tree_node *node)
{
	const char *prefix = (const char *)vctx;
	size_t n = std::strlen(prefix);

	return node->label.size() >= n && node->label.compare(0, n, prefix) == 0;
}

static bool g11_zip_sum(void *vctx, const tree_payload &a, const tree_payload &b,
	tree_payload &out)
{
	long long x = 0;
	long long y = 0;

	(void)vctx;
	if (!a.to_int(x) || !b.to_int(y)) return false;
	out = tree_payload::make_int(x + y);
	return true;
}

static bool g11_zip_join(void *vctx, const tree_payload &a, const tree_payload &b,
	tree_payload &out)
{
	(void)vctx;
	out = tree_payload::make_string(a.format() + "+" + b.format());
	return true;
}

static bool g11_zip_sum_abort(void *vctx, const tree_payload &a, const tree_payload &b,
	tree_payload &out)
{
	int fail_at = *(const int *)vctx;
	long long x = 0;
	long long y = 0;

	if (a.to_int(x) && b.to_int(y))
	{
		if (x == fail_at) return false;
		out = tree_payload::make_int(x + y);
		return true;
	}
	return false;
}

static void g11_brute_prune(Ctree &out, const tree_node *src, tree_node *parent,
	tree_filter_fn keep, void *ctx)
{
	bool k = keep(ctx, src);
	tree_node *on = parent;
	size_t i;

	if (k)
	{
		on = (parent == nullptr) ? out.new_root(src->value, src->label) :
			out.new_child(parent, src->value, src->label);
		if (on != nullptr)
		{
			on->type = src->type;
			on->property = src->property;
		}
	}
	for (i = 0; i < src->sub_node_count(); ++i)
	{
		g11_brute_prune(out, src->child(i), k ? on : parent, keep, ctx);
	}
}

static bool g11_forest_equal(const Ctree &a, const Ctree &b)
{
	size_t i;

	if (a.root_count() != b.root_count()) return false;
	for (i = 0; i < a.root_count(); ++i)
	{
		if (!Ctree_generic::equal(a.root(i), b.root(i), nullptr, tree_match_all)) return false;
	}
	return true;
}

static void test_g11_transforms()
{
	// ---- shared test tree with ints, strings, Udata, custom, legacy-only ----
	Ctree base;
	tree_node *r = base.new_root(tree_payload::make_int(1), "r");

	r->type = 1;
	r->property = 2;
	tree_node *a = base.new_child(r, tree_payload::make_int(2), "a");
	tree_node *s = base.new_child(a, tree_payload::make_string("hello"), "s");
	Udata u;
	tree_node *un;
	Point *bp = new Point();
	tree_node *b;
	tree_node *leg;

	u = Udata();
	u.type = UdataType::int_i;
	u.data.i = 5;
	un = base.new_child(a, tree_payload::make_udata(u), "u");
	leg = base.new_child(r, 9, "legacy");
	leg->type = 4;
	leg->property = -5;
	bp->x = 6;
	bp->y = 7;
	b = base.new_child(r, tree_payload::make_custom(bp, sizeof(Point), &point_ops, true), "b");
	(void)s;
	(void)un;
	(void)leg;
	(void)b;

	// ---- map_values: describe (all payload families), metadata/legacy preserved ----
	{
		Ctree out;
		size_t i;

		check(Ctree_generic::map_values(r, g11_map_describe, nullptr, out), "g11: map_values describe");
		check(out.root_count() == 1 && out.size() == base.size(),
			"g11: map_values shape");
		{
			std::vector<tree_node *> src_nodes;
			std::vector<tree_node *> dst_nodes;

			Ctree_algo::preorder(const_cast<tree_node *>(r), src_nodes);
			Ctree_algo::preorder(const_cast<tree_node *>(out.root(0)), dst_nodes);
			check(src_nodes.size() == dst_nodes.size(), "g11: map_values node count");
			for (i = 0; i < src_nodes.size() && i < dst_nodes.size(); ++i)
			{
				if (dst_nodes[i]->label != src_nodes[i]->label ||
					dst_nodes[i]->type != src_nodes[i]->type ||
					dst_nodes[i]->property != src_nodes[i]->property ||
					dst_nodes[i]->value != src_nodes[i]->value ||
					dst_nodes[i]->payload != g11_describe_value(src_nodes[i]))
				{
					check(false, "g11: map_values node mismatch");
					break;
				}
			}
			if (i == src_nodes.size()) check(true, "g11: map_values fields+values");
		}
		check(Ctree_generic::map_values(r, g11_map_describe, nullptr, out), "g11: map_values idempotent target reuse");
		check(base.root(0)->payload == tree_payload::make_int(1), "g11: original unchanged");
	}
	// ---- map_values: inc on numeric/Udata/legacy; failure; null/fn; forest ----
	{
		Ctree out;
		Ctree t;
		G11IncCtx ictx;
		long long v = 0;
		tree_node *tr;
		tree_node *tleg;

		ictx.delta = 5;
		check(Ctree_generic::map_values(base.root(0), g11_map_inc, &ictx, out) == false,
			"g11: map_values inc fails on nonnumeric");
		check(out.empty(), "g11: map_values failure clears out");
		tr = t.new_root(tree_payload::make_int(10), "root");
		t.new_child(tr, tree_payload::make_int(1), "c1");
		tleg = t.new_child(tr, 20, "legacy");
		tleg->type = 2;
		{
			Udata uu;

			uu = Udata();
			uu.type = UdataType::int_i;
			uu.data.i = 30;
			t.new_child(tr, tree_payload::make_udata(uu), "ud");
		}
		ictx.calls = 0;
		check(Ctree_generic::map_values(tr, g11_map_inc, &ictx, out) && ictx.calls == 4,
			"g11: map_values inc numeric");
		{
			std::vector<tree_node *> nodes;

			Ctree_algo::preorder(const_cast<tree_node *>(out.root(0)), nodes);
			check(nodes.size() == 4 && nodes[0]->payload == tree_payload::make_int(15) &&
				nodes[1]->payload == tree_payload::make_int(6) &&
				nodes[2]->payload == tree_payload::make_int(25) &&
				nodes[2]->value == 20 && nodes[2]->type == 2 &&
				nodes[3]->payload == tree_payload::make_int(35),
				"g11: map_values inc results/legacy");
		}
		ictx.fail_at = 10;
		check(!Ctree_generic::map_values(tr, g11_map_inc, &ictx, out) && out.empty(),
			"g11: map_values callback abort");
		check(!Ctree_generic::map_values(tr, nullptr, &ictx, out) && out.empty(),
			"g11: map_values null callback");
		check(Ctree_generic::map_values((const tree_node *)nullptr, g11_map_inc, &ictx, out) &&
			out.empty(), "g11: map_values null root");
		check(!Ctree_generic::map_values(tr, g11_map_fail_always, nullptr, out) && out.empty(),
			"g11: map_values always-fail");
		// forest
		{
			Ctree forest;
			Ctree fout;
			long long v1 = 0;

			(void)v1;
			forest.new_root(tree_payload::make_int(7), "f1");
			forest.new_root(tree_payload::make_int(8), "f2");
			ictx = G11IncCtx();
			ictx.delta = 1;
			check(Ctree_generic::map_values(forest, g11_map_inc, &ictx, fout) &&
				fout.root_count() == 2 && fout.size() == 2,
				"g11: map_values forest");
			check(fout.root(0)->payload == tree_payload::make_int(8) &&
				fout.root(1)->payload == tree_payload::make_int(9), "g11: map_values forest values");
			(void)v;
		}
	}
	// ---- map_values malformed + deep chain ----
	{
		Ctree out;
		G11IncCtx ictx;
		tree_node bad;
		tree_node cyc;
		tree_node ch;

		ictx.delta = 1;
		bad.value = 1;
		bad.sub_node.push_back((void *)nullptr);
		check(!Ctree_generic::map_values(&bad, g11_map_inc, &ictx, out) && out.empty(),
			"g11: map_values null child rejected");
		cyc.value = 1;
		ch.value = 2;
		cyc.sub_node.push_back((void *)&ch);
		ch.parent = &cyc;
		ch.sub_node.push_back((void *)&cyc);
		cyc.parent = &ch;
		check(!Ctree_generic::map_values(&cyc, g11_map_inc, &ictx, out) && out.empty(),
			"g11: map_values cycle rejected");
		cyc.sub_node.clear();
		ch.sub_node.clear();
		cyc.parent = nullptr;
		ch.parent = nullptr;
	}
	{
		Ctree deep;
		Ctree out;
		G11IncCtx ictx;
		tree_node *cur = deep.new_root(tree_payload::make_int(0));
		int i;

		for (i = 1; i < 20000; ++i) cur = deep.new_child(cur, tree_payload::make_int(i));
		ictx.delta = 1;
		check(Ctree_generic::map_values(deep.root(0), g11_map_inc, &ictx, out),
			"g11: map_values deep chain");
		check(out.size() == 20000 && out.root(0)->payload == tree_payload::make_int(1),
			"g11: map_values deep chain values");
	}

	// ---- prune_clone: promotion order, root promotion, forest, payload copy ----
	{
		Ctree tree;
		Ctree out;
		tree_node *rt = tree.new_root(tree_payload::make_int(1), "drop-root");
		tree_node *p = tree.new_child(rt, tree_payload::make_int(2), "drop-p");
		tree_node *k1 = tree.new_child(p, tree_payload::make_int(3), "keep1");
		tree_node *k2 = tree.new_child(p, tree_payload::make_int(5), "keep2");
		tree_node *k3 = tree.new_child(rt, tree_payload::make_int(7), "keep3");
		tree_node *p2 = tree.new_child(rt, tree_payload::make_int(8), "drop-p2");
		tree_node *k4 = tree.new_child(p2, tree_payload::make_int(9), "keep4");
		size_t kept;

		tree.new_child(k1, tree_payload::make_int(4), "keep1c");
		kept = Ctree_generic::prune_clone(rt, g11_keep_startswith, (void *)"keep", out);
		check(kept == 5 && out.root_count() == 4 && out.size() == 5,
			"g11: prune promotion counts");
		check(out.root(0)->label == "keep1" && out.root(0)->child(0)->label == "keep1c" &&
			out.root(1)->label == "keep2" && out.root(2)->label == "keep3" &&
			out.root(3)->label == "keep4", "g11: prune promotion roots/order");
		check(k1 != nullptr && k2 != nullptr && k3 != nullptr && k4 != nullptr, "g11: prune nodes");
		(void)p2;
	}
	{
		Ctree tree;
		tree_node *rt = tree.new_root(tree_payload::make_int(1), "keep-root");
		tree_node *x = tree.new_child(rt, tree_payload::make_int(2), "drop-x");
		tree_node *k1 = tree.new_child(x, tree_payload::make_int(3), "keep1");
		tree_node *k2 = tree.new_child(x, tree_payload::make_int(4), "keep2");
		tree_node *k3 = tree.new_child(rt, tree_payload::make_int(5), "keep3");
		Ctree out;
		size_t kept;

		kept = Ctree_generic::prune_clone(rt, g11_keep_startswith, (void *)"keep", out);
		check(kept == 4 && out.size() == 4 && out.root_count() == 1 &&
			out.root(0)->label == "keep-root" &&
			out.root(0)->sub_node_count() == 3 && out.root(0)->child(0)->label == "keep1" &&
			out.root(0)->child(1)->label == "keep2" && out.root(0)->child(2)->label == "keep3",
			"g11: prune child promotion under kept parent");
		(void)k1;
		(void)k2;
		(void)k3;
	}
	{
		// payload copy (custom owned, Udata, string binary, legacy), keep all
		Ctree out;
		size_t kept;

		kept = Ctree_generic::prune_clone(r, g11_keep_all, nullptr, out);
		check(kept == base.size() && out.root_count() == 1 && out.size() == base.size() &&
			g11_forest_equal(base, out), "g11: prune keep all equals base");
		check(Ctree_generic::prune_clone(base.root(0), g11_keep_all, nullptr, out) ==
			base.size() && g11_forest_equal(base, out),
			"g11: prune payload copy reuse");
		// keep none
		{
			Ctree none_out;

			check(Ctree_generic::prune_clone(base.root(0), g11_keep_startswith,
				(void *)"zzz", none_out) == 0 && none_out.empty(),
				"g11: prune keep none");
		}
		// null args
		{
			Ctree nout;

			check(Ctree_generic::prune_clone((const tree_node *)nullptr, g11_keep_all,
				nullptr, nout) == 0 && nout.empty(), "g11: prune null root");
			check(Ctree_generic::prune_clone(r, nullptr, nullptr, nout) == 0 && nout.empty(),
				"g11: prune null keep");
		}
		// forest + promoted roots + shared roots skipped
		{
			Ctree forest;
			Ctree fout;
			Ctree_db db;
			tree_node *fr1 = forest.new_root(tree_payload::make_int(1), "drop-f1");
			tree_node *fk = forest.new_child(fr1, tree_payload::make_int(2), "keep-f1");
			tree_node *fr2 = forest.new_root(tree_payload::make_int(3), "keep-f2");
			size_t cnt;

			(void)fk;
			(void)fr2;
			forest.new_root(tree_payload::make_int(4), "drop-f3");
			cnt = Ctree_generic::prune_clone(forest, g11_keep_startswith, (void *)"keep", fout);
			check(cnt == 2 && fout.root_count() == 2 && fout.root(0)->label == "keep-f1" &&
				fout.root(1)->label == "keep-f2", "g11: prune forest roots");
			(void)db;
		}
		// cycles / null children: safe, no infinite loop
		{
			tree_node cyc;
			tree_node ch;
			Ctree cout;

			cyc.value = 1;
			cyc.label = "keep-cyc";
			ch.value = 2;
			ch.label = "keep-ch";
			cyc.sub_node.push_back((void *)&ch);
			ch.parent = &cyc;
			ch.sub_node.push_back((void *)&cyc);
			cyc.parent = &ch;
			check(Ctree_generic::prune_clone(&cyc, g11_keep_all, nullptr, cout) == 2 &&
				cout.size() == 2, "g11: prune cycle safe");
			cyc.sub_node.clear();
			ch.sub_node.clear();
			cyc.parent = nullptr;
			ch.parent = nullptr;
		}
		{
			tree_node root;
			Ctree cout;

			root.value = 5;
			root.label = "keep";
			root.sub_node.push_back((void *)nullptr);
			check(Ctree_generic::prune_clone(&root, g11_keep_all, nullptr, cout) == 1 &&
				cout.size() == 1, "g11: prune null child skipped");
			root.sub_node.clear();
		}
	}
	// ---- prune differential vs recursive brute ----
	{
		int iter;
		bool ok = true;

		for (iter = 0; iter < 50 && ok; ++iter)
		{
			Ctree x;
			Ctree got;
			Ctree exp;
			tree_node *root = build_legacy_random_tree(x, 1 + (int)(rng_next() % 12));
			size_t got_n;
			size_t exp_n = 0;

			g11_brute_prune(exp, root, nullptr, g11_keep_even, nullptr);
			{
				std::vector<tree_node *> nodes;

				Ctree_algo::preorder(root, nodes);
				for (size_t k = 0; k < nodes.size(); ++k)
				{
					if (g11_keep_even(nullptr, nodes[k])) ++exp_n;
				}
			}
			got_n = Ctree_generic::prune_clone(root, g11_keep_even, nullptr, got);
			if (got_n != exp_n || got.size() != exp_n || !g11_forest_equal(exp, got))
			{
				ok = false;
			}
		}
		check(ok, "g11: prune random differential vs brute");
	}
	// ---- prune deep chain ----
	{
		Ctree deep;
		Ctree out;
		tree_node *cur = deep.new_root(tree_payload::make_int(1));
		int i;

		for (i = 2; i <= 20000; ++i) cur = deep.new_child(cur, tree_payload::make_int(i));
		check(Ctree_generic::prune_clone(deep.root(0), g11_keep_even, nullptr, out) == 10000 &&
			out.size() == 10000 && out.root_count() == 1 &&
			out.root(0)->payload == tree_payload::make_int(2), "g11: prune deep chain");
	}

	// ---- zip_values ----
	{
		Ctree a;
		Ctree b;
		Ctree out;
		tree_node *ar = a.new_root(tree_payload::make_int(1), "ra");
		tree_node *br = b.new_root(tree_payload::make_int(10), "rb");

		ar->type = 1;
		ar->property = 2;
		br->type = 8;
		br->property = 9;
		tree_node *ac1 = a.new_child(ar, tree_payload::make_int(2), "a1");
		tree_node *bc1 = b.new_child(br, tree_payload::make_int(20), "b1");
		tree_node *ac2 = a.new_child(ar, tree_payload::make_int(3), "a2");
		tree_node *bc2 = b.new_child(br, tree_payload::make_int(30), "b2");
		tree_node *acl = a.new_child(ac1, tree_payload::make_string("x"), "ax");
		tree_node *bcl = b.new_child(bc1, tree_payload::make_string("y"), "by");
		std::vector<tree_node *> nodes;

		(void)ac2;
		(void)bc2;
		check(Ctree_generic::zip_values(ar, br, g11_zip_sum, nullptr, out) == false &&
			out.empty(), "g11: zip mismatch (strings not sums) clears out");
		check(Ctree_generic::zip_values(ar, br, g11_zip_join, nullptr, out) &&
			out.size() == 4 && out.root(0)->label == "ra" &&
			out.root(0)->type == 1 && out.root(0)->property == 2 &&
			out.root(0)->payload == tree_payload::make_string("int(1)+int(10)") &&
			out.root(0)->child(0)->payload ==
				tree_payload::make_string("int(2)+int(20)") &&
			out.root(0)->child(0)->child(0)->payload ==
				tree_payload::make_string("string[1]:78+string[1]:79"),
			"g11: zip join values + metadata from a");
		check(out.root(0)->child(1)->label == "a2" &&
			out.root(0)->child(1)->payload == tree_payload::make_string("int(3)+int(30)") &&
			out.root(0)->child(1)->value == 0, "g11: zip child metadata");
		(void)acl;
		(void)bcl;
		// numeric sum on numeric-only trees + legacy value in a
		{
			Ctree x;
			Ctree y;
			Ctree z;
			tree_node *xr = x.new_root(5, "rx");
			tree_node *yr = y.new_root(7, "ry");

			xr->type = 2;
			xr->property = 3;
			tree_node *xc = x.new_child(xr, 6, "cx");

			y.new_child(yr, 8, "cy");
			check(Ctree_generic::zip_values(xr, yr, g11_zip_sum, nullptr, z) &&
				z.size() == 2 && z.root(0)->payload == tree_payload::make_int(12) &&
				z.root(0)->value == 5 && z.root(0)->type == 2 &&
				z.root(0)->property == 3 && z.root(0)->label == "rx" &&
				z.root(0)->child(0)->payload == tree_payload::make_int(14) &&
				z.root(0)->child(0)->value == 6, "g11: zip legacy sum");
			(void)xc;
		}
		// callback abort, nulls, malformed, shape mismatch, deep
		{
			Ctree z;
			int fail = 2;
			tree_node bad;
			tree_node cyc;
			tree_node ch;
			Ctree small;
			Ctree big;

			check(!Ctree_generic::zip_values(ar, br, g11_zip_sum_abort, &fail, z) && z.empty(),
				"g11: zip callback abort clears out");
			check(!Ctree_generic::zip_values(ar, nullptr, g11_zip_join, nullptr, z) && z.empty(),
				"g11: zip one null false");
			check(Ctree_generic::zip_values((const tree_node *)nullptr,
				(const tree_node *)nullptr, g11_zip_join, nullptr, z) && z.empty(),
				"g11: zip both null empty true");
			check(!Ctree_generic::zip_values(ar, br, nullptr, nullptr, z) && z.empty(),
				"g11: zip null callback");
			bad.value = 1;
			bad.sub_node.push_back((void *)nullptr);
			check(!Ctree_generic::zip_values(&bad, &bad, g11_zip_join, nullptr, z) && z.empty(),
				"g11: zip malformed null child");
			cyc.value = 1;
			ch.value = 2;
			cyc.sub_node.push_back((void *)&ch);
			ch.parent = &cyc;
			ch.sub_node.push_back((void *)&cyc);
			cyc.parent = &ch;
			check(!Ctree_generic::zip_values(&cyc, &cyc, g11_zip_join, nullptr, z) && z.empty(),
				"g11: zip cycle rejected");
			cyc.sub_node.clear();
			ch.sub_node.clear();
			cyc.parent = nullptr;
			ch.parent = nullptr;
			small.new_root(1, "s");
			big.new_root(1, "s");
			big.new_child(big.root(0), 2, "extra");
			check(!Ctree_generic::zip_values(small.root(0), big.root(0), g11_zip_join,
				nullptr, z) && z.empty(), "g11: zip shape mismatch");
			// swapped child order (same counts, different shape? same shape but values swapped)
			{
				Ctree t1;
				Ctree t2;
				Ctree zo;
				tree_node *r1 = t1.new_root(1, "r");
				tree_node *r2 = t2.new_root(1, "r");

				t1.new_child(r1, 2, "x");
				t1.new_child(r1, 3, "y");
				t2.new_child(r2, 4, "x");
				t2.new_child(r2, 5, "y");
				check(Ctree_generic::zip_values(r1, r2, g11_zip_sum, nullptr, zo) &&
					zo.root(0)->child(0)->payload == tree_payload::make_int(6) &&
					zo.root(0)->child(1)->payload == tree_payload::make_int(8),
					"g11: zip ordered child values");
			}
		}
		// zip self deep chain
		{
			Ctree deep;
			Ctree z;
			tree_node *cur = deep.new_root(tree_payload::make_int(1));
			int i;

			for (i = 2; i <= 5000; ++i) cur = deep.new_child(cur, tree_payload::make_int(i));
			check(Ctree_generic::zip_values(deep.root(0), deep.root(0), g11_zip_sum,
				nullptr, z) && z.size() == 5000 &&
				z.root(0)->payload == tree_payload::make_int(2), "g11: zip deep chain");
		}
	}
	// ---- compare ----
	{
		Ctree x;
		Ctree y;
		int c = 99;
		tree_node *xr = x.new_root(tree_payload::make_int(1), "r");
		tree_node *yr = y.new_root(tree_payload::make_int(1), "r");

		xr->type = 2;
		xr->property = 3;
		yr->type = 2;
		yr->property = 3;
		tree_node *x1 = x.new_child(xr, tree_payload::make_int(2), "a");
		tree_node *y1 = y.new_child(yr, tree_payload::make_int(2), "a");
		Ctree xc = x;

		(void)x1;
		(void)y1;
		check(Ctree_generic::compare(xr, yr, c, nullptr, tree_match_all) && c == 0,
			"g11: compare equal");
		check(Ctree_generic::compare(xr, xc.root(0), c, nullptr, tree_match_all) && c == 0,
			"g11: compare clone equal");
		check(Ctree_generic::compare(xr, yr, c, nullptr, 0) && c == 0, "g11: compare pure shape equal");
		yr->child(0)->set_payload(tree_payload::make_int(5));
		check(Ctree_generic::compare(xr, yr, c) && c == -1, "g11: compare value less");
		check(Ctree_generic::compare(yr, xr, c) && c == 1, "g11: compare value greater");
		check(Ctree_generic::compare(xr, yr, c, nullptr, 0) && c == 0,
			"g11: compare ignores value with flags 0");
		yr->child(0)->set_payload(tree_payload::make_int(2));
		yr->label = "z";
		check(Ctree_generic::compare(xr, yr, c) && c == 0, "g11: compare ignores label default");
		check(Ctree_generic::compare(xr, yr, c, nullptr, tree_match_labels) && c == -1,
			"g11: compare label flag");
		yr->label = "r";
		yr->type = 9;
		check(Ctree_generic::compare(xr, yr, c, nullptr, tree_match_labels) && c == 0,
			"g11: compare ignores type default");
		check(Ctree_generic::compare(xr, yr, c, nullptr,
			tree_match_values | tree_match_type_property) && c == -1, "g11: compare type flag");
		yr->type = 2;
		yr->property = 8;
		check(Ctree_generic::compare(xr, yr, c, nullptr,
			tree_match_values | tree_match_type_property) && c == -1, "g11: compare property flag");
		yr->property = 3;
		// child order / shape
		{
			Ctree s1;
			Ctree s2;
			tree_node *r1 = s1.new_root(1, "r");
			tree_node *r2 = s2.new_root(1, "r");

			s1.new_child(r1, 2, "a");
			s1.new_child(r1, 3, "b");
			s2.new_child(r2, 3, "b");
			s2.new_child(r2, 2, "a");
			check(Ctree_generic::compare(r1, r2, c) && c == -1, "g11: compare child order");
			check(Ctree_generic::compare(r2, r1, c) && c == 1, "g11: compare child order reverse");
		}
		{
			Ctree s1;
			Ctree s2;
			tree_node *r1 = s1.new_root(1, "r");
			tree_node *r2 = s2.new_root(1, "r");

			s1.new_child(r1, 2, "a");
			s2.new_child(r2, 2, "a");
			s2.new_child(r2, 3, "b");
			check(Ctree_generic::compare(r1, r2, c, nullptr, 0) && c == -1,
				"g11: compare child count");
		}
		// null semantics + malformed
		check(Ctree_generic::compare((const tree_node *)nullptr,
			(const tree_node *)nullptr, c) && c == 0, "g11: compare null/null");
		check(Ctree_generic::compare((const tree_node *)nullptr, xr, c) && c == -1,
			"g11: compare null < nonnull");
		check(Ctree_generic::compare(xr, (const tree_node *)nullptr, c) && c == 1,
			"g11: compare nonnull > null");
		{
			tree_node bad;
			tree_node cyc;
			tree_node ch;
			int before = 77;

			bad.value = 1;
			bad.sub_node.push_back((void *)nullptr);
			c = before;
			check(!Ctree_generic::compare(&bad, &bad, c) && c == before,
				"g11: compare malformed keeps out");
			cyc.value = 1;
			ch.value = 2;
			cyc.sub_node.push_back((void *)&ch);
			ch.parent = &cyc;
			ch.sub_node.push_back((void *)&cyc);
			cyc.parent = &ch;
			check(!Ctree_generic::compare(&cyc, &cyc, c) && c == before,
				"g11: compare cycle rejected");
			cyc.sub_node.clear();
			ch.sub_node.clear();
			cyc.parent = nullptr;
			ch.parent = nullptr;
		}
		// traits compare
		{
			Ctree ta;
			Ctree tb;
			tree_traits traits;

			ta.new_root(tree_payload::make_int(9), "a");
			tb.new_root(tree_payload::make_int(1), "b");
			traits.compare_node = cmp_by_label;
			check(Ctree_generic::compare(ta.root(0), tb.root(0), c) && c == 1,
				"g11: compare default values");
			check(Ctree_generic::compare(ta.root(0), tb.root(0), c, &traits) && c == -1,
				"g11: compare traits");
		}
		// forest compare
		{
			Ctree f1;
			Ctree f2;
			Ctree f3;
			int fc = 0;

			f1.new_root(1, "a");
			f1.new_root(2, "b");
			f2.new_root(1, "a");
			f2.new_root(2, "b");
			f3.new_root(1, "a");
			check(Ctree_generic::compare(f1, f2, fc) && fc == 0, "g11: forest compare equal");
			check(Ctree_generic::compare(f3, f1, fc) && fc == -1, "g11: forest compare shorter");
			check(Ctree_generic::compare(f1, f3, fc) && fc == 1, "g11: forest compare longer");
			f2.root(1)->set_payload(tree_payload::make_int(3));
			check(Ctree_generic::compare(f1, f2, fc) && fc == -1, "g11: forest compare root values");
		}
		// random: compare==0 iff equal(all); antisymmetry; transitivity
		{
			int iter;
			bool ok = true;

			for (iter = 0; iter < 60 && ok; ++iter)
			{
				Ctree t1;
				Ctree t2;
				tree_node *r1 = build_legacy_random_tree(t1, 1 + (int)(rng_next() % 10));
				tree_node *r2 = build_legacy_random_tree(t2, 1 + (int)(rng_next() % 10));
				int c12 = 0;
				int c21 = 0;
				bool eq = Ctree_generic::equal(r1, r2, nullptr, tree_match_all);

				if (!Ctree_generic::compare(r1, r2, c12, nullptr, tree_match_all) ||
					!Ctree_generic::compare(r2, r1, c21, nullptr, tree_match_all))
				{
					ok = false;
					break;
				}
				if ((c12 == 0) != eq || c12 != -c21) ok = false;
			}
			check(ok, "g11: random compare/equal/antisymmetry");
			{
				std::vector<Ctree *> trees;
				int i;
				int j;
				bool trans = true;

				for (i = 0; i < 6; ++i)
				{
					Ctree *t = new Ctree();
					int n = 1 + (int)(rng_next() % 8);

					build_legacy_random_tree(*t, n);
					trees.push_back(t);
				}
				for (i = 0; i < 6 && trans; ++i)
				{
					for (j = 0; j < 6 && trans; ++j)
					{
						for (int k = 0; k < 6; ++k)
						{
							int cij = 0;
							int cjk = 0;
							int cik = 0;

							Ctree_generic::compare(trees[(size_t)i]->root(0),
								trees[(size_t)j]->root(0), cij);
							if (cij <= 0)
							{
								Ctree_generic::compare(trees[(size_t)j]->root(0),
									trees[(size_t)k]->root(0), cjk);
								if (cjk <= 0)
								{
									Ctree_generic::compare(trees[(size_t)i]->root(0),
										trees[(size_t)k]->root(0), cik);
									if (cik > 0) trans = false;
								}
							}
						}
					}
				}
				for (i = 0; i < (int)trees.size(); ++i) delete trees[(size_t)i];
				check(trans, "g11: random compare transitivity");
			}
		}
		// deep compare
		{
			Ctree d1;
			Ctree d2;
			tree_node *c1 = d1.new_root(0);
			tree_node *c2 = d2.new_root(0);
			int i;
			int dc = 0;

			for (i = 1; i < 20000; ++i)
			{
				c1 = d1.new_child(c1, i);
				c2 = d2.new_child(c2, i);
			}
			check(Ctree_generic::compare(d1.root(0), d2.root(0), dc) && dc == 0,
				"g11: compare deep equal");
			c2->set_payload(tree_payload::make_int(999999));
			check(Ctree_generic::compare(d1.root(0), d2.root(0), dc) && dc == -1,
				"g11: compare deep diff");
		}
	}
	// ---- canonical_hash ----
	{
		Ctree a;
		tree_node *r1 = a.new_root(1, "r");
		tree_node *a1 = a.new_child(r1, 2, "a");
		tree_node *a2 = a.new_child(r1, 3, "b");
		Ctree b;
		tree_node *r2 = b.new_root(1, "r");
		tree_node *b2 = b.new_child(r2, 3, "b");
		tree_node *b1 = b.new_child(r2, 2, "a");
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;
		unsigned long long h3 = 0;
		unsigned long long hr = 0;

		(void)a1;
		(void)a2;
		(void)b1;
		(void)b2;
		check(Ctree_generic::canonical_hash(r1, h1) &&
			Ctree_generic::rooted_iso_hash(r1, hr) && h1 == hr, "g11: canonical root == rooted iso hash");
		check(Ctree_generic::canonical_hash(r1, h1) && Ctree_generic::canonical_hash(r2, h2) &&
			h1 == h2, "g11: canonical child order independent");
		check(Ctree_generic::canonical_hash(r1, h1, nullptr, tree_match_labels) &&
			Ctree_generic::canonical_hash(r2, h2, nullptr, tree_match_labels) && h1 == h2,
			"g11: canonical labels equal");
		r2->label = "z";
		check(Ctree_generic::canonical_hash(r1, h1) &&
			Ctree_generic::canonical_hash(r2, h2) && h1 == h2,
			"g11: canonical default ignores label");
		check(Ctree_generic::canonical_hash(r1, h1, nullptr, tree_match_labels) &&
			Ctree_generic::canonical_hash(r2, h2, nullptr, tree_match_labels) && h1 != h2,
			"g11: canonical labels flag differs");
		check(!Ctree_generic::canonical_hash((const tree_node *)nullptr, h1), "g11: canonical null root");
		{
			tree_node cyc;
			tree_node ch;

			cyc.value = 1;
			ch.value = 2;
			cyc.sub_node.push_back((void *)&ch);
			ch.parent = &cyc;
			ch.sub_node.push_back((void *)&cyc);
			cyc.parent = &ch;
			check(!Ctree_generic::canonical_hash(&cyc, h1), "g11: canonical cycle rejected");
			cyc.sub_node.clear();
			ch.sub_node.clear();
			cyc.parent = nullptr;
			ch.parent = nullptr;
		}
		// forest: root order independent; empty stable; malformed root fails
		{
			Ctree f1;
			Ctree f2;
			Ctree empty;
			unsigned long long fh1 = 0;
			unsigned long long fh2 = 0;

			f1.new_root(1, "x");
			f1.new_root(tree_payload::make_string("s"), "y");
			f2.new_root(tree_payload::make_string("s"), "y");
			f2.new_root(1, "x");
			check(Ctree_generic::canonical_hash(f1, fh1) &&
				Ctree_generic::canonical_hash(f2, fh2) && fh1 == fh2,
				"g11: canonical forest root order independent");
			check(Ctree_generic::canonical_hash(empty, fh1) &&
				Ctree_generic::canonical_hash(empty, fh2) && fh1 == fh2,
				"g11: canonical empty forest stable");
			f2.root(0)->set_payload(tree_payload::make_string("t"));
			check(Ctree_generic::canonical_hash(f1, fh1) &&
				Ctree_generic::canonical_hash(f2, fh2) && fh1 != fh2,
				"g11: canonical forest value diff");
			(void)h3;
		}
	}
}



// ---- G12: Object* ownership/visitor integration ----------------------------

struct G12Object : public Object
{
	static int alive;
	int tag;
	explicit G12Object(int t) : tag(t)
	{
		this->name = "g12-object";
		++alive;
	}
	~G12Object()
	{
		--alive;
	}
};

int G12Object::alive = 0;

struct G12Rec
{
	tree_node *node;
	Object *object;
	bool owned;
	int depth;
	const tree_node *parent;
	size_t index;
	int tag;
	explicit G12Rec() : node(nullptr), object(nullptr), owned(false), depth(-1), parent(nullptr), index(0), tag(-1) {}
};

struct G12ObjectVisitor : public Ctree_visitor
{
	std::vector<G12Rec> recs;
	int visit_calls;
	int object_calls;
	int skip_tag;
	int stop_tag;
	int bad_tag;

	G12ObjectVisitor() : visit_calls(0), object_calls(0), skip_tag(-1), stop_tag(-1), bad_tag(-1) {}

	int visit(tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		++this->visit_calls;
		return tree_visit_continue;
	}

	int visit_object(tree_node *node, Object *object, bool owned, int depth,
		const tree_node *parent, size_t index)
	{
		G12Rec r;

		++this->object_calls;
		r.node = node;
		r.object = object;
		r.owned = owned;
		r.depth = depth;
		r.parent = parent;
		r.index = index;
		r.tag = (object != nullptr) ? ((G12Object *)object)->tag : -1;
		this->recs.push_back(r);
		if (this->bad_tag >= 0 && r.tag == this->bad_tag) return 7;
		if (this->skip_tag >= 0 && r.tag == this->skip_tag) return tree_visit_skip;
		if (this->stop_tag >= 0 && r.tag == this->stop_tag) return tree_visit_stop;
		return tree_visit_continue;
	}
};

struct G12CbCtx
{
	std::vector<G12Rec> recs;
	int skip_tag;
	int stop_tag;
	int bad_tag;
	G12CbCtx() : skip_tag(-1), stop_tag(-1), bad_tag(-1) {}
};

static int g12_object_cb(void *vctx, tree_node *node, Object *object, bool owned,
	int depth, const tree_node *parent, size_t index)
{
	G12CbCtx *c = (G12CbCtx *)vctx;
	G12Rec r;

	r.node = node;
	r.object = object;
	r.owned = owned;
	r.depth = depth;
	r.parent = parent;
	r.index = index;
	r.tag = (object != nullptr) ? ((G12Object *)object)->tag : -1;
	c->recs.push_back(r);
	if (c->bad_tag >= 0 && r.tag == c->bad_tag) return 77;
	if (c->skip_tag >= 0 && r.tag == c->skip_tag) return tree_visit_skip;
	if (c->stop_tag >= 0 && r.tag == c->stop_tag) return tree_visit_stop;
	return tree_visit_continue;
}

static bool g12_map_identity(void *vctx, const tree_node *node, tree_payload &out)
{
	(void)vctx;
	out = node->payload;
	return true;
}

static bool g12_zip_pick_a(void *vctx, const tree_payload &a, const tree_payload &b,
	tree_payload &out)
{
	(void)vctx;
	(void)b;
	out = a;
	return true;
}

static void test_g12_objects()
{
	int base_alive = G12Object::alive;

	// ---- walk_objects: preorder / postorder / callback / forest / skip / stop / invalid ----
	{
		G12Object *a = new G12Object(1);
		G12Object *b = new G12Object(2);
		G12Object c(3);
		G12Object *d = new G12Object(4);
		Ctree t;
		tree_node *r = t.new_root(tree_payload::make_int(1), "root");
		tree_node *an = t.new_child(r, tree_payload::make_owned_object(a), "a");
		tree_node *bn = t.new_child(an, tree_payload::make_owned_object(b), "b");
		tree_node *cn;
		tree_node *sn;
		tree_node *dn;

		t.new_child(bn, tree_payload::make_int(9), "x");
		cn = t.new_child(an, tree_payload::make_object(&c), "c");
		sn = t.new_child(r, tree_payload::make_string("s"), "s");
		dn = t.new_child(r, tree_payload::make_owned_object(d), "d");
		t.new_child(dn, tree_payload::make_object(nullptr), "nullobj");
		t.new_child(dn, tree_payload::make_int(2), "n");
		check(base_alive + 4 == G12Object::alive, "g12: tree objects alive");
		{
			G12ObjectVisitor v;
			tree_walk_stats stats;
			int rc = Ctree_generic::walk_objects(r, tree_preorder, v, &stats);

			check(rc == tree_visit_continue && v.visit_calls == 0 && v.object_calls == 5,
				"g12: walk_objects visitor dispatch count");
			check(v.recs.size() == 5 && v.recs[0].tag == 1 && v.recs[1].tag == 2 &&
				v.recs[2].tag == 3 && v.recs[3].tag == 4 && v.recs[4].tag == -1,
				"g12: walk_objects preorder tags");
			check(v.recs[0].node == an && v.recs[0].object == a && v.recs[0].owned &&
				v.recs[0].depth == 1 && v.recs[0].parent == r && v.recs[0].index == 0,
				"g12: walk_objects first record fields");
			check(v.recs[1].node == bn && v.recs[1].parent == an && v.recs[1].depth == 2 &&
				v.recs[1].owned && v.recs[1].index == 0, "g12: walk_objects nested record");
			check(v.recs[2].node == cn && v.recs[2].object == &c && !v.recs[2].owned &&
				v.recs[2].parent == an && v.recs[2].index == 1, "g12: walk_objects borrowed record");
			check(v.recs[3].node == dn && v.recs[3].object == d && v.recs[3].owned &&
				v.recs[3].parent == r && v.recs[3].index == 2, "g12: walk_objects owned record");
			check(v.recs[4].node == dn->child(0) && v.recs[4].object == nullptr &&
				!v.recs[4].owned && v.recs[4].parent == dn && v.recs[4].index == 0,
				"g12: walk_objects null object record");
			check(stats.visited == t.size() && stats.max_depth == 3, "g12: walk_objects stats");
			(void)sn;
		}
		{
			G12ObjectVisitor v;
			int rc = Ctree_generic::walk_objects(r, tree_postorder, v);

			check(rc == tree_visit_continue && v.object_calls == 5 &&
				v.recs[0].tag == 2 && v.recs[1].tag == 3 && v.recs[2].tag == 1 &&
				v.recs[3].tag == -1 && v.recs[4].tag == 4,
				"g12: walk_objects postorder tags");
		}
		{
			G12CbCtx c;
			tree_walk_stats stats;
			int rc = Ctree_generic::walk_objects(r, tree_preorder, g12_object_cb, &c, &stats);

			check(rc == tree_visit_continue && c.recs.size() == 5 &&
				c.recs[0].tag == 1 && c.recs[3].tag == 4 && c.recs[4].tag == -1 &&
				stats.visited == t.size(), "g12: walk_objects callback");
			check(Ctree_generic::walk_objects(r, tree_preorder, (tree_object_visit_fn)nullptr,
				&c, &stats) == tree_walk_invalid, "g12: walk_objects null callback");
		}
		{
			G12ObjectVisitor v;

			v.skip_tag = 1;
			check(Ctree_generic::walk_objects(r, tree_preorder, v) == tree_visit_continue &&
				v.object_calls == 3 && v.recs[0].tag == 1 && v.recs[1].tag == 4 &&
				v.recs[2].tag == -1, "g12: walk_objects skip subtree");
		}
		{
			G12ObjectVisitor v;

			v.stop_tag = 2;
			check(Ctree_generic::walk_objects(r, tree_preorder, v) == tree_visit_stop &&
				v.object_calls == 2 && v.recs[0].tag == 1 && v.recs[1].tag == 2,
				"g12: walk_objects stop");
		}
		{
			G12ObjectVisitor v;

			v.bad_tag = 1;
			check(Ctree_generic::walk_objects(r, tree_preorder, v) == tree_walk_invalid &&
				v.object_calls == 1, "g12: walk_objects invalid return");
		}
		{
			G12ObjectVisitor v;

			check(Ctree_generic::walk_objects(r, (TreeOrder)9, v) == tree_walk_invalid &&
				v.object_calls == 0, "g12: walk_objects bad order");
		}
		{
			Ctree forest;
			G12ObjectVisitor v;
			G12Object f1(10);
			G12Object f2(11);
			G12Object *fo = new G12Object(12);
			tree_node *fr1 = forest.new_root(tree_payload::make_object(&f1), "f1");

			forest.new_child(fr1, tree_payload::make_int(1), "n");
			forest.new_root(tree_payload::make_owned_object(fo), "f2");
			forest.new_root(tree_payload::make_object(&f2), "f3");
			check(Ctree_generic::walk_objects(forest, tree_preorder, v) == tree_visit_continue &&
				v.object_calls == 3 && v.recs[0].tag == 10 && v.recs[1].tag == 12 &&
				v.recs[2].tag == 11 && v.recs[0].parent == nullptr &&
				v.recs[1].parent == nullptr && v.recs[2].parent == nullptr,
				"g12: walk_objects forest order/parents");
			check(v.recs[0].depth == 0 && v.recs[1].depth == 0 && v.recs[2].depth == 0 &&
				v.recs[0].index == 0 && v.recs[1].index == 1 && v.recs[2].index == 2,
				"g12: walk_objects forest indices");
			{
				G12CbCtx c;

				check(Ctree_generic::walk_objects(forest, tree_preorder, g12_object_cb,
					&c) == tree_visit_continue && c.recs.size() == 3 &&
					c.recs[0].object == &f1 && c.recs[1].owned && c.recs[2].object == &f2,
					"g12: walk_objects forest callback");
			}
			forest.clear();
			check(base_alive + 6 == G12Object::alive, "g12: forest clear deletes owned only");
		}
		// Object-aware generic operations on the same tree
		{
			G12ObjectVisitor v;
			Ctree clone = t;
			Ctree mapped;
			Ctree zi;
			Ctree pr;
			Ctree out;
			tree_node *found;
			unsigned long long h1 = 0;
			unsigned long long h2 = 0;
			int cmp = 9;

			check(Ctree_generic::find_if(r, [](void *ctx, const tree_node *n) -> bool {
				(void)ctx;
				return n->payload.kind() == TreePayloadKind::object && n->payload.object() != nullptr &&
					n->payload.is_owned();
			}, nullptr) != nullptr, "g12: find_if lambda object");
			(void)found;
			check(Ctree_generic::equal(r, clone.root(0), nullptr, tree_match_values) &&
				Ctree_generic::compare(r, clone.root(0), cmp) && cmp == 0,
				"g12: object payload equal/compare");
			check(Ctree_generic::hash_node(r, nullptr) == Ctree_generic::hash_node(clone.root(0), nullptr) &&
				Ctree_generic::canonical_hash(r, h1) && Ctree_generic::canonical_hash(clone.root(0), h2) &&
				h1 == h2, "g12: object payload hash/canonical");
			check(Ctree_generic::map_values(r, g12_map_identity, nullptr, mapped) &&
				mapped.size() == t.size() && mapped.root(0)->child(0)->payload.is_owned() &&
				mapped.root(0)->child(0)->payload.object() == a,
				"g12: map_values shares object identity");
			check(Ctree_generic::filter_clone(r, [](void *ctx, const tree_node *n) -> bool {
				(void)ctx;
				return n->payload.kind() == TreePayloadKind::object || n->label == "root";
			}, nullptr, out) > 0 && out.root(0)->payload == tree_payload::make_int(1) &&
				out.root(0)->child(0)->payload.object() == a &&
				out.root(0)->child(1)->payload.object() == d,
				"g12: filter_clone shares object identity");
			check(Ctree_generic::prune_clone(r, [](void *ctx, const tree_node *n) -> bool {
				(void)ctx;
				return n->payload.kind() == TreePayloadKind::object;
			}, nullptr, pr) == 5 && pr.root_count() == 2 &&
				pr.root(0)->payload.object() == a && pr.root(1)->payload.object() == d &&
				pr.root(0)->sub_node_count() == 2 && pr.root(1)->sub_node_count() == 1,
				"g12: prune_clone object payloads");
			check(Ctree_generic::zip_values(r, clone.root(0), g12_zip_pick_a, nullptr, zi) &&
				zi.size() == t.size() && zi.root(0)->child(0)->payload.object() == a,
				"g12: zip_values object payloads");
			check(Ctree_generic::walk_objects(mapped.root(0), tree_preorder, v) ==
				tree_visit_continue && v.object_calls == 5, "g12: mapped walk_objects");
			check(v.recs[0].object == a && v.recs[0].owned && v.recs[2].object == &c &&
				!v.recs[2].owned, "g12: mapped ownership values");
			clone.clear();
			mapped.clear();
			out.clear();
			pr.clear();
			zi.clear();
			check(base_alive + 4 == G12Object::alive, "g12: derived trees keep objects alive");
		}
		// direct node payload lifecycle: set/replace/clear + Ctree copy sharing
		{
			Ctree nt;
			tree_node *nr = nt.new_root(tree_payload::make_int(0), "nr");
			Ctree nt_copy;
			G12Object *x = new G12Object(20);

			nr->set_payload(tree_payload::make_owned_object(x));
			check(nr->has_payload() && nr->payload.is_owned() && nr->payload.object() == x &&
				G12Object::alive == base_alive + 5, "g12: node owned payload");
			nt_copy = nt;
			check(nt_copy.root(0)->payload.object() == x && nt_copy.root(0)->payload.is_owned(),
				"g12: Ctree copy shares object");
			nt.clear();
			check(nt_copy.root(0)->payload.object() == x &&
				G12Object::alive == base_alive + 5, "g12: copy keeps object alive");
			nt_copy.clear();
			check(G12Object::alive == base_alive + 4, "g12: copy clear releases object");
			// replace payload on a node releases last owner
			{
				Ctree rt;
				tree_node *rr = rt.new_root(tree_payload::make_object(nullptr), "rr");
				G12Object *y = new G12Object(21);

				rr->set_payload(tree_payload::make_owned_object(y));
				check(G12Object::alive == base_alive + 5, "g12: replace node payload alive");
				rr->set_payload(tree_payload::make_int(1));
				check(G12Object::alive == base_alive + 4, "g12: replace releases owned object");
				rr->set_payload(tree_payload::make_owned_object(new G12Object(22)));
				rr->clear_payload();
				check(G12Object::alive == base_alive + 4, "g12: clear_payload releases owned object");
			}
		}
		t.clear();
		check(G12Object::alive == base_alive + 1, "g12: clear deletes owned, borrowed stack stays");
		// borrowed object c is still alive (stack) and untouched
		check(c.tag == 3, "g12: borrowed object intact");
	}
	check(G12Object::alive == base_alive, "g12: tree objects final alive");

	// ---- ownership through DB / payload map / Ctree_map ----
	{
		Ctree_db db;
		Ctree_db db2;
		Ctree_payload_map pm;
		Ctree_payload_map pm2;
		G12Object *o1 = new G12Object(30);
		G12Object *o2;
		G12Object *o3;
		std::string err;
		std::string text;
		long long id;

		id = db.add_root(tree_payload::make_owned_object(o1), "root");
		check(id == 1 && db.size() == 1 && G12Object::alive == base_alive + 1, "g12: db owned payload");
		db2 = db;
		check(G12Object::alive == base_alive + 1 && db2.size() == 1, "g12: db copy shares object");
		db.clear();
		check(G12Object::alive == base_alive + 1 && db2.payload_of(1)->object() == o1,
			"g12: db copy holds ownership");
		check(!db2.serialize_v2(text) && text.empty(), "g12: db v2 rejects object payload");
		db2.clear();
		check(G12Object::alive == base_alive, "g12: db clear releases object");
		// payload map object keys/values
		o2 = new G12Object(31);
		o3 = new G12Object(32);
		check(pm.insert(tree_payload::make_owned_object(o2), tree_payload::make_owned_object(o3)) &&
			pm.size() == 1 && G12Object::alive == base_alive + 2, "g12: payload map owned key/value");
		pm2 = pm;
		check(G12Object::alive == base_alive + 2 && pm2.size() == 1, "g12: payload map copy shares");
		pm.clear();
		check(G12Object::alive == base_alive + 2 && pm2.validate(), "g12: payload map copy holds");
		pm2.clear();
		check(G12Object::alive == base_alive, "g12: payload map clear releases");
		// template Ctree_map with owned object payload values
		{
			Ctree_map<int, tree_payload> om;
			Ctree_map<int, tree_payload> om2;
			G12Object *o4 = new G12Object(33);

			check(om.insert(1, tree_payload::make_owned_object(o4)) && om.validate() &&
				G12Object::alive == base_alive + 1, "g12: Ctree_map owned payload");
			om2 = om;
			om.clear();
			check(G12Object::alive == base_alive + 1 &&
				om2.find(1) != nullptr && om2.find(1)->object() == o4, "g12: Ctree_map copy holds");
			om2.clear();
			check(G12Object::alive == base_alive, "g12: Ctree_map clear releases");
		}
	}
	check(G12Object::alive == base_alive, "g12: final alive count");
}


int main()
{
	test_orders_and_stats();
	test_skip_stop_invalid();
	test_cycles_shared_and_deep();
	test_enter_leave_and_visitor();
	test_predicates();
	test_weights_and_traits();
	test_compare_equal_hash();
	test_transform();
	test_filter_clone();
	test_equality_and_predicates();
	test_iso_and_hash();
	test_weighted_dp_and_paths();
	test_hld_lct_weight_projection();
	test_codec_v2();
	test_db_v2();
	test_generic_map();
	test_payload_map();
	test_map_iterators();
	test_payload_map_advanced();
	test_g11_transforms();
	test_g12_objects();

	std::printf("TREE_GENERIC pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
