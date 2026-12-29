#include "tree_generic.h"
#include "tree.h"

#include <deque>
#include <list>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_generic {

	// ------------------------------------------------------------------
	// Small helpers / result validation
	// ------------------------------------------------------------------

	namespace {

		bool valid_visit_result(int res)
		{
			return res == tree_visit_continue || res == tree_visit_skip || res == tree_visit_stop;
		}

		void depth_seen(tree_walk_stats &stats, int depth)
		{
			if (depth > stats.max_depth) stats.max_depth = depth;
		}

		struct Frame
		{
			tree_node *node;
			int depth;
			const tree_node *parent;
			size_t index;
			tree_sub_node::const_iterator it;
			size_t child_index;
			bool entered;
			int state;//0=new, 1=children, 2=leave (enter/leave); inorder: 0=left, 1=visit, 2=right/done
			Frame(tree_node *n, int d, const tree_node *p, size_t i)
				: node(n), depth(d), parent(p), index(i),
				it(n != nullptr ? n->sub_node.begin() : tree_sub_node::const_iterator()),
				child_index(0), entered(false), state(0)
			{
			}
		};

		struct LevelFrame
		{
			tree_node *node;
			int depth;
			const tree_node *parent;
			size_t index;
			LevelFrame(tree_node *n, int d, const tree_node *p, size_t i)
				: node(n), depth(d), parent(p), index(i) {}
		};

		// ---- preorder ----
		int walk_preorder(tree_node *root, tree_visit_fn visit, void *ctx,
			std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, 0));
			while (!stack.empty())
			{
				Frame &f = stack.back();

				if (!f.entered)
				{
					int res;

					if (seen.count(f.node) != 0)
					{
						++stats.repeated;
						stack.pop_back();
						continue;
					}
					seen.insert(f.node);
					f.entered = true;
					++stats.entered;
					depth_seen(stats, f.depth);
					res = visit(ctx, f.node, f.depth, f.parent, f.index);
					if (!valid_visit_result(res))
					{
						stats.invalid = true;
						return tree_walk_invalid;
					}
					++stats.visited;
					if (res == tree_visit_stop)
					{
						stats.stopped = true;
						return tree_visit_stop;
					}
					if (res == tree_visit_skip)
					{
						++stats.skipped;
						stack.pop_back();
						continue;
					}
				}
				{
					bool pushed = false;

					while (f.it != f.node->sub_node.end())
					{
						void *raw = *f.it;
						size_t idx = f.child_index;
						tree_node *child;
						int nd;
						tree_node *pn;

						++f.it;
						++f.child_index;
						if (raw == nullptr) continue;
						child = (tree_node *)raw;
						if (seen.count(child) != 0)
						{
							++stats.repeated;
							continue;
						}
						nd = f.depth + 1;
						pn = f.node;
						stack.push_back(Frame(child, nd, pn, idx));
						pushed = true;
						break;
					}
					if (!pushed) stack.pop_back();
				}
			}
			return tree_visit_continue;
		}

		// ---- postorder ----
		int walk_postorder(tree_node *root, tree_visit_fn visit, void *ctx,
			std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, 0));
			while (!stack.empty())
			{
				Frame &f = stack.back();

				if (!f.entered)
				{
					if (seen.count(f.node) != 0)
					{
						++stats.repeated;
						stack.pop_back();
						continue;
					}
					seen.insert(f.node);
					f.entered = true;
					++stats.entered;
					depth_seen(stats, f.depth);
				}
				{
					bool pushed = false;

					while (f.it != f.node->sub_node.end())
					{
						void *raw = *f.it;
						size_t idx = f.child_index;
						tree_node *child;
						int nd;
						tree_node *pn;

						++f.it;
						++f.child_index;
						if (raw == nullptr) continue;
						child = (tree_node *)raw;
						if (seen.count(child) != 0)
						{
							++stats.repeated;
							continue;
						}
						nd = f.depth + 1;
						pn = f.node;
						stack.push_back(Frame(child, nd, pn, idx));
						pushed = true;
						break;
					}
					if (!pushed)
					{
						int res = visit(ctx, f.node, f.depth, f.parent, f.index);

						if (!valid_visit_result(res))
						{
							stats.invalid = true;
							return tree_walk_invalid;
						}
						++stats.visited;
						if (res == tree_visit_stop)
						{
							stats.stopped = true;
							return tree_visit_stop;
						}
						//skip cannot undo already-visited children; treated as continue
						stack.pop_back();
					}
				}
			}
			return tree_visit_continue;
		}

		// ---- inorder (binary only) ----
		int walk_inorder(tree_node *root, tree_visit_fn visit, void *ctx,
			std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, 0));
			while (!stack.empty())
			{
				Frame &f = stack.back();

				if (f.state == 0)
				{
					tree_node *left;

					if (seen.count(f.node) != 0)
					{
						++stats.repeated;
						stack.pop_back();
						continue;
					}
					if (f.node->sub_node_count() > 2)
					{
						stats.invalid = true;
						return tree_walk_invalid;
					}
					seen.insert(f.node);
					f.entered = true;
					++stats.entered;
					depth_seen(stats, f.depth);
					f.state = 1;
					left = f.node->sub_node_count() > 0 ? f.node->child(0) : nullptr;
					if (left != nullptr)
					{
						if (seen.count(left) != 0)
						{
							++stats.repeated;
						}
						else
						{
							int nd = f.depth + 1;
							tree_node *pn = f.node;

							stack.push_back(Frame(left, nd, pn, 0));
							continue;
						}
					}
				}
				if (f.state == 1)
				{
					int res = visit(ctx, f.node, f.depth, f.parent, f.index);
					tree_node *right;

					if (!valid_visit_result(res))
					{
						stats.invalid = true;
						return tree_walk_invalid;
					}
					++stats.visited;
					if (res == tree_visit_stop)
					{
						stats.stopped = true;
						return tree_visit_stop;
					}
					f.state = 2;
					if (res == tree_visit_skip) ++stats.skipped;
					right = (res == tree_visit_skip || f.node->sub_node_count() <= 1) ?
						nullptr : f.node->child(1);
					if (right != nullptr)
					{
						if (seen.count(right) != 0)
						{
							++stats.repeated;
						}
						else
						{
							int nd = f.depth + 1;
							tree_node *pn = f.node;

							stack.push_back(Frame(right, nd, pn, 1));
							continue;
						}
					}
				}
				stack.pop_back();
			}
			return tree_visit_continue;
		}

		// ---- level order ----
		int walk_level(tree_node *root, tree_visit_fn visit, void *ctx,
			std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::deque<LevelFrame> queue;

			if (root == nullptr) return tree_visit_continue;
			queue.push_back(LevelFrame(root, 0, nullptr, 0));
			while (!queue.empty())
			{
				LevelFrame f = queue.front();
				int res;

				queue.pop_front();
				if (seen.count(f.node) != 0)
				{
					++stats.repeated;
					continue;
				}
				seen.insert(f.node);
				++stats.entered;
				depth_seen(stats, f.depth);
				res = visit(ctx, f.node, f.depth, f.parent, f.index);
				if (!valid_visit_result(res))
				{
					stats.invalid = true;
					return tree_walk_invalid;
				}
				++stats.visited;
				if (res == tree_visit_stop)
				{
					stats.stopped = true;
					return tree_visit_stop;
				}
				if (res == tree_visit_skip)
				{
					++stats.skipped;
					continue;
				}
				{
					size_t idx = 0;
					tree_sub_node::const_iterator it;

					for (it = f.node->sub_node.begin(); it != f.node->sub_node.end(); ++it, ++idx)
					{
						tree_node *child;

						if (*it == nullptr) continue;
						child = (tree_node *)*it;
						if (seen.count(child) != 0)
						{
							++stats.repeated;
							continue;
						}
						queue.push_back(LevelFrame(child, f.depth + 1, f.node, idx));
					}
				}
			}
			return tree_visit_continue;
		}

		int walk_one(tree_node *root, TreeOrder order, tree_visit_fn visit, void *ctx,
			std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			switch (order)
			{
				case tree_preorder: return walk_preorder(root, visit, ctx, seen, stats);
				case tree_inorder: return walk_inorder(root, visit, ctx, seen, stats);
				case tree_postorder: return walk_postorder(root, visit, ctx, seen, stats);
				case tree_level_order: return walk_level(root, visit, ctx, seen, stats);
				default:
					stats.invalid = true;
					return tree_walk_invalid;
			}
		}

		int walk_forest_impl(const std::vector<tree_node *> &roots, TreeOrder order,
			tree_visit_fn visit, void *ctx, tree_walk_stats *stats)
		{
			tree_walk_stats local;
			tree_walk_stats &st = (stats != nullptr) ? *stats : local;
			std::set<const tree_node *> seen;
			size_t i;

			st.reset();
			for (i = 0; i < roots.size(); ++i)
			{
				tree_node *root = roots[i];
				int res;

				if (root == nullptr) continue;
				if (seen.count(root) != 0)
				{
					++st.repeated;
					continue;
				}
				res = walk_one(root, order, visit, ctx, seen, st);
				if (res != tree_visit_continue) return res;
			}
			return tree_visit_continue;
		}

		// ---- enter/leave ----
		int walk_enter_leave_impl(tree_node *root, tree_enter_fn enter, tree_leave_fn leave,
			void *ctx, std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, 0));
			while (!stack.empty())
			{
				Frame &f = stack.back();

				if (f.state == 0)
				{
					int res;

					if (seen.count(f.node) != 0)
					{
						++stats.repeated;
						stack.pop_back();
						continue;
					}
					seen.insert(f.node);
					f.entered = true;
					++stats.entered;
					depth_seen(stats, f.depth);
					res = enter(ctx, f.node, f.depth, f.parent, f.index);
					if (!valid_visit_result(res))
					{
						stats.invalid = true;
						return tree_walk_invalid;
					}
					if (res == tree_visit_stop)
					{
						stats.stopped = true;
						return tree_visit_stop;
					}
					if (res == tree_visit_skip)
					{
						++stats.skipped;
						f.state = 2;
					}
					else
					{
						f.state = 1;
					}
				}
				if (f.state == 1)
				{
					bool pushed = false;

					while (f.it != f.node->sub_node.end())
					{
						void *raw = *f.it;
						size_t idx = f.child_index;
						tree_node *child;
						int nd;
						tree_node *pn;

						++f.it;
						++f.child_index;
						if (raw == nullptr) continue;
						child = (tree_node *)raw;
						if (seen.count(child) != 0)
						{
							++stats.repeated;
							continue;
						}
						nd = f.depth + 1;
						pn = f.node;
						stack.push_back(Frame(child, nd, pn, idx));
						pushed = true;
						break;
					}
					if (pushed) continue;
					f.state = 2;
				}
				if (f.state == 2)
				{
					int res = leave(ctx, f.node, f.depth, f.parent, f.index);

					if (!valid_visit_result(res))
					{
						stats.invalid = true;
						return tree_walk_invalid;
					}
					++stats.left;
					if (res == tree_visit_stop)
					{
						stats.stopped = true;
						return tree_visit_stop;
					}
					stack.pop_back();
				}
			}
			return tree_visit_continue;
		}

		// ---- visitor adapters ----
		int visitor_visit_cb(void *ctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			return ((Ctree_visitor *)ctx)->visit(node, depth, parent, index);
		}

		int visitor_enter_cb(void *ctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			return ((Ctree_visitor *)ctx)->enter(node, depth, parent, index);
		}

		int visitor_leave_cb(void *ctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			return ((Ctree_visitor *)ctx)->leave(node, depth, parent, index);
		}

		std::vector<tree_node *> roots_of(const std::list<tree_node *> &list)
		{
			std::vector<tree_node *> roots;

			for (std::list<tree_node *>::const_iterator it = list.begin(); it != list.end(); ++it)
			{
				if (*it != nullptr) roots.push_back(*it);
			}
			return roots;
		}

		struct FindCtx
		{
			tree_predicate_fn predicate;
			void *ctx;
			const tree_node *found;
			size_t count;
			bool flag;
			bool stop_on_true;
			bool stop_on_false;
		};

		int find_visit(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			FindCtx *fc = (FindCtx *)vctx;

			(void)depth;
			(void)parent;
			(void)index;
			if (fc->predicate(fc->ctx, node))
			{
				if (fc->found == nullptr) fc->found = node;
				++fc->count;
				if (fc->stop_on_true) return tree_visit_stop;
			}
			else if (fc->stop_on_false)
			{
				fc->flag = false;
				return tree_visit_stop;
			}
			return tree_visit_continue;
		}

		struct SumCtx
		{
			const tree_traits *traits;
			unsigned long long sum;
			long long min_value;
			long long max_value;
			bool have;
		};

		int sum_visit(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			SumCtx *sc = (SumCtx *)vctx;
			long long w = Ctree_generic::weight_of(node, sc->traits);

			(void)depth;
			(void)parent;
			(void)index;
			sc->sum += (unsigned long long)w;
			if (!sc->have)
			{
				sc->min_value = w;
				sc->max_value = w;
				sc->have = true;
			}
			else
			{
				if (w < sc->min_value) sc->min_value = w;
				if (w > sc->max_value) sc->max_value = w;
			}
			return tree_visit_continue;
		}

		struct TransformCtx
		{
			tree_transform_fn fn;
			void *ctx;
			size_t count;
			bool ok;
		};

		int transform_visit(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
		{
			TransformCtx *tc = (TransformCtx *)vctx;
			bool had_payload = !node->payload.is_none();
			tree_payload value = std::move(node->payload);

			(void)depth;
			(void)parent;
			(void)index;
			if (!had_payload) value = tree_payload::make_int(node->value);
			if (!tc->fn(tc->ctx, node, value))
			{
				//Contract: on false the callback leaves `value` unmodified; restore
				//the node's original payload (or keep legacy-only nodes payload-free).
				if (had_payload) node->set_payload(std::move(value));
				else node->clear_payload();
				tc->ok = false;
				return tree_visit_stop;
			}
			node->set_payload(std::move(value));
			++tc->count;
			return tree_visit_continue;
		}

		void copy_legacy_fields(tree_node *dst, const tree_node *src)
		{
			dst->value = src->value;
			dst->type = src->type;
			dst->property = src->property;
			dst->data = src->data;
		}

		struct FilterFrame
		{
			const tree_node *src;
			tree_node *dst;
			tree_sub_node::const_iterator it;
			size_t index;
			FilterFrame(const tree_node *s, tree_node *d)
				: src(s), dst(d), it(s->sub_node.begin()), index(0) {}
		};

		size_t filter_clone_root(const tree_node *root, tree_filter_fn keep, void *ctx,
			n_tree::Ctree &out, std::set<const tree_node *> &seen)
		{
			std::vector<FilterFrame> stack;
			size_t count = 1;
			tree_node *dst;

			if (root == nullptr || seen.count(root) != 0) return 0;
			if (!keep(ctx, root)) return 0;
			dst = out.new_root(root->payload, root->label);
			if (dst == nullptr) return 0;
			copy_legacy_fields(dst, root);
			seen.insert(root);
			stack.push_back(FilterFrame(root, dst));
			while (!stack.empty())
			{
				FilterFrame &f = stack.back();
				bool pushed = false;

				while (f.it != f.src->sub_node.end())
				{
					void *raw = *f.it;
					const tree_node *child;
					tree_node *dc;

					++f.it;
					++f.index;
					if (raw == nullptr) continue;
					child = (const tree_node *)raw;
					if (seen.count(child) != 0) continue;
					if (!keep(ctx, child)) continue;
					dc = out.new_child(f.dst, child->payload, child->label);
					if (dc == nullptr) continue;
					copy_legacy_fields(dc, child);
					seen.insert(child);
					++count;
					{
						const tree_node *s = child;
						tree_node *d = dc;

						stack.push_back(FilterFrame(s, d));
					}
					pushed = true;
					break;
				}
				if (!pushed) stack.pop_back();
			}
			return count;
		}

	} // namespace

	// ------------------------------------------------------------------
	// stats / traits / visitor
	// ------------------------------------------------------------------

	tree_walk_stats::tree_walk_stats()
	{
		this->reset();
	}

	void tree_walk_stats::reset()
	{
		this->visited = 0;
		this->entered = 0;
		this->left = 0;
		this->skipped = 0;
		this->repeated = 0;
		this->max_depth = -1;
		this->stopped = false;
		this->invalid = false;
	}

	tree_traits::tree_traits()
		: ctx(nullptr), compare_node(nullptr), equal_node(nullptr),
		hash_node(nullptr), weight_node(nullptr)
	{
	}

	Ctree_visitor::~Ctree_visitor()
	{
	}

	int Ctree_visitor::visit(tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		return tree_visit_continue;
	}

	int Ctree_visitor::enter(tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		return tree_visit_continue;
	}

	int Ctree_visitor::leave(tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		return tree_visit_continue;
	}

	// ------------------------------------------------------------------
	// Ctree_generic lifecycle / value helpers
	// ------------------------------------------------------------------

	Ctree_generic::Ctree_generic()
	{
		this->my_init();
	}

	Ctree_generic::~Ctree_generic()
	{
	}

	int Ctree_generic::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_generic";
		this->alias = "tree_generic";
		return 0;
	}

	tree_payload Ctree_generic::value_of(const tree_node *node)
	{
		if (node == nullptr) return tree_payload::make_none();
		if (!node->payload.is_none()) return node->payload;
		return tree_payload::make_int(node->value);
	}

	long long Ctree_generic::weight_of(const tree_node *node, const tree_traits *traits)
	{
		if (node == nullptr) return 0;
		if (traits != nullptr && traits->weight_node != nullptr)
		{
			return traits->weight_node(node, traits->ctx);
		}
		if (!node->payload.is_none() && node->payload.is_numeric()) return node->payload.as_int();
		return node->value;
	}

	int Ctree_generic::compare_nodes(const tree_node *a, const tree_node *b, const tree_traits *traits)
	{
		if (a == nullptr && b == nullptr) return 0;
		if (a == nullptr) return -1;
		if (b == nullptr) return 1;
		if (traits != nullptr && traits->compare_node != nullptr)
		{
			int c = traits->compare_node(a, b, traits->ctx);

			return (c < 0) ? -1 : ((c > 0) ? 1 : 0);
		}
		{
			tree_payload va = Ctree_generic::value_of(a);
			tree_payload vb = Ctree_generic::value_of(b);

			return va.compare(vb);
		}
	}

	bool Ctree_generic::equal_nodes(const tree_node *a, const tree_node *b, const tree_traits *traits)
	{
		if (a == nullptr && b == nullptr) return true;
		if (a == nullptr || b == nullptr) return false;
		if (traits != nullptr && traits->equal_node != nullptr)
		{
			return traits->equal_node(a, b, traits->ctx);
		}
		return Ctree_generic::compare_nodes(a, b, traits) == 0;
	}

	unsigned long long Ctree_generic::hash_node(const tree_node *a, const tree_traits *traits)
	{
		if (a == nullptr) return tree_payload::make_none().hash();
		if (traits != nullptr && traits->hash_node != nullptr)
		{
			return traits->hash_node(a, traits->ctx);
		}
		{
			tree_payload va = Ctree_generic::value_of(a);

			return va.hash();
		}
	}

	// ------------------------------------------------------------------
	// Traversal
	// ------------------------------------------------------------------

	int Ctree_generic::walk(tree_node *root, TreeOrder order, tree_visit_fn visit,
		void *ctx, tree_walk_stats *stats)
	{
		std::vector<tree_node *> roots;

		if (root != nullptr) roots.push_back(root);
		return walk_forest_impl(roots, order, visit, ctx, stats);
	}

	int Ctree_generic::walk(const n_tree::Ctree &tree, TreeOrder order, tree_visit_fn visit,
		void *ctx, tree_walk_stats *stats)
	{
		return walk_forest_impl(roots_of(tree.list), order, visit, ctx, stats);
	}

	int Ctree_generic::walk_forest(const std::vector<tree_node *> &roots, TreeOrder order,
		tree_visit_fn visit, void *ctx, tree_walk_stats *stats)
	{
		return walk_forest_impl(roots, order, visit, ctx, stats);
	}

	int Ctree_generic::walk_enter_leave(tree_node *root, tree_enter_fn enter, tree_leave_fn leave,
		void *ctx, tree_walk_stats *stats)
	{
		tree_walk_stats local;
		tree_walk_stats &st = (stats != nullptr) ? *stats : local;
		std::set<const tree_node *> seen;

		st.reset();
		if (root == nullptr) return tree_visit_continue;
		return walk_enter_leave_impl(root, enter, leave, ctx, seen, st);
	}

	int Ctree_generic::walk_enter_leave(const n_tree::Ctree &tree, tree_enter_fn enter,
		tree_leave_fn leave, void *ctx, tree_walk_stats *stats)
	{
		tree_walk_stats local;
		tree_walk_stats &st = (stats != nullptr) ? *stats : local;
		std::set<const tree_node *> seen;
		std::vector<tree_node *> roots = roots_of(tree.list);
		size_t i;

		st.reset();
		for (i = 0; i < roots.size(); ++i)
		{
			int res;

			if (roots[i] == nullptr) continue;
			if (seen.count(roots[i]) != 0)
			{
				++st.repeated;
				continue;
			}
			res = walk_enter_leave_impl(roots[i], enter, leave, ctx, seen, st);
			if (res != tree_visit_continue) return res;
		}
		return tree_visit_continue;
	}

	int Ctree_generic::walk(tree_node *root, TreeOrder order, Ctree_visitor &visitor,
		tree_walk_stats *stats)
	{
		return Ctree_generic::walk(root, order, visitor_visit_cb, &visitor, stats);
	}

	int Ctree_generic::walk(const n_tree::Ctree &tree, TreeOrder order, Ctree_visitor &visitor,
		tree_walk_stats *stats)
	{
		return Ctree_generic::walk(tree, order, visitor_visit_cb, &visitor, stats);
	}

	int Ctree_generic::walk_enter_leave(tree_node *root, Ctree_visitor &visitor,
		tree_walk_stats *stats)
	{
		return Ctree_generic::walk_enter_leave(root, visitor_enter_cb, visitor_leave_cb,
			&visitor, stats);
	}

	// ------------------------------------------------------------------
	// Predicates / searches
	// ------------------------------------------------------------------

	tree_node *Ctree_generic::find_if(const tree_node *root, tree_predicate_fn predicate, void *ctx)
	{
		FindCtx fc;
		FindCtx *pfc = &fc;

		if (root == nullptr || predicate == nullptr) return nullptr;
		fc.predicate = predicate;
		fc.ctx = ctx;
		fc.found = nullptr;
		fc.count = 0;
		fc.flag = false;
		fc.stop_on_true = false;
		fc.stop_on_false = false;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, find_visit, pfc, nullptr);
		return const_cast<tree_node *>(fc.found);
	}

	size_t Ctree_generic::count_if(const tree_node *root, tree_predicate_fn predicate, void *ctx)
	{
		FindCtx fc;

		if (root == nullptr || predicate == nullptr) return 0;
		fc.predicate = predicate;
		fc.ctx = ctx;
		fc.found = nullptr;
		fc.count = 0;
		fc.flag = false;
		fc.stop_on_true = false;
		fc.stop_on_false = false;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, find_visit, &fc, nullptr);
		return fc.count;
	}

	bool Ctree_generic::any(const tree_node *root, tree_predicate_fn predicate, void *ctx)
	{
		FindCtx fc;

		if (root == nullptr || predicate == nullptr) return false;
		fc.predicate = predicate;
		fc.ctx = ctx;
		fc.found = nullptr;
		fc.count = 0;
		fc.flag = false;
		fc.stop_on_true = true;
		fc.stop_on_false = false;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, find_visit, &fc, nullptr);
		return fc.found != nullptr;
	}

	bool Ctree_generic::all(const tree_node *root, tree_predicate_fn predicate, void *ctx)
	{
		FindCtx fc;

		if (root == nullptr || predicate == nullptr) return true;
		fc.predicate = predicate;
		fc.ctx = ctx;
		fc.found = nullptr;
		fc.count = 0;
		fc.flag = true;
		fc.stop_on_true = false;
		fc.stop_on_false = true;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, find_visit, &fc, nullptr);
		return fc.flag;
	}

	// ------------------------------------------------------------------
	// Numeric aggregates
	// ------------------------------------------------------------------

	bool Ctree_generic::sum_weights(const tree_node *root, long long &out, const tree_traits *traits)
	{
		SumCtx sc;

		sc.traits = traits;
		sc.sum = 0;
		sc.min_value = 0;
		sc.max_value = 0;
		sc.have = false;
		if (root != nullptr)
		{
			Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, sum_visit, &sc, nullptr);
		}
		out = (long long)sc.sum;
		return true;
	}

	bool Ctree_generic::min_weight(const tree_node *root, long long &out, const tree_traits *traits)
	{
		SumCtx sc;

		if (root == nullptr) return false;
		sc.traits = traits;
		sc.sum = 0;
		sc.min_value = 0;
		sc.max_value = 0;
		sc.have = false;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, sum_visit, &sc, nullptr);
		if (!sc.have) return false;
		out = sc.min_value;
		return true;
	}

	bool Ctree_generic::max_weight(const tree_node *root, long long &out, const tree_traits *traits)
	{
		SumCtx sc;

		if (root == nullptr) return false;
		sc.traits = traits;
		sc.sum = 0;
		sc.min_value = 0;
		sc.max_value = 0;
		sc.have = false;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, sum_visit, &sc, nullptr);
		if (!sc.have) return false;
		out = sc.max_value;
		return true;
	}

	// ------------------------------------------------------------------
	// Transform / filter
	// ------------------------------------------------------------------

	bool Ctree_generic::transform_payloads(tree_node *root, tree_transform_fn fn, void *ctx,
		size_t *count)
	{
		TransformCtx tc;

		if (count != nullptr) *count = 0;
		if (fn == nullptr) return false;
		tc.fn = fn;
		tc.ctx = ctx;
		tc.count = 0;
		tc.ok = true;
		Ctree_generic::walk(root, tree_preorder, transform_visit, &tc, nullptr);
		if (count != nullptr) *count = tc.count;
		return tc.ok;
	}

	bool Ctree_generic::transform_payloads(n_tree::Ctree &tree, tree_transform_fn fn, void *ctx,
		size_t *count)
	{
		TransformCtx tc;

		if (count != nullptr) *count = 0;
		if (fn == nullptr) return false;
		tc.fn = fn;
		tc.ctx = ctx;
		tc.count = 0;
		tc.ok = true;
		Ctree_generic::walk(tree, tree_preorder, transform_visit, &tc, nullptr);
		if (count != nullptr) *count = tc.count;
		return tc.ok;
	}

	size_t Ctree_generic::filter_clone(const tree_node *root, tree_filter_fn keep, void *ctx,
		n_tree::Ctree &out)
	{
		std::set<const tree_node *> seen;

		out.clear();
		if (keep == nullptr || root == nullptr) return 0;
		return filter_clone_root(root, keep, ctx, out, seen);
	}

	size_t Ctree_generic::filter_clone(const n_tree::Ctree &tree, tree_filter_fn keep, void *ctx,
		n_tree::Ctree &out)
	{
		std::vector<tree_node *> roots = roots_of(tree.list);
		std::set<const tree_node *> seen;
		size_t total = 0;
		size_t i;

		out.clear();
		if (keep == nullptr) return 0;
		for (i = 0; i < roots.size(); ++i)
		{
			if (roots[i] == nullptr) continue;
			if (seen.count(roots[i]) != 0) continue;
			total += filter_clone_root(roots[i], keep, ctx, out, seen);
		}
		return total;
	}

} // namespace n_tree_generic
