#include "tree_generic.h"
#include "tree.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <list>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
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

		bool validate_shape(const tree_node *root, bool binary_limit);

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
			std::set<const tree_node *> &seen, tree_walk_stats &stats, size_t root_index)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, root_index));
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
			std::set<const tree_node *> &seen, tree_walk_stats &stats, size_t root_index)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, root_index));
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
			std::set<const tree_node *> &seen, tree_walk_stats &stats, size_t root_index)
		{
			std::vector<Frame> stack;

			if (root == nullptr) return tree_visit_continue;
			stack.push_back(Frame(root, 0, nullptr, root_index));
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
			std::set<const tree_node *> &seen, tree_walk_stats &stats, size_t root_index)
		{
			std::deque<LevelFrame> queue;

			if (root == nullptr) return tree_visit_continue;
			queue.push_back(LevelFrame(root, 0, nullptr, root_index));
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
			std::set<const tree_node *> &seen, tree_walk_stats &stats, size_t root_index)
		{
			switch (order)
			{
				case tree_preorder: return walk_preorder(root, visit, ctx, seen, stats, root_index);
				case tree_inorder: return walk_inorder(root, visit, ctx, seen, stats, root_index);
				case tree_postorder: return walk_postorder(root, visit, ctx, seen, stats, root_index);
				case tree_level_order: return walk_level(root, visit, ctx, seen, stats, root_index);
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
			if (visit == nullptr ||
				(order != tree_preorder && order != tree_inorder &&
				 order != tree_postorder && order != tree_level_order))
			{
				st.invalid = true;
				return tree_walk_invalid;
			}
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
				res = walk_one(root, order, visit, ctx, seen, st, i);
				if (res != tree_visit_continue) return res;
			}
			return tree_visit_continue;
		}

		// ---- enter/leave ----
		int walk_enter_leave_impl(tree_node *root, tree_enter_fn enter, tree_leave_fn leave,
			void *ctx, std::set<const tree_node *> &seen, tree_walk_stats &stats)
		{
			std::vector<Frame> stack;

			if (enter == nullptr || leave == nullptr)
			{
				stats.invalid = true;
				return tree_walk_invalid;
			}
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

	int Ctree_visitor::visit_object(tree_node *node, Object *object, bool owned, int depth,
		const tree_node *parent, size_t index)
	{
		(void)node;
		(void)object;
		(void)owned;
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
		if (enter == nullptr || leave == nullptr)
		{
			st.invalid = true;
			return tree_walk_invalid;
		}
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
		if (enter == nullptr || leave == nullptr)
		{
			st.invalid = true;
			return tree_walk_invalid;
		}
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
			if (!validate_shape(root, false)) return false;
			Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, sum_visit, &sc, nullptr);
		}
		out = (long long)sc.sum;
		return true;
	}

	bool Ctree_generic::min_weight(const tree_node *root, long long &out, const tree_traits *traits)
	{
		SumCtx sc;

		if (root == nullptr) return false;
		if (!validate_shape(root, false)) return false;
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
		if (!validate_shape(root, false)) return false;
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


	// ------------------------------------------------------------------
	// G4: equality / predicates / isomorphism / hashing
	// ------------------------------------------------------------------

	namespace {

		unsigned long long hash_tagged(unsigned long long seed, const char *tag)
		{
			return tree_payload::hash_combine(seed, tree_payload::hash_bytes(tag, std::strlen(tag)));
		}

		bool validate_shape(const tree_node *root, bool binary_limit)
		{
			std::vector<const tree_node *> stack;
			std::unordered_set<const tree_node *> seen;

			if (root == nullptr) return true;
			stack.push_back(root);
			while (!stack.empty())
			{
				const tree_node *n = stack.back();

				stack.pop_back();
				if (seen.count(n) != 0) return false;
				seen.insert(n);
				{
					size_t count = 0;
					tree_sub_node::const_iterator it;

					for (it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
					{
						const tree_node *c;

						if (*it == nullptr) return false;
						c = (const tree_node *)*it;
						++count;
						if (binary_limit && count > 2) return false;
						stack.push_back(c);
					}
				}
			}
			return true;
		}

		struct GenericGraph
		{
			std::vector<const tree_node *> nodes;
			std::vector<std::vector<size_t> > children;//original child order
			std::vector<std::vector<size_t> > adj;//undirected adjacency
		};

		bool build_generic_graph(const tree_node *root, GenericGraph &g)
		{
			std::unordered_set<const tree_node *> seen;
			size_t i;

			if (root == nullptr) return false;
			g.nodes.clear();
			g.children.clear();
			g.adj.clear();
			g.nodes.push_back(root);
			seen.insert(root);
			g.children.push_back(std::vector<size_t>());
			g.adj.push_back(std::vector<size_t>());
			for (i = 0; i < g.nodes.size(); ++i)
			{
				const tree_node *n = g.nodes[i];
				tree_sub_node::const_iterator it;

				for (it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
				{
					const tree_node *c;
					size_t ci;

					if (*it == nullptr) return false;
					c = (const tree_node *)*it;
					if (seen.count(c) != 0) return false;
					seen.insert(c);
					ci = g.nodes.size();
					g.nodes.push_back(c);
					g.children.push_back(std::vector<size_t>());
					g.adj.push_back(std::vector<size_t>());
					g.children[i].push_back(ci);
					g.adj[i].push_back(ci);
					g.adj[ci].push_back(i);
				}
			}
			return true;
		}

		std::vector<size_t> graph_centers(const GenericGraph &g)
		{
			size_t n = g.nodes.size();
			std::vector<size_t> centers;
			std::vector<int> degree;
			std::vector<char> removed;
			std::deque<size_t> queue;
			size_t remaining;
			size_t i;

			if (n == 0) return centers;
			if (n <= 2)
			{
				for (i = 0; i < n; ++i) centers.push_back(i);
				return centers;
			}
			degree.resize(n);
			removed.assign(n, 0);
			for (i = 0; i < n; ++i)
			{
				degree[i] = (int)g.adj[i].size();
				if (degree[i] <= 1) queue.push_back(i);
			}
			remaining = n;
			while (remaining > 2)
			{
				size_t layer = queue.size();

				remaining -= layer;
				while (layer > 0)
				{
					size_t leaf = queue.front();
					size_t k;

					queue.pop_front();
					--layer;
					removed[leaf] = 1;
					for (k = 0; k < g.adj[leaf].size(); ++k)
					{
						size_t nb = g.adj[leaf][k];

						if (removed[nb]) continue;
						--degree[nb];
						if (degree[nb] == 1) queue.push_back(nb);
					}
				}
			}
			for (i = 0; i < n; ++i)
			{
				if (!removed[i]) centers.push_back(i);
			}
			return centers;
		}

		struct IsoKey
		{
			size_t value_class;
			std::string label;
			int type;
			int property;
			std::vector<size_t> child_ids;
			IsoKey() : value_class(0), type(0), property(0) {}
			bool operator < (const IsoKey &o) const
			{
				if (this->value_class != o.value_class) return this->value_class < o.value_class;
				if (this->label != o.label) return this->label < o.label;
				if (this->type != o.type) return this->type < o.type;
				if (this->property != o.property) return this->property < o.property;
				return this->child_ids < o.child_ids;
			}
		};

		struct IsoContext
		{
			const tree_traits *traits;
			unsigned flags;
			std::map<const tree_node *, size_t> value_class;
			std::map<IsoKey, size_t> intern;
			size_t next_id;
			IsoContext() : traits(nullptr), flags(0), next_id(1) {}
		};

		void assign_value_classes(const GenericGraph &ga, const GenericGraph &gb,
			IsoContext &ctx)
		{
			std::vector<const tree_node *> all;
			size_t i;
			size_t cls = 0;

			all.reserve(ga.nodes.size() + gb.nodes.size());
			all.insert(all.end(), ga.nodes.begin(), ga.nodes.end());
			all.insert(all.end(), gb.nodes.begin(), gb.nodes.end());
			if ((ctx.flags & tree_match_values) == 0 || all.empty())
			{
				for (i = 0; i < all.size(); ++i) ctx.value_class[all[i]] = 0;
				return;
			}
			{
				const tree_traits *traits = ctx.traits;

				std::sort(all.begin(), all.end(), [traits](const tree_node *x, const tree_node *y)
				{
					return Ctree_generic::compare_nodes(x, y, traits) < 0;
				});
			}
			for (i = 0; i < all.size(); ++i)
			{
				if (i != 0 && Ctree_generic::compare_nodes(all[i - 1], all[i], ctx.traits) != 0) ++cls;
				ctx.value_class[all[i]] = cls;
			}
		}

		IsoKey make_iso_key(const GenericGraph &g, size_t idx, const std::vector<size_t> &child_ids,
			const IsoContext &ctx)
		{
			const tree_node *n = g.nodes[idx];
			IsoKey key;

			key.value_class = 0;
			if (ctx.flags & tree_match_values)
			{
				std::map<const tree_node *, size_t>::const_iterator it = ctx.value_class.find(n);

				if (it != ctx.value_class.end()) key.value_class = it->second;
			}
			if (ctx.flags & tree_match_labels) key.label = n->label;
			if (ctx.flags & tree_match_type_property)
			{
				key.type = n->type;
				key.property = n->property;
			}
			key.child_ids = child_ids;
			return key;
		}

		size_t intern_iso_key(const IsoKey &key, IsoContext &ctx)
		{
			std::map<IsoKey, size_t>::iterator it = ctx.intern.find(key);

			if (it != ctx.intern.end()) return it->second;
			{
				size_t id = ctx.next_id++;

				ctx.intern[key] = id;
				return id;
			}
		}

		bool compute_rooted_ids(const GenericGraph &g, size_t start, IsoContext &ctx,
			size_t &root_id)
		{
			size_t n = g.nodes.size();
			std::vector<size_t> parent(n, (size_t)-1);
			std::vector<size_t> order;
			std::vector<size_t> ids(n, 0);
			std::vector<size_t> stack;
			size_t i;

			parent[start] = start;
			stack.push_back(start);
			while (!stack.empty())
			{
				size_t u = stack.back();
				size_t k;

				stack.pop_back();
				order.push_back(u);
				for (k = 0; k < g.adj[u].size(); ++k)
				{
					size_t v = g.adj[u][k];

					if (v == parent[u]) continue;
					if (parent[v] != (size_t)-1) return false;
					parent[v] = u;
					stack.push_back(v);
				}
			}
			if (order.size() != n) return false;
			for (i = n; i > 0; --i)
			{
				size_t u = order[i - 1];
				std::vector<size_t> child_ids;
				size_t k;

				for (k = 0; k < g.adj[u].size(); ++k)
				{
					size_t v = g.adj[u][k];

					if (v == parent[u]) continue;
					child_ids.push_back(ids[v]);
				}
				std::sort(child_ids.begin(), child_ids.end());
				{
					IsoKey key = make_iso_key(g, u, child_ids, ctx);

					ids[u] = intern_iso_key(key, ctx);
				}
			}
			root_id = ids[start];
			return true;
		}

		unsigned long long fold_node_hash(unsigned long long seed, const GenericGraph &g,
			size_t idx, unsigned flags, const tree_traits *traits)
		{
			const tree_node *n = g.nodes[idx];

			seed = hash_tagged(seed, "gnode");
			if (flags & tree_match_values)
			{
				seed = tree_payload::hash_combine(seed, Ctree_generic::hash_node(n, traits));
			}
			if (flags & tree_match_labels)
			{
				seed = tree_payload::hash_combine(seed, (unsigned long long)n->label.size());
				seed = tree_payload::hash_combine(seed,
					tree_payload::hash_bytes(n->label.data(), n->label.size()));
			}
			if (flags & tree_match_type_property)
			{
				seed = tree_payload::hash_combine(seed, (unsigned long long)(unsigned int)n->type);
				seed = tree_payload::hash_combine(seed, (unsigned long long)(unsigned int)n->property);
			}
			return seed;
		}

		bool rooted_hash_compute(const GenericGraph &g, size_t start, const tree_traits *traits,
			unsigned flags, unsigned long long &out)
		{
			size_t n = g.nodes.size();
			std::vector<size_t> parent(n, (size_t)-1);
			std::vector<size_t> order;
			std::vector<unsigned long long> hashes(n, 0);
			std::vector<size_t> stack;
			size_t i;

			parent[start] = start;
			stack.push_back(start);
			while (!stack.empty())
			{
				size_t u = stack.back();
				size_t k;

				stack.pop_back();
				order.push_back(u);
				for (k = 0; k < g.adj[u].size(); ++k)
				{
					size_t v = g.adj[u][k];

					if (v == parent[u]) continue;
					if (parent[v] != (size_t)-1) return false;
					parent[v] = u;
					stack.push_back(v);
				}
			}
			if (order.size() != n) return false;
			for (i = n; i > 0; --i)
			{
				size_t u = order[i - 1];
				unsigned long long h = fold_node_hash(0, g, u, flags, traits);
				std::vector<unsigned long long> child_hashes;
				size_t k;

				for (k = 0; k < g.adj[u].size(); ++k)
				{
					size_t v = g.adj[u][k];

					if (v == parent[u]) continue;
					child_hashes.push_back(hashes[v]);
				}
				std::sort(child_hashes.begin(), child_hashes.end());
				h = hash_tagged(h, "gchildren");
				h = tree_payload::hash_combine(h, (unsigned long long)child_hashes.size());
				for (k = 0; k < child_hashes.size(); ++k)
				{
					h = tree_payload::hash_combine(h, child_hashes[k]);
				}
				hashes[u] = h;
			}
			out = hashes[start];
			return true;
		}

		struct FindValueCtx
		{
			const tree_payload *target;
			tree_node *found;
			FindValueCtx() : target(nullptr), found(nullptr) {}
		};

		int find_value_visit(void *vctx, tree_node *node, int depth, const tree_node *parent,
			size_t index)
		{
			FindValueCtx *fc = (FindValueCtx *)vctx;

			(void)depth;
			(void)parent;
			(void)index;
			if (Ctree_generic::value_of(node).compare(*fc->target) == 0)
			{
				fc->found = node;
				return tree_visit_stop;
			}
			return tree_visit_continue;
		}

	} // namespace

	bool Ctree_generic::is_binary_tree(const tree_node *root)
	{
		return validate_shape(root, true);
	}

	tree_node *Ctree_generic::find_value(const tree_node *root, const tree_payload &target)
	{
		FindValueCtx fc;

		if (root == nullptr) return nullptr;
		fc.target = &target;
		Ctree_generic::walk(const_cast<tree_node *>(root), tree_preorder, find_value_visit,
			&fc, nullptr);
		return fc.found;
	}

	bool Ctree_generic::equal(const tree_node *a, const tree_node *b, const tree_traits *traits,
		unsigned flags)
	{
		std::vector<std::pair<const tree_node *, const tree_node *> > stack;

		if (a == nullptr && b == nullptr) return true;
		if (a == nullptr || b == nullptr) return false;
		if (!validate_shape(a, false) || !validate_shape(b, false)) return false;
		stack.push_back(std::make_pair(a, b));
		while (!stack.empty())
		{
			const tree_node *x = stack.back().first;
			const tree_node *y = stack.back().second;
			size_t i;
			size_t n;

			stack.pop_back();
			if (flags & tree_match_values)
			{
				if (!Ctree_generic::equal_nodes(x, y, traits)) return false;
			}
			if ((flags & tree_match_labels) && x->label != y->label) return false;
			if ((flags & tree_match_type_property) &&
				(x->type != y->type || x->property != y->property)) return false;
			if (x->sub_node_count() != y->sub_node_count()) return false;
			n = x->sub_node_count();
			for (i = 0; i < n; ++i)
			{
				stack.push_back(std::make_pair(x->child(i), y->child(i)));
			}
		}
		return true;
	}

	bool Ctree_generic::is_bst(const tree_node *root, const tree_traits *traits)
	{
		std::vector<const tree_node *> stack;
		const tree_node *cur = root;
		const tree_node *prev = nullptr;
		bool have_prev = false;

		if (root == nullptr) return true;
		if (!Ctree_generic::is_binary_tree(root)) return false;
		while (cur != nullptr || !stack.empty())
		{
			while (cur != nullptr)
			{
				stack.push_back(cur);
				cur = cur->sub_node_count() > 0 ? cur->child(0) : nullptr;
			}
			cur = stack.back();
			stack.pop_back();
			if (have_prev && Ctree_generic::compare_nodes(prev, cur, traits) >= 0) return false;
			prev = cur;
			have_prev = true;
			cur = cur->sub_node_count() > 1 ? cur->child(1) : nullptr;
		}
		return true;
	}

	bool Ctree_generic::is_symmetric(const tree_node *root, const tree_traits *traits)
	{
		std::vector<std::pair<const tree_node *, const tree_node *> > stack;

		if (root == nullptr) return true;
		if (!Ctree_generic::is_binary_tree(root)) return false;
		stack.push_back(std::make_pair(
			root->sub_node_count() > 0 ? root->child(0) : nullptr,
			root->sub_node_count() > 1 ? root->child(1) : nullptr));
		while (!stack.empty())
		{
			const tree_node *a = stack.back().first;
			const tree_node *b = stack.back().second;

			stack.pop_back();
			if (a == nullptr && b == nullptr) continue;
			if (a == nullptr || b == nullptr) return false;
			if (!Ctree_generic::equal_nodes(a, b, traits)) return false;
			if (a->sub_node_count() != b->sub_node_count()) return false;
			stack.push_back(std::make_pair(
				a->sub_node_count() > 0 ? a->child(0) : nullptr,
				b->sub_node_count() > 1 ? b->child(1) : nullptr));
			stack.push_back(std::make_pair(
				a->sub_node_count() > 1 ? a->child(1) : nullptr,
				b->sub_node_count() > 0 ? b->child(0) : nullptr));
		}
		return true;
	}

	bool Ctree_generic::content_hash(const tree_node *root, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph g;
		std::vector<unsigned long long> hashes;
		size_t i;

		if (root == nullptr) return false;
		if (!build_generic_graph(root, g)) return false;
		hashes.resize(g.nodes.size());
		for (i = g.nodes.size(); i > 0; --i)
		{
			size_t u = i - 1;
			unsigned long long h = fold_node_hash(0, g, u, flags, traits);
			size_t k;

			h = hash_tagged(h, "gordered");
			h = tree_payload::hash_combine(h, (unsigned long long)g.children[u].size());
			for (k = 0; k < g.children[u].size(); ++k)
			{
				h = tree_payload::hash_combine(h, hashes[g.children[u][k]]);
			}
			hashes[u] = h;
		}
		out = hashes[0];
		return true;
	}

	bool Ctree_generic::content_hash(const n_tree::Ctree &tree, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		unsigned long long h = hash_tagged(0, "gforest");
		size_t count = 0;
		tree_list::const_iterator it;

		for (it = tree.list.begin(); it != tree.list.end(); ++it)
		{
			unsigned long long rh = 0;

			if (*it == nullptr) continue;
			if (!Ctree_generic::content_hash(*it, rh, traits, flags)) return false;
			h = tree_payload::hash_combine(h, rh);
			++count;
		}
		h = tree_payload::hash_combine(h, (unsigned long long)count);
		out = h;
		return true;
	}

	bool Ctree_generic::rooted_iso_hash(const tree_node *root, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph g;

		if (root == nullptr) return false;
		if (!build_generic_graph(root, g)) return false;
		if (!rooted_hash_compute(g, 0, traits, flags, out)) return false;
		return true;
	}

	bool Ctree_generic::iso_hash(const tree_node *root, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph g;
		std::vector<size_t> centers;
		std::vector<unsigned long long> hashes;
		unsigned long long h;
		size_t i;

		if (root == nullptr) return false;
		if (!build_generic_graph(root, g)) return false;
		centers = graph_centers(g);
		if (centers.empty()) return false;
		for (i = 0; i < centers.size(); ++i)
		{
			unsigned long long ch = 0;

			if (!rooted_hash_compute(g, centers[i], traits, flags, ch)) return false;
			hashes.push_back(ch);
		}
		std::sort(hashes.begin(), hashes.end());
		h = hash_tagged(0, "gcenters");
		h = tree_payload::hash_combine(h, (unsigned long long)hashes.size());
		for (i = 0; i < hashes.size(); ++i) h = tree_payload::hash_combine(h, hashes[i]);
		out = h;
		return true;
	}

	bool Ctree_generic::rooted_isomorphic(const tree_node *a, const tree_node *b,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph ga;
		GenericGraph gb;
		IsoContext ctx;
		size_t ida = 0;
		size_t idb = 0;

		if (a == nullptr || b == nullptr) return false;
		if (!build_generic_graph(a, ga) || !build_generic_graph(b, gb)) return false;
		if (ga.nodes.size() != gb.nodes.size()) return false;
		ctx.traits = traits;
		ctx.flags = flags;
		assign_value_classes(ga, gb, ctx);
		if (!compute_rooted_ids(ga, 0, ctx, ida)) return false;
		if (!compute_rooted_ids(gb, 0, ctx, idb)) return false;
		return ida == idb;
	}

	bool Ctree_generic::isomorphic(const tree_node *a, const tree_node *b,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph ga;
		GenericGraph gb;
		IsoContext ctx;
		std::vector<size_t> ca;
		std::vector<size_t> cb;

		if (a == nullptr || b == nullptr) return false;
		if (!build_generic_graph(a, ga) || !build_generic_graph(b, gb)) return false;
		if (ga.nodes.size() != gb.nodes.size()) return false;
		ctx.traits = traits;
		ctx.flags = flags;
		assign_value_classes(ga, gb, ctx);
		ca = graph_centers(ga);
		cb = graph_centers(gb);
		if (ca.size() != cb.size() || ca.empty()) return false;
		if (ca.size() == 1)
		{
			size_t ia = 0;
			size_t ib = 0;

			if (!compute_rooted_ids(ga, ca[0], ctx, ia)) return false;
			if (!compute_rooted_ids(gb, cb[0], ctx, ib)) return false;
			return ia == ib;
		}
		{
			size_t a0 = 0;
			size_t a1 = 0;
			size_t b0 = 0;
			size_t b1 = 0;

			if (!compute_rooted_ids(ga, ca[0], ctx, a0)) return false;
			if (!compute_rooted_ids(ga, ca[1], ctx, a1)) return false;
			if (!compute_rooted_ids(gb, cb[0], ctx, b0)) return false;
			if (!compute_rooted_ids(gb, cb[1], ctx, b1)) return false;
			return (a0 == b0 && a1 == b1) || (a0 == b1 && a1 == b0);
		}
	}


	// ------------------------------------------------------------------
	// G5: weighted DP, path folds and aggregates
	// ------------------------------------------------------------------

	namespace {

		long long wrap_add_ll(long long a, long long b)
		{
			return (long long)((unsigned long long)a + (unsigned long long)b);
		}

	} // namespace

	bool Ctree_generic::path_nodes(const tree_node *root, const tree_node *a, const tree_node *b,
		std::vector<const tree_node *> &out)
	{
		std::map<const tree_node *, const tree_node *> parent;
		std::vector<const tree_node *> stack;
		std::vector<const tree_node *> up_a;
		std::vector<const tree_node *> up_b;
		std::set<const tree_node *> on_a;
		const tree_node *cur;
		const tree_node *lca = nullptr;
		size_t i;

		out.clear();
		if (root == nullptr || a == nullptr || b == nullptr) return false;
		if (!validate_shape(root, false)) return false;
		parent[root] = nullptr;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			for (tree_sub_node::const_iterator it = n->sub_node.begin(); it != n->sub_node.end(); ++it)
			{
				const tree_node *c = (const tree_node *)*it;

				parent[c] = n;
				stack.push_back(c);
			}
		}
		if (parent.count(a) == 0 || parent.count(b) == 0) return false;
		cur = a;
		while (cur != nullptr)
		{
			up_a.push_back(cur);
			on_a.insert(cur);
			cur = (parent[cur] == nullptr) ? nullptr : parent[cur];
		}
		cur = b;
		while (cur != nullptr)
		{
			up_b.push_back(cur);
			cur = (parent[cur] == nullptr) ? nullptr : parent[cur];
		}
		for (i = 0; i < up_b.size(); ++i)
		{
			if (on_a.count(up_b[i]) != 0)
			{
				lca = up_b[i];
				break;
			}
		}
		if (lca == nullptr) return false;
		for (i = 0; i < up_a.size(); ++i)
		{
			out.push_back(up_a[i]);
			if (up_a[i] == lca) break;
		}
		{
			std::vector<const tree_node *> tail;

			for (i = 0; i < up_b.size(); ++i)
			{
				if (up_b[i] == lca) break;
				tail.push_back(up_b[i]);
			}
			for (i = tail.size(); i > 0; --i) out.push_back(tail[i - 1]);
		}
		return true;
	}

	bool Ctree_generic::fold_path(const tree_node *root, const tree_node *a, const tree_node *b,
		tree_path_fn fn, void *ctx, size_t *count)
	{
		std::vector<const tree_node *> nodes;
		size_t i;
		size_t processed = 0;

		if (count != nullptr) *count = 0;
		if (fn == nullptr) return false;
		if (!Ctree_generic::path_nodes(root, a, b, nodes)) return false;
		for (i = 0; i < nodes.size(); ++i)
		{
			int res = fn(ctx, nodes[i], i);

			if (res != tree_visit_continue && res != tree_visit_skip && res != tree_visit_stop)
			{
				if (count != nullptr) *count = processed;
				return false;
			}
			++processed;
			if (res == tree_visit_stop) break;
		}
		if (count != nullptr) *count = processed;
		return true;
	}

	bool Ctree_generic::path_sum(const tree_node *root, const tree_node *a, const tree_node *b,
		long long &out, const tree_traits *traits)
	{
		std::vector<const tree_node *> nodes;
		unsigned long long sum = 0;
		size_t i;

		if (!Ctree_generic::path_nodes(root, a, b, nodes)) return false;
		for (i = 0; i < nodes.size(); ++i)
		{
			sum += (unsigned long long)Ctree_generic::weight_of(nodes[i], traits);
		}
		out = (long long)sum;
		return true;
	}

	bool Ctree_generic::path_min(const tree_node *root, const tree_node *a, const tree_node *b,
		long long &out, const tree_traits *traits)
	{
		std::vector<const tree_node *> nodes;
		long long best = 0;
		size_t i;

		if (!Ctree_generic::path_nodes(root, a, b, nodes) || nodes.empty()) return false;
		best = Ctree_generic::weight_of(nodes[0], traits);
		for (i = 1; i < nodes.size(); ++i)
		{
			long long w = Ctree_generic::weight_of(nodes[i], traits);

			if (w < best) best = w;
		}
		out = best;
		return true;
	}

	bool Ctree_generic::path_max(const tree_node *root, const tree_node *a, const tree_node *b,
		long long &out, const tree_traits *traits)
	{
		std::vector<const tree_node *> nodes;
		long long best = 0;
		size_t i;

		if (!Ctree_generic::path_nodes(root, a, b, nodes) || nodes.empty()) return false;
		best = Ctree_generic::weight_of(nodes[0], traits);
		for (i = 1; i < nodes.size(); ++i)
		{
			long long w = Ctree_generic::weight_of(nodes[i], traits);

			if (w > best) best = w;
		}
		out = best;
		return true;
	}

	bool Ctree_generic::max_path_sum(const tree_node *root, long long &out,
		const tree_traits *traits)
	{
		GenericGraph g;
		std::vector<long long> gain;
		long long best = 0;
		bool have = false;
		size_t i;

		if (root == nullptr)
		{
			out = 0;
			return true;
		}
		if (!build_generic_graph(root, g)) return false;
		gain.assign(g.nodes.size(), 0);
		for (i = g.nodes.size(); i > 0; --i)
		{
			size_t u = i - 1;
			long long w = Ctree_generic::weight_of(g.nodes[u], traits);
			long long top1 = 0;
			long long top2 = 0;
			long long through;
			size_t k;

			for (k = 0; k < g.children[u].size(); ++k)
			{
				long long cg = gain[g.children[u][k]];

				if (cg < 0) cg = 0;
				if (cg >= top1)
				{
					top2 = top1;
					top1 = cg;
				}
				else if (cg > top2)
				{
					top2 = cg;
				}
			}
			through = wrap_add_ll(wrap_add_ll(w, top1), top2);
			if (!have || through > best)
			{
				best = through;
				have = true;
			}
			gain[u] = wrap_add_ll(w, top1);
		}
		out = best;
		return true;
	}

	bool Ctree_generic::tree_max_independent_set(const tree_node *root, long long &out,
		const tree_traits *traits)
	{
		GenericGraph g;
		std::vector<long long> include_dp;
		std::vector<long long> exclude_dp;
		long long answer;
		size_t i;

		if (root == nullptr)
		{
			out = 0;
			return true;
		}
		if (!build_generic_graph(root, g)) return false;
		include_dp.assign(g.nodes.size(), 0);
		exclude_dp.assign(g.nodes.size(), 0);
		for (i = g.nodes.size(); i > 0; --i)
		{
			size_t u = i - 1;
			long long inc = Ctree_generic::weight_of(g.nodes[u], traits);
			long long exc = 0;
			size_t k;

			for (k = 0; k < g.children[u].size(); ++k)
			{
				size_t c = g.children[u][k];
				long long ci = include_dp[c];
				long long ce = exclude_dp[c];

				inc = wrap_add_ll(inc, ce);
				exc = wrap_add_ll(exc, (ci > ce) ? ci : ce);
			}
			include_dp[u] = inc;
			exclude_dp[u] = exc;
		}
		answer = (include_dp[0] > exclude_dp[0]) ? include_dp[0] : exclude_dp[0];
		out = (answer > 0) ? answer : 0;
		return true;
	}


	// ------------------------------------------------------------------
	// G11: generic value transforms, pruning, zip, compare, canonical hash
	// ------------------------------------------------------------------

	namespace {

		//Both roots must already be validated. Ordered shape equality: same child
		//counts at every position (labels/values may differ).
		bool g11_same_ordered_shape(const tree_node *a, const tree_node *b)
		{
			std::vector<std::pair<const tree_node *, const tree_node *> > stack;

			stack.push_back(std::make_pair(a, b));
			while (!stack.empty())
			{
				const tree_node *x = stack.back().first;
				const tree_node *y = stack.back().second;
				size_t nx;
				size_t ny;
				size_t i;

				stack.pop_back();
				if (x == nullptr || y == nullptr) return x == y;
				nx = x->sub_node_count();
				ny = y->sub_node_count();
				if (nx != ny) return false;
				for (i = nx; i > 0; --i)
				{
					stack.push_back(std::make_pair(x->child(i - 1), y->child(i - 1)));
				}
			}
			return true;
		}

		bool g11_map_root_append(const tree_node *root, tree_value_fn fn, void *ctx,
			Ctree &out, std::set<const tree_node *> &seen)
		{
			struct G11MapFrame
			{
				const tree_node *src;
				tree_node *parent;
			};
			std::vector<G11MapFrame> stack;
			G11MapFrame first;

			if (root == nullptr) return true;
			first.src = root;
			first.parent = nullptr;
			stack.push_back(first);
			while (!stack.empty())
			{
				G11MapFrame f = stack.back();
				tree_payload np;
				tree_node *node;
				size_t i;

				stack.pop_back();
				if (f.src == nullptr) continue;
				if (seen.count(f.src) != 0) continue;
				seen.insert(f.src);
				if (!fn(ctx, f.src, np)) return false;
				node = (f.parent == nullptr) ? out.new_root(std::move(np), f.src->label) :
					out.new_child(f.parent, std::move(np), f.src->label);
				if (node == nullptr) return false;
				node->value = f.src->value;
				node->type = f.src->type;
				node->property = f.src->property;
				node->data = f.src->data;
				for (i = f.src->sub_node_count(); i > 0; --i)
				{
					G11MapFrame child;

					child.src = f.src->child(i - 1);
					child.parent = node;
					if (child.src != nullptr) stack.push_back(child);
				}
			}
			return true;
		}

		size_t g11_prune_root_append(const tree_node *root, tree_filter_fn keep, void *ctx,
			Ctree &out, std::set<const tree_node *> &seen, bool &ok)
		{
			struct G11PruneFrame
			{
				const tree_node *src;
				tree_node *parent;
			};
			std::vector<G11PruneFrame> stack;
			G11PruneFrame first;
			size_t kept = 0;

			if (root == nullptr) return 0;
			first.src = root;
			first.parent = nullptr;
			stack.push_back(first);
			while (!stack.empty())
			{
				G11PruneFrame f = stack.back();
				bool keep_me;
				tree_node *node = nullptr;
				tree_node *child_parent;
				size_t i;

				stack.pop_back();
				if (f.src == nullptr) continue;
				if (seen.count(f.src) != 0) continue;
				seen.insert(f.src);
				keep_me = keep(ctx, f.src);
				if (keep_me)
				{
					if (f.src->payload.is_none())
					{
						node = (f.parent == nullptr) ? out.new_root(f.src->value, f.src->label) :
							out.new_child(f.parent, f.src->value, f.src->label);
					}
					else
					{
						tree_payload cp = f.src->payload;

						node = (f.parent == nullptr) ? out.new_root(std::move(cp), f.src->label) :
							out.new_child(f.parent, std::move(cp), f.src->label);
					}
					if (node == nullptr)
					{
						ok = false;
						return kept;
					}
					node->value = f.src->value;
					node->type = f.src->type;
					node->property = f.src->property;
					node->data = f.src->data;
					++kept;
				}
				child_parent = keep_me ? node : f.parent;
				for (i = f.src->sub_node_count(); i > 0; --i)
				{
					G11PruneFrame child;

					child.src = f.src->child(i - 1);
					child.parent = child_parent;
					if (child.src != nullptr) stack.push_back(child);
				}
			}
			return kept;
		}

		//Compare two non-null well-formed roots. Returns false for malformed
		//input; out is written only on success (caller validates null cases).
		bool g11_compare_root(const tree_node *a, const tree_node *b, int &out,
			const tree_traits *traits, unsigned flags)
		{
			std::vector<std::pair<const tree_node *, const tree_node *> > stack;

			if (!validate_shape(a, false) || !validate_shape(b, false)) return false;
			stack.push_back(std::make_pair(a, b));
			while (!stack.empty())
			{
				const tree_node *x = stack.back().first;
				const tree_node *y = stack.back().second;
				size_t nx = x->sub_node_count();
				size_t ny = y->sub_node_count();
				size_t i;

				stack.pop_back();
				if (flags & tree_match_values)
				{
					int c = Ctree_generic::compare_nodes(x, y, traits);

					if (c != 0)
					{
						out = (c < 0) ? -1 : 1;
						return true;
					}
				}
				if (flags & tree_match_labels)
				{
					if (x->label != y->label)
					{
						out = (x->label < y->label) ? -1 : 1;
						return true;
					}
				}
				if (flags & tree_match_type_property)
				{
					if (x->type != y->type)
					{
						out = (x->type < y->type) ? -1 : 1;
						return true;
					}
					if (x->property != y->property)
					{
						out = (x->property < y->property) ? -1 : 1;
						return true;
					}
				}
				if (nx != ny)
				{
					out = (nx < ny) ? -1 : 1;
					return true;
				}
				for (i = nx; i > 0; --i)
				{
					stack.push_back(std::make_pair(x->child(i - 1), y->child(i - 1)));
				}
			}
			out = 0;
			return true;
		}

	} // namespace

	bool Ctree_generic::map_values(const tree_node *root, tree_value_fn fn, void *ctx,
		Ctree &out)
	{
		std::set<const tree_node *> seen;

		out.clear();
		if (fn == nullptr) return false;
		if (root == nullptr) return true;
		if (!validate_shape(root, false)) return false;
		if (!g11_map_root_append(root, fn, ctx, out, seen))
		{
			out.clear();
			return false;
		}
		return true;
	}

	bool Ctree_generic::map_values(const n_tree::Ctree &tree, tree_value_fn fn, void *ctx,
		Ctree &out)
	{
		std::set<const tree_node *> seen;
		size_t i;

		out.clear();
		if (fn == nullptr) return false;
		for (i = 0; i < tree.root_count(); ++i)
		{
			const tree_node *root = tree.root(i);

			if (root == nullptr) continue;
			if (seen.count(root) != 0) continue;
			if (!validate_shape(root, false))
			{
				out.clear();
				return false;
			}
			if (!g11_map_root_append(root, fn, ctx, out, seen))
			{
				out.clear();
				return false;
			}
		}
		return true;
	}

	size_t Ctree_generic::prune_clone(const tree_node *root, tree_filter_fn keep,
		void *ctx, Ctree &out)
	{
		std::set<const tree_node *> seen;
		bool ok = true;
		size_t kept;

		out.clear();
		if (keep == nullptr || root == nullptr) return 0;
		kept = g11_prune_root_append(root, keep, ctx, out, seen, ok);
		if (!ok)
		{
			out.clear();
			return 0;
		}
		return kept;
	}

	size_t Ctree_generic::prune_clone(const n_tree::Ctree &tree, tree_filter_fn keep,
		void *ctx, Ctree &out)
	{
		std::set<const tree_node *> seen;
		size_t total = 0;
		size_t i;

		out.clear();
		if (keep == nullptr) return 0;
		for (i = 0; i < tree.root_count(); ++i)
		{
			const tree_node *root = tree.root(i);
			bool ok = true;
			size_t kept;

			if (root == nullptr) continue;
			if (seen.count(root) != 0) continue;
			kept = g11_prune_root_append(root, keep, ctx, out, seen, ok);
			if (!ok)
			{
				out.clear();
				return 0;
			}
			total += kept;
		}
		return total;
	}

	bool Ctree_generic::zip_values(const tree_node *a, const tree_node *b, tree_zip_fn fn,
		void *ctx, Ctree &out)
	{
		struct G11ZipFrame
		{
			const tree_node *a;
			const tree_node *b;
			tree_node *parent;
		};
		std::vector<G11ZipFrame> stack;

		out.clear();
		if (fn == nullptr) return false;
		if (a == nullptr && b == nullptr) return true;
		if (a == nullptr || b == nullptr) return false;
		if (!validate_shape(a, false) || !validate_shape(b, false)) return false;
		if (!g11_same_ordered_shape(a, b)) return false;
		{
			G11ZipFrame first;

			first.a = a;
			first.b = b;
			first.parent = nullptr;
			stack.push_back(first);
		}
		while (!stack.empty())
		{
			G11ZipFrame f = stack.back();
			tree_payload np;
			tree_node *node;
			size_t na;
			size_t nb;
			size_t i;

			stack.pop_back();
			if (!fn(ctx, value_of(f.a), value_of(f.b), np))
			{
				out.clear();
				return false;
			}
			node = (f.parent == nullptr) ? out.new_root(std::move(np), f.a->label) :
				out.new_child(f.parent, std::move(np), f.a->label);
			if (node == nullptr)
			{
				out.clear();
				return false;
			}
			node->value = f.a->value;
			node->type = f.a->type;
			node->property = f.a->property;
			node->data = f.a->data;
			na = f.a->sub_node_count();
			nb = f.b->sub_node_count();
			if (na != nb)
			{
				out.clear();
				return false;
			}
			for (i = na; i > 0; --i)
			{
				G11ZipFrame child;

				child.a = f.a->child(i - 1);
				child.b = f.b->child(i - 1);
				child.parent = node;
				stack.push_back(child);
			}
		}
		return true;
	}

	bool Ctree_generic::compare(const tree_node *a, const tree_node *b, int &out,
		const tree_traits *traits, unsigned flags)
	{
		if (a == nullptr && b == nullptr)
		{
			out = 0;
			return true;
		}
		if (a == nullptr)
		{
			if (!validate_shape(b, false)) return false;
			out = -1;
			return true;
		}
		if (b == nullptr)
		{
			if (!validate_shape(a, false)) return false;
			out = 1;
			return true;
		}
		return g11_compare_root(a, b, out, traits, flags);
	}

	bool Ctree_generic::compare(const n_tree::Ctree &a, const n_tree::Ctree &b, int &out,
		const tree_traits *traits, unsigned flags)
	{
		size_t n = (a.root_count() > b.root_count()) ? a.root_count() : b.root_count();
		size_t i;

		//Validate every non-null root up front, including roots beyond a shared
		//prefix or beyond the shorter forest: malformed input must return false
		//with *out unchanged, even when the ordered comparison would decide early.
		for (i = 0; i < a.root_count(); ++i)
		{
			const tree_node *ra = a.root(i);

			if (ra != nullptr && !validate_shape(ra, false)) return false;
		}
		for (i = 0; i < b.root_count(); ++i)
		{
			const tree_node *rb = b.root(i);

			if (rb != nullptr && !validate_shape(rb, false)) return false;
		}
		for (i = 0; i < n; ++i)
		{
			const tree_node *ra = (i < a.root_count()) ? a.root(i) : nullptr;
			const tree_node *rb = (i < b.root_count()) ? b.root(i) : nullptr;
			int c = 0;

			if (i >= a.root_count())
			{
				out = -1;
				return true;
			}
			if (i >= b.root_count())
			{
				out = 1;
				return true;
			}
			if (ra == nullptr && rb == nullptr) continue;
			if (!Ctree_generic::compare(ra, rb, c, traits, flags))
			{
				return false;
			}
			if (c != 0)
			{
				out = c;
				return true;
			}
		}
		out = 0;
		return true;
	}

	bool Ctree_generic::canonical_hash(const tree_node *root, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		GenericGraph g;

		if (root == nullptr) return false;
		if (!build_generic_graph(root, g)) return false;
		if (!rooted_hash_compute(g, 0, traits, flags, out)) return false;
		return true;
	}

	bool Ctree_generic::canonical_hash(const n_tree::Ctree &tree, unsigned long long &out,
		const tree_traits *traits, unsigned flags)
	{
		std::vector<unsigned long long> hashes;
		unsigned long long h = hash_tagged(0, "gforest_canon");
		size_t i;

		for (i = 0; i < tree.root_count(); ++i)
		{
			const tree_node *root = tree.root(i);
			unsigned long long rh = 0;

			if (root == nullptr) continue;
			if (!Ctree_generic::canonical_hash(root, rh, traits, flags)) return false;
			hashes.push_back(rh);
		}
		std::sort(hashes.begin(), hashes.end());
		h = tree_payload::hash_combine(h, (unsigned long long)hashes.size());
		for (i = 0; i < hashes.size(); ++i) h = tree_payload::hash_combine(h, hashes[i]);
		out = h;
		return true;
	}


	// ------------------------------------------------------------------
	// G12: object-payload visitor integration
	// ------------------------------------------------------------------

	namespace {

		struct G12ObjectVisitorCtx
		{
			Ctree_visitor *visitor;
			bool use_callback;
			tree_object_visit_fn fn;
			void *fn_ctx;
		};

		int g12_object_dispatch(void *vctx, tree_node *node, int depth,
			const tree_node *parent, size_t index)
		{
			G12ObjectVisitorCtx *c = (G12ObjectVisitorCtx *)vctx;

			if (node == nullptr || node->payload.kind() != TreePayloadKind::object)
			{
				return tree_visit_continue;
			}
			if (c->use_callback)
			{
				return c->fn(c->fn_ctx, node, node->payload.object(),
					node->payload.is_owned(), depth, parent, index);
			}
			return c->visitor->visit_object(node, node->payload.object(),
				node->payload.is_owned(), depth, parent, index);
		}

		int g12_object_walk(tree_node *root, TreeOrder order, Ctree_visitor *visitor,
			tree_object_visit_fn fn, void *ctx, tree_walk_stats *stats)
		{
			G12ObjectVisitorCtx c;

			c.visitor = visitor;
			c.use_callback = (fn != nullptr);
			c.fn = fn;
			c.fn_ctx = ctx;
			if (fn == nullptr && visitor == nullptr) return tree_walk_invalid;
			return Ctree_generic::walk(root, order, g12_object_dispatch, &c, stats);
		}

	} // namespace

	int Ctree_generic::walk_objects(tree_node *root, TreeOrder order, Ctree_visitor &visitor,
		tree_walk_stats *stats)
	{
		return g12_object_walk(root, order, &visitor, nullptr, nullptr, stats);
	}

	int Ctree_generic::walk_objects(const n_tree::Ctree &tree, TreeOrder order,
		Ctree_visitor &visitor, tree_walk_stats *stats)
	{
		G12ObjectVisitorCtx c;
		std::vector<tree_node *> roots;
		size_t i;

		c.visitor = &visitor;
		c.use_callback = false;
		c.fn = nullptr;
		c.fn_ctx = nullptr;
		for (i = 0; i < tree.root_count(); ++i)
		{
			if (tree.root(i) != nullptr) roots.push_back(const_cast<tree_node *>(tree.root(i)));
		}
		return Ctree_generic::walk_forest(roots, order, g12_object_dispatch, &c, stats);
	}

	int Ctree_generic::walk_objects(tree_node *root, TreeOrder order,
		tree_object_visit_fn fn, void *ctx, tree_walk_stats *stats)
	{
		return g12_object_walk(root, order, nullptr, fn, ctx, stats);
	}

	int Ctree_generic::walk_objects(const n_tree::Ctree &tree, TreeOrder order,
		tree_object_visit_fn fn, void *ctx, tree_walk_stats *stats)
	{
		G12ObjectVisitorCtx c;
		std::vector<tree_node *> roots;
		size_t i;

		c.visitor = nullptr;
		c.use_callback = true;
		c.fn = fn;
		c.fn_ctx = ctx;
		if (fn == nullptr) return tree_walk_invalid;
		for (i = 0; i < tree.root_count(); ++i)
		{
			if (tree.root(i) != nullptr) roots.push_back(const_cast<tree_node *>(tree.root(i)));
		}
		return Ctree_generic::walk_forest(roots, order, g12_object_dispatch, &c, stats);
	}

} // namespace n_tree_generic
