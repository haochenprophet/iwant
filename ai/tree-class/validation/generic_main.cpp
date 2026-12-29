// Generic tree algorithm validation (round G3+): traversal/visitors, predicates,
// weights, transform and filtered cloning over arbitrary payloads.
#include "tree.h"
#include "tree_generic.h"

#include <climits>
#include <cmath>
#include <cstdio>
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

static const tree_payload_ops point_ops = {
	"gpoint", point_cmp, point_eq, point_hash, nullptr, nullptr, point_clone, point_destroy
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

	std::printf("TREE_GENERIC pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
