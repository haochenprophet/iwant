// ai/tree-class/validation/fuzz_main.cpp
// Deterministic seeded randomized differential + mutation fuzz gate for the
// specialized data structures of src/tree (Round 15).
//
// Each seed runs the same ordered groups: ordered, heaps, lca_rmq, hld, lct,
// centroid, iso, codec, db, map, overflow, core.  All randomness comes from
// xorshift64* streams derived from the seed index and a per-group salt, so two
// runs with the same --seeds/--steps/--seed-base parameters produce identical
// output; --seed-base selects a contiguous range for pinned regression runs.
#include "tree/tree.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;
static std::map<std::string, std::pair<int, int> > g_group_stats;

static const char *const GROUP_ORDER[] =
{
	"ordered",
	"heaps",
	"lca_rmq",
	"hld",
	"lct",
	"centroid",
	"iso",
	"codec",
	"db",
	"map",
	"overflow",
	"core"
};

// ---------------------------------------------------------------------
// PRNG and check harness
// ---------------------------------------------------------------------

struct Rng
{
	unsigned long long state;

	explicit Rng(unsigned long long seed = 0x9E3779B97F4A7C15ULL)
	{
		this->state = (seed == 0) ? 0x9E3779B97F4A7C15ULL : seed;
	}

	unsigned long long next()
	{
		unsigned long long x = this->state;

		x ^= x >> 12;
		x ^= x << 25;
		x ^= x >> 27;
		this->state = x;
		return x * 2685821657736338717ULL;
	}

	unsigned long long below(unsigned long long n)
	{
		if (n == 0) return 0;
		return this->next() % n;
	}

	long long between(long long lo, long long hi)
	{
		unsigned long long span = (unsigned long long)(hi - lo) + 1ULL;

		return lo + (long long)(this->next() % span);
	}

	bool chance(unsigned int numerator, unsigned int denominator)
	{
		return (unsigned int)(this->next() % (unsigned long long)denominator) < numerator;
	}
};

static unsigned long long splitmix64(unsigned long long x)
{
	x += 0x9E3779B97F4A7C15ULL;
	x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
	x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
	return x ^ (x >> 31);
}

static unsigned long long seed_for(int seed_index, unsigned long long salt)
{
	unsigned long long base = splitmix64(0x243F6A8885A308D3ULL ^ (unsigned long long)(seed_index + 1));

	return splitmix64(base ^ salt);
}

static std::string num(long long value)
{
	return std::to_string(value);
}

static std::string unum(unsigned long long value)
{
	return std::to_string(value);
}

static void note(std::string &why, const std::string &message)
{
	if (why.empty()) why = message;
	else if (why.size() < 280) why += "; " + message;
}

static std::string vec_str(const std::vector<long long> &values)
{
	std::string out = "[";

	for (size_t i = 0; i < values.size(); ++i)
	{
		if (i != 0) out += ",";
		if (i >= 12)
		{
			out += "...";
			break;
		}
		out += num(values[i]);
	}
	out += "]";
	return out;
}

static std::string nodes_str(const std::vector<tree_node *> &nodes)
{
	std::string out = "[";

	for (size_t i = 0; i < nodes.size(); ++i)
	{
		if (i != 0) out += ",";
		if (i >= 12)
		{
			out += "...";
			break;
		}
		if (nodes[i] == nullptr) out += "null";
		else out += num(nodes[i]->value);
	}
	out += "]";
	return out;
}

static void check(bool ok, int seed, const std::string &group, const std::string &detail)
{
	if (ok)
	{
		++g_pass;
		++g_group_stats[group].first;
		return;
	}
	++g_fail;
	++g_group_stats[group].second;
	std::printf("FAIL seed=%d group=%s: %s\n", seed, group.c_str(), detail.c_str());
}

static std::string random_label(Rng &rng, size_t max_len)
{
	static const char specials[] =
	{
		(char)0, (char)'\n', (char)'\r', (char)'\t', (char)' ', (char)'-',
		(char)0x7f, (char)0x80, (char)0xff, (char)'A', (char)'z', (char)'0'
	};
	size_t len = (size_t)rng.below((unsigned long long)(max_len + 1));
	std::string out;

	for (size_t i = 0; i < len; ++i)
	{
		if (rng.chance(2, 3)) out.push_back((char)specials[rng.below(sizeof(specials))]);
		else out.push_back((char)rng.below(256));
	}
	return out;
}

static std::string fixed_weird_label()
{
	std::string out;

	out += "A";
	out.push_back((char)0);
	out += "B\nC\rD\tE";
	out.push_back((char)0xff);
	out.push_back((char)0x80);
	return out;
}

static std::string bytes_label_of(const std::string &s)
{
	std::string out = "len=" + unum((unsigned long long)s.size()) + " [";

	for (size_t i = 0; i < s.size() && i < 10; ++i)
	{
		if (i != 0) out += ",";
		out += unum((unsigned char)s[i]);
	}
	out += "]";
	return out;
}

// ---------------------------------------------------------------------
// Group 1: ordered search trees (BST / AVL / RB / B-tree / B+ tree /
// Treap / Splay) differentially checked against std::set<long long>.
// ---------------------------------------------------------------------

static std::vector<long long> set_vec(const std::set<long long> &model)
{
	return std::vector<long long>(model.begin(), model.end());
}

static bool model_floor(const std::vector<long long> &mv, long long key, long long &out)
{
	std::vector<long long>::const_iterator it = std::upper_bound(mv.begin(), mv.end(), key);

	if (it == mv.begin()) return false;
	--it;
	out = *it;
	return true;
}

static bool model_ceil(const std::vector<long long> &mv, long long key, long long &out)
{
	std::vector<long long>::const_iterator it = std::lower_bound(mv.begin(), mv.end(), key);

	if (it == mv.end()) return false;
	out = *it;
	return true;
}

static bool model_pred(const std::vector<long long> &mv, long long key, long long &out)
{
	std::vector<long long>::const_iterator it = std::lower_bound(mv.begin(), mv.end(), key);

	if (it == mv.begin()) return false;
	--it;
	out = *it;
	return true;
}

static bool model_succ(const std::vector<long long> &mv, long long key, long long &out)
{
	std::vector<long long>::const_iterator it = std::upper_bound(mv.begin(), mv.end(), key);

	if (it == mv.end()) return false;
	out = *it;
	return true;
}

static size_t model_rank(const std::vector<long long> &mv, long long key)
{
	return (size_t)(std::lower_bound(mv.begin(), mv.end(), key) - mv.begin());
}

template <typename Set>
static bool ordered_level_order_check(const Set &ds, const std::vector<long long> &mv, std::string &why)
{
	std::vector<long long> level;
	std::vector<long long> sorted;

	ds.level_order(level);
	if (level.size() != mv.size())
	{
		why = "level_order size=" + unum((unsigned long long)level.size()) + " want=" + unum((unsigned long long)mv.size());
		return false;
	}
	sorted = level;
	std::sort(sorted.begin(), sorted.end());
	if (sorted != mv)
	{
		why = "level_order content=" + vec_str(sorted) + " want=" + vec_str(mv);
		return false;
	}
	return true;
}

// B+ internal nodes keep separator copies of leaf keys, so level_order has
// duplicates; its distinct key set must equal the model and its leaf chain
// must be sorted and doubly linked.
static bool ordered_level_order_check(const Ctree_bplus &ds, const std::vector<long long> &mv, std::string &why)
{
	std::vector<long long> level;
	std::vector<long long> sorted;
	std::vector<long long> walk;
	const Ctree_bplus::Node *leaf;
	const Ctree_bplus::Node *last = nullptr;
	size_t guard = 0;

	ds.level_order(level);
	sorted = level;
	std::sort(sorted.begin(), sorted.end());
	sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
	if (sorted != mv)
	{
		why = "bplus level_order distinct keys=" + vec_str(sorted) + " want=" + vec_str(mv);
		return false;
	}
	if (level.size() < mv.size())
	{
		why = "bplus level_order too short";
		return false;
	}
	leaf = ds.first_leaf();
	if (mv.empty() && leaf != nullptr)
	{
		why = "bplus first_leaf non-null on empty tree";
		return false;
	}
	while (leaf != nullptr)
	{
		if (guard > ds.size())
		{
			why = "bplus leaf chain cycle";
			return false;
		}
		if (last == nullptr && leaf->prev != nullptr)
		{
			why = "bplus first leaf prev non-null";
			return false;
		}
		if (last != nullptr && leaf->prev != last)
		{
			why = "bplus leaf prev link mismatch";
			return false;
		}
		for (size_t i = 0; i < leaf->keys.size(); ++i) walk.push_back(leaf->keys[i]);
		last = leaf;
		leaf = leaf->next;
		++guard;
	}
	if (last != nullptr && last->next != nullptr)
	{
		why = "bplus last leaf next non-null";
		return false;
	}
	if (walk != mv)
	{
		why = "bplus leaf walk=" + vec_str(walk) + " want=" + vec_str(mv);
		return false;
	}
	return true;
}

template <typename RangeSet>
static bool ordered_range_common(const RangeSet &ds, const std::set<long long> &model, Rng &rng, std::string &why)
{
	std::vector<long long> mv(model.begin(), model.end());
	long long low = rng.between(-35, 35);
	long long high = rng.between(-35, 35);
	std::vector<long long> out;
	std::vector<long long> expected;

	out.push_back(777);
	ds.range(low, high, out);
	for (size_t i = 0; i < mv.size(); ++i)
	{
		if (mv[i] >= low && mv[i] <= high) expected.push_back(mv[i]);
	}
	if (out != expected)
	{
		why = "range(" + num(low) + "," + num(high) + ")=" + vec_str(out) + " want=" + vec_str(expected);
		return false;
	}
	out.assign(1, 777);
	ds.range(-1000, 1000, out);
	if (out != mv)
	{
		why = "range full=" + vec_str(out) + " want=" + vec_str(mv);
		return false;
	}
	return true;
}

template <typename Set>
static bool ordered_extra_check(const Set &, const std::set<long long> &, Rng &, std::string &)
{
	return true;
}

static bool ordered_extra_check(const Ctree_btree &ds, const std::set<long long> &model, Rng &rng, std::string &why)
{
	return ordered_range_common(ds, model, rng, why);
}

static bool ordered_extra_check(const Ctree_bplus &ds, const std::set<long long> &model, Rng &rng, std::string &why)
{
	return ordered_range_common(ds, model, rng, why);
}

template <typename Set>
static bool ordered_equal_content(const Set &ds, const std::vector<long long> &mv, std::string &why)
{
	std::vector<long long> got;
	int height;

	if (ds.size() != mv.size())
	{
		why = "size=" + unum((unsigned long long)ds.size()) + " want=" + unum((unsigned long long)mv.size());
		return false;
	}
	if (ds.empty() != mv.empty())
	{
		why = "empty mismatch";
		return false;
	}
	if (!ds.validate())
	{
		why = "validate=false";
		return false;
	}
	height = ds.height();
	if (mv.empty())
	{
		if (height != 0)
		{
			why = "empty height=" + num(height);
			return false;
		}
	}
	else if (height < 1 || height > (int)mv.size())
	{
		why = "height=" + num(height) + " size=" + unum((unsigned long long)mv.size());
		return false;
	}
	got.push_back(777);
	ds.inorder(got);
	if (got != mv)
	{
		why = "inorder=" + vec_str(got) + " want=" + vec_str(mv);
		return false;
	}
	got.assign(1, 777);
	ds.level_order(got);
	if (!ordered_level_order_check(ds, mv, why)) return false;
	return true;
}

template <typename Set>
static void ordered_check_empty(Set &ds, const std::string &label, std::string &why)
{
	std::vector<long long> out;
	long long value = 0;

	if (!ds.empty()) note(why, "empty()=false");
	if (ds.size() != 0) note(why, "size=" + unum((unsigned long long)ds.size()));
	if (!ds.validate()) note(why, "validate=false");
	if (ds.height() != 0) note(why, "height=" + num(ds.height()));
	out.assign(1, 777);
	ds.inorder(out);
	if (!out.empty()) note(why, "inorder non-empty");
	out.assign(1, 777);
	ds.level_order(out);
	if (!out.empty()) note(why, "level_order non-empty");
	if (ds.contains(0)) note(why, "contains(0)=true");
	if (ds.min(value)) note(why, "min succeeded");
	if (ds.max(value)) note(why, "max succeeded");
	if (ds.floor(0, value)) note(why, "floor succeeded");
	if (ds.ceil(0, value)) note(why, "ceil succeeded");
	if (ds.predecessor(0, value)) note(why, "predecessor succeeded");
	if (ds.successor(0, value)) note(why, "successor succeeded");
	if (ds.kth(0, value)) note(why, "kth(0) succeeded");
	if (ds.rank(0) != 0) note(why, "rank(0)=" + unum((unsigned long long)ds.rank(0)));
	(void)label;
}

template <typename Set>
static void ordered_compare_all(Set &ds, const std::vector<long long> &mv, long long key, Rng &rng, std::string &why)
{
	long long ev = 0;
	long long gv = 0;
	bool expected;
	bool got;
	size_t k;

	expected = std::binary_search(mv.begin(), mv.end(), key);
	got = ds.contains(key);
	if (got != expected) note(why, "contains(" + num(key) + ")=" + std::string(got ? "true" : "false") + " want=" + std::string(expected ? "true" : "false"));

	expected = !mv.empty();
	got = ds.min(gv);
	if (got != expected || (expected && gv != mv.front())) note(why, "min got=" + num(gv) + " want=" + (expected ? num(mv.front()) : std::string("false")));

	gv = 0;
	got = ds.max(gv);
	if (got != expected || (expected && gv != mv.back())) note(why, "max got=" + num(gv) + " want=" + (expected ? num(mv.back()) : std::string("false")));

	ev = 0;
	gv = 0;
	expected = model_floor(mv, key, ev);
	got = ds.floor(key, gv);
	if (got != expected || (expected && gv != ev)) note(why, "floor(" + num(key) + ") got=" + num(gv) + " want=" + (expected ? num(ev) : std::string("false")));

	ev = 0;
	gv = 0;
	expected = model_ceil(mv, key, ev);
	got = ds.ceil(key, gv);
	if (got != expected || (expected && gv != ev)) note(why, "ceil(" + num(key) + ") got=" + num(gv) + " want=" + (expected ? num(ev) : std::string("false")));

	ev = 0;
	gv = 0;
	expected = model_pred(mv, key, ev);
	got = ds.predecessor(key, gv);
	if (got != expected || (expected && gv != ev)) note(why, "pred(" + num(key) + ") got=" + num(gv) + " want=" + (expected ? num(ev) : std::string("false")));

	ev = 0;
	gv = 0;
	expected = model_succ(mv, key, ev);
	got = ds.successor(key, gv);
	if (got != expected || (expected && gv != ev)) note(why, "succ(" + num(key) + ") got=" + num(gv) + " want=" + (expected ? num(ev) : std::string("false")));

	{
		size_t expected_rank = model_rank(mv, key);
		size_t got_rank = ds.rank(key);

		if (got_rank != expected_rank) note(why, "rank(" + num(key) + ")=" + unum((unsigned long long)got_rank) + " want=" + unum((unsigned long long)expected_rank));
	}
	k = (size_t)rng.below((unsigned long long)(mv.size() + 2));
	ev = 0;
	gv = 0;
	expected = k < mv.size();
	got = ds.kth(k, gv);
	if (got != expected || (expected && gv != mv[k])) note(why, "kth(" + unum((unsigned long long)k) + ") got=" + num(gv) + " want=" + (expected ? num(mv[k]) : std::string("false")));
}

template <typename Set>
static bool ordered_copy_check(const Set &ds, const std::set<long long> &model, Rng &rng, bool do_assign, std::string &why)
{
	std::vector<long long> mv = set_vec(model);
	Set copy(ds);
	std::string cwhy;

	if (!ordered_equal_content(copy, mv, cwhy))
	{
		note(why, "copy ctor content: " + cwhy);
		return false;
	}
	{
		long long key = rng.between(-30, 30);
		std::set<long long> cm = model;
		bool present = cm.count(key) != 0;
		bool got = present ? copy.erase(key) : copy.insert(key);

		if (!got) note(why, "copy mutate expected success key=" + num(key));
		if (present) cm.erase(key);
		else cm.insert(key);
		if (!ordered_equal_content(copy, set_vec(cm), cwhy))
		{
			note(why, "copy mutated content: " + cwhy);
			return false;
		}
		if (!ordered_equal_content(ds, mv, cwhy))
		{
			note(why, "original affected by copy: " + cwhy);
			return false;
		}
	}
	if (do_assign)
	{
		Set assigned;
		long long key;

		assigned = ds;
		if (!ordered_equal_content(assigned, mv, cwhy))
		{
			note(why, "assignment content: " + cwhy);
			return false;
		}
		assigned = assigned;
		if (!ordered_equal_content(assigned, mv, cwhy))
		{
			note(why, "self-assignment content: " + cwhy);
			return false;
		}
		key = rng.between(-30, 30);
		{
			std::set<long long> am = model;
			bool present = am.count(key) != 0;
			bool got = present ? assigned.erase(key) : assigned.insert(key);

			if (!got) note(why, "assigned mutate expected success key=" + num(key));
			if (present) am.erase(key);
			else am.insert(key);
			if (!ordered_equal_content(assigned, set_vec(am), cwhy))
			{
				note(why, "assigned mutated content: " + cwhy);
				return false;
			}
		}
		if (!ordered_equal_content(ds, mv, cwhy))
		{
			note(why, "original affected by assigned: " + cwhy);
			return false;
		}
	}
	return why.empty();
}

template <typename Set>
static void ordered_fuzz(const std::string &name, Set ds, int seed, int steps, Rng &rng)
{
	const std::string group = "ordered";
	std::set<long long> model;
	bool broken = false;
	std::string why;
	int clear_step = (steps >= 6) ? steps / 2 : -1;

	ordered_check_empty(ds, name, why);
	check(why.empty(), seed, group, name + " initial empty: " + why);
	if (!why.empty()) broken = true;

	for (int step = 0; step < steps && !broken; ++step)
	{
		if (step == clear_step)
		{
			ds.clear();
			model.clear();
			why.clear();
			ordered_check_empty(ds, name, why);
			check(why.empty(), seed, group, name + " step=" + num(step) + " clear: " + why);
			if (!why.empty()) broken = true;
			continue;
		}
		long long key = rng.between(-30, 30);
		long long got_value = 0;
		int op = (int)rng.below(12);
		std::string desc = name + " step=" + num(step) + " op=" + num(op) + " key=" + num(key);

		why.clear();
		if (op <= 2)
		{
			bool expected = model.count(key) == 0;
			bool got = ds.insert(key);

			if (got != expected)
			{
				note(why, "insert expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (expected)
			{
				model.insert(key);
			}
		}
		else if (op <= 4)
		{
			bool expected = model.count(key) != 0;
			bool got = ds.erase(key);

			if (got != expected)
			{
				note(why, "erase expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (expected)
			{
				model.erase(key);
			}
		}
		else if (op == 5)
		{
			bool expected = model.count(key) != 0;
			bool got = ds.contains(key);

			if (got != expected) note(why, "contains expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
		}
		else if (op == 6)
		{
			std::vector<long long> mv = set_vec(model);
			bool expected = !mv.empty();
			bool got = ds.min(got_value);

			if (got != expected || (expected && got_value != mv.front())) note(why, "min got=" + num(got_value) + " want=" + (expected ? num(mv.front()) : std::string("false")));
			got_value = 0;
			got = ds.max(got_value);
			if (got != expected || (expected && got_value != mv.back())) note(why, "max got=" + num(got_value) + " want=" + (expected ? num(mv.back()) : std::string("false")));
		}
		else if (op == 7)
		{
			std::vector<long long> mv = set_vec(model);
			long long ev = 0;
			bool expected = model_floor(mv, key, ev);
			bool got = ds.floor(key, got_value);

			if (got != expected || (expected && got_value != ev)) note(why, "floor got=" + num(got_value) + " want=" + (expected ? num(ev) : std::string("false")));
			ev = 0;
			got_value = 0;
			expected = model_ceil(mv, key, ev);
			got = ds.ceil(key, got_value);
			if (got != expected || (expected && got_value != ev)) note(why, "ceil got=" + num(got_value) + " want=" + (expected ? num(ev) : std::string("false")));
		}
		else if (op == 8)
		{
			std::vector<long long> mv = set_vec(model);
			long long ev = 0;
			bool expected = model_pred(mv, key, ev);
			bool got = ds.predecessor(key, got_value);

			if (got != expected || (expected && got_value != ev)) note(why, "pred got=" + num(got_value) + " want=" + (expected ? num(ev) : std::string("false")));
			ev = 0;
			got_value = 0;
			expected = model_succ(mv, key, ev);
			got = ds.successor(key, got_value);
			if (got != expected || (expected && got_value != ev)) note(why, "succ got=" + num(got_value) + " want=" + (expected ? num(ev) : std::string("false")));
		}
		else if (op == 9)
		{
			std::vector<long long> mv = set_vec(model);
			size_t k = (size_t)rng.below((unsigned long long)(mv.size() + 2));
			bool expected = k < mv.size();
			bool got = ds.kth(k, got_value);

			if (got != expected || (expected && got_value != mv[k])) note(why, "kth(" + unum((unsigned long long)k) + ") got=" + num(got_value) + " want=" + (expected ? num(mv[k]) : std::string("false")));
			{
				size_t expected_rank = model_rank(mv, key);
				size_t got_rank = ds.rank(key);

				if (got_rank != expected_rank) note(why, "rank=" + unum((unsigned long long)got_rank) + " want=" + unum((unsigned long long)expected_rank));
			}
		}
		else if (op == 10)
		{
			// Content check below is the operation.
		}
		else
		{
			long long key2 = rng.between(-35, 35);
			std::vector<long long> mv = set_vec(model);

			desc += " key2=" + num(key2);
			ordered_compare_all(ds, mv, key2, rng, why);
		}

		if (!broken)
		{
			std::string cwhy;

			if (!ordered_equal_content(ds, set_vec(model), cwhy))
			{
				note(why, cwhy);
				broken = true;
			}
			if (!broken && (step + 1) % 10 == 0)
			{
				std::string ewhy;

				if (!ordered_extra_check(ds, model, rng, ewhy))
				{
					note(why, ewhy);
					broken = true;
				}
			}
		}
		check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));

		if (!broken && (step + 1) % 20 == 0)
		{
			std::string cwhy;
			bool cok = ordered_copy_check(ds, model, rng, (step + 1) % 40 == 0, cwhy);

			check(cok, seed, group, name + " step=" + num(step) + " copy: " + cwhy);
			if (!cok)
			{
				std::string owhy;

				if (!ordered_equal_content(ds, set_vec(model), owhy)) broken = true;
			}
		}
	}

	if (!broken)
	{
		std::string fwhy;
		bool fok = ordered_equal_content(ds, set_vec(model), fwhy);

		check(fok, seed, group, name + " final content: " + fwhy);
		ds.clear();
		model.clear();
		fwhy.clear();
		ordered_check_empty(ds, name, fwhy);
		check(fwhy.empty(), seed, group, name + " final clear: " + fwhy);
	}
}

static void run_ordered(int seed, int steps)
{
	{
		Rng rng(seed_for(seed, 0x1001ULL));

		ordered_fuzz("bst", Ctree_bst(), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1002ULL));

		ordered_fuzz("avl", Ctree_avl(), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1003ULL));

		ordered_fuzz("rb", Ctree_rb(), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1004ULL));
		int degree = 2 + (int)rng.below(3);

		ordered_fuzz("btree", Ctree_btree(degree), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1005ULL));
		int degree = 2 + (int)rng.below(3);

		ordered_fuzz("bplus", Ctree_bplus(degree), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1006ULL));
		unsigned long long treap_seed = rng.next();

		ordered_fuzz("treap", Ctree_treap(treap_seed), seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x1007ULL));

		ordered_fuzz("splay", Ctree_splay(), seed, steps, rng);
	}
}

// ---------------------------------------------------------------------
// Group 2: heaps (binary min/max heap, leftist heap, skew heap)
// ---------------------------------------------------------------------

static bool heap_drain_check(Ctree_heap &heap, std::multiset<long long> &model, bool min_mode, std::string &why)
{
	while (!model.empty())
	{
		std::multiset<long long>::iterator it;
		long long expected;
		long long got = 0;

		if (min_mode) it = model.begin();
		else
		{
			it = model.end();
			--it;
		}
		expected = *it;
		if (!heap.pop(got)) return false;
		if (got != expected)
		{
			why = "drain got=" + num(got) + " want=" + num(expected);
			return false;
		}
		model.erase(it);
		if (!heap.validate())
		{
			why = "drain validate=false";
			return false;
		}
	}
	if (!heap.empty() || heap.size() != 0 || !heap.validate()) return false;
	{
		long long sentinel = -777;
		if (heap.pop(sentinel) || sentinel != -777)
		{
			why = "drain empty pop changed out";
			return false;
		}
		if (heap.top(sentinel))
		{
			why = "drain empty top succeeded";
			return false;
		}
	}
	return true;
}

static void heap_binary_fuzz(int seed, int steps, Rng &rng)
{
	const std::string group = "heaps";
	Ctree_heap min_heap(true);
	Ctree_heap max_heap(false);
	std::multiset<long long> min_model;
	std::multiset<long long> max_model;
	bool broken = false;
	std::string why;

	{
		long long out = -777;

		if (!min_heap.empty() || min_heap.size() != 0 || !min_heap.is_min() || !min_heap.validate() ||
			min_heap.top(out) || out != -777 || !max_heap.empty() || max_heap.size() != 0 ||
			max_heap.is_min() || !max_heap.validate())
		{
			note(why, "initial empty state");
		}
		check(why.empty(), seed, group, "heap initial empty: " + why);
		if (!why.empty()) broken = true;
	}
	{
		std::vector<long long> sample;
		std::vector<long long> expected;
		std::vector<long long> ascending;
		std::vector<long long> descending;

		for (int i = 0; i < 12; ++i) sample.push_back(rng.between(-20, 20));
		expected = sample;
		std::sort(expected.begin(), expected.end());
		ascending = Ctree_heap::heap_sort(sample, true);
		descending = Ctree_heap::heap_sort(sample, false);
		std::vector<long long> rev = expected;

		std::reverse(rev.begin(), rev.end());
		if (ascending != expected || descending != rev)
		{
			note(why, "heap_sort mismatch");
		}
		check(why.empty(), seed, group, "heap heap_sort: " + why);
		if (!why.empty()) broken = true;
	}

	for (int step = 0; step < steps && !broken; ++step)
	{
		bool use_min = rng.chance(1, 2);
		Ctree_heap *heap = use_min ? &min_heap : &max_heap;
		std::multiset<long long> *model = use_min ? &min_model : &max_model;
		std::string heap_name = use_min ? "min" : "max";
		std::string desc = "heap " + heap_name + " step=" + num(step);
		int op = (int)rng.below(10);

		why.clear();
		if (op <= 2)
		{
			long long value = rng.between(-20, 20);

			desc += " push=" + num(value);
			heap->push(value);
			model->insert(value);
		}
		else if (op <= 4)
		{
			long long got = 0;
			bool expected = !model->empty();
			bool ok = heap->pop(got);

			if (ok != expected)
			{
				note(why, "pop expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(ok ? "true" : "false"));
				broken = true;
			}
			else if (expected)
			{
				std::multiset<long long>::iterator it;
				long long want;

				if (use_min) it = model->begin();
				else
				{
					it = model->end();
					--it;
				}
				want = *it;
				if (got != want) note(why, "pop got=" + num(got) + " want=" + num(want));
				model->erase(it);
			}
		}
		else if (op == 5)
		{
			long long got = 0;
			bool expected = !model->empty();
			bool ok = heap->top(got);

			if (ok != expected)
			{
				note(why, "top expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(ok ? "true" : "false"));
			}
			else if (expected)
			{
				long long want = use_min ? *model->begin() : *model->rbegin();

				if (got != want) note(why, "top got=" + num(got) + " want=" + num(want));
			}
		}
		else if (op == 6)
		{
			std::vector<long long> got = heap->to_vector();
			std::vector<long long> sorted = got;
			std::vector<long long> expected(model->begin(), model->end());

			std::sort(sorted.begin(), sorted.end());
			if (got.size() != heap->size() || sorted != expected) note(why, "to_vector content mismatch");
		}
		else if (op == 7)
		{
			std::vector<long long> values;
			int len = (int)rng.below(16);

			for (int i = 0; i < len; ++i) values.push_back(rng.between(-20, 20));
			heap->build(values);
			model->clear();
			for (size_t i = 0; i < values.size(); ++i) model->insert(values[i]);
			desc += " build len=" + num(len);
		}
		else if (op == 8)
		{
			heap->clear();
			model->clear();
			desc += " clear";
		}
		else
		{
			Ctree_heap *other = use_min ? &max_heap : &min_heap;
			std::multiset<long long> *other_model = use_min ? &max_model : &min_model;
			long long got = 0;
			bool expected = !other_model->empty();
			bool ok = other->top(got);

			if (ok != expected)
			{
				note(why, "other top expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(ok ? "true" : "false"));
			}
			else if (expected)
			{
				long long want = use_min ? *other_model->rbegin() : *other_model->begin();

				if (got != want) note(why, "other top got=" + num(got) + " want=" + num(want));
			}
			if (!other->validate()) note(why, "other validate=false");
		}

		if (!broken)
		{
			if (heap->size() != model->size()) note(why, "size=" + unum((unsigned long long)heap->size()) + " want=" + unum((unsigned long long)model->size()));
			if (!heap->validate()) note(why, "validate=false");
			if (!why.empty()) broken = true;
		}
		check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));
	}

	if (!broken)
	{
		std::string dwhy;
		bool ok = heap_drain_check(min_heap, min_model, true, dwhy) &&
			heap_drain_check(max_heap, max_model, false, dwhy);

		check(ok, seed, group, "heap final drain: " + dwhy);
	}
}

template <typename Heap>
static void meldable_check_empty(Heap &heap, const std::string &label, std::string &why)
{
	long long out = -777;

	if (!heap.empty()) note(why, label + " empty()=false");
	if (heap.size() != 0) note(why, label + " size=" + unum((unsigned long long)heap.size()));
	if (!heap.validate()) note(why, label + " validate=false");
	if (!heap.to_vector().empty()) note(why, label + " to_vector non-empty");
	if (heap.top(out) || out != -777) note(why, label + " top on empty");
	out = -777;
	if (heap.pop(out) || out != -777) note(why, label + " pop on empty");
}

template <typename Heap>
static bool meldable_content_check(Heap &heap, const std::multiset<long long> &model, const std::string &label, std::string &why)
{
	std::vector<long long> got = heap.to_vector();
	std::vector<long long> sorted = got;
	std::vector<long long> expected(model.begin(), model.end());

	if (heap.size() != model.size() || got.size() != model.size())
	{
		why = label + " size=" + unum((unsigned long long)heap.size()) + " to_vector=" +
			unum((unsigned long long)got.size()) + " want=" + unum((unsigned long long)model.size());
		return false;
	}
	std::sort(sorted.begin(), sorted.end());
	if (sorted != expected)
	{
		why = label + " content=" + vec_str(sorted) + " want=" + vec_str(expected);
		return false;
	}
	if (!heap.validate())
	{
		why = label + " validate=false";
		return false;
	}
	return true;
}

template <typename Heap>
static bool meldable_drain_check(Heap &heap, std::multiset<long long> &model, const std::string &label, std::string &why)
{
	while (!model.empty())
	{
		long long expected = *model.begin();
		long long got = 0;

		if (!heap.pop(got))
		{
			why = label + " drain pop failed";
			return false;
		}
		if (got != expected)
		{
			why = label + " drain got=" + num(got) + " want=" + num(expected);
			return false;
		}
		model.erase(model.begin());
		if (!heap.validate())
		{
			why = label + " drain validate=false";
			return false;
		}
	}
	if (!heap.empty() || heap.size() != 0 || !heap.validate())
	{
		why = label + " drain not empty";
		return false;
	}
	{
		long long sentinel = -777;

		if (heap.pop(sentinel) || sentinel != -777 || heap.top(sentinel))
		{
			why = label + " drain empty pop/top";
			return false;
		}
	}
	if (!heap.to_vector().empty())
	{
		why = label + " drain to_vector non-empty";
		return false;
	}
	return true;
}

template <typename Heap>
static void meldable_fuzz(const std::string &name, int seed, int steps, Rng &rng)
{
	const std::string group = "heaps";
	Heap a;
	Heap b;
	std::multiset<long long> ma;
	std::multiset<long long> mb;
	bool broken = false;
	std::string why;
	int clear_step = (steps >= 9) ? steps / 3 : -1;

	meldable_check_empty(a, "A", why);
	meldable_check_empty(b, "B", why);
	check(why.empty(), seed, group, name + " initial empty: " + why);
	if (!why.empty()) broken = true;

	for (int step = 0; step < steps && !broken; ++step)
	{
		if (step == clear_step)
		{
			a.clear();
			ma.clear();
			why.clear();
			meldable_check_empty(a, "A after clear", why);
			check(why.empty(), seed, group, name + " step=" + num(step) + " clear: " + why);
			if (!why.empty()) broken = true;
			continue;
		}
		bool second = rng.chance(1, 2);
		Heap *heap = second ? &b : &a;
		std::multiset<long long> *model = second ? &mb : &ma;
		Heap *other = second ? &a : &b;
		std::multiset<long long> *other_model = second ? &ma : &mb;
		std::string heap_name = second ? "B" : "A";
		std::string desc = name + " " + heap_name + " step=" + num(step);
		int op = (int)rng.below(12);

		why.clear();
		if (op <= 3)
		{
			long long value = rng.between(-20, 20);
			bool ok = heap->push(value);

			desc += " push=" + num(value);
			if (!ok) note(why, "push returned false");
			model->insert(value);
		}
		else if (op <= 5)
		{
			long long got = 0;
			bool expected = !model->empty();
			bool ok = heap->pop(got);

			if (ok != expected)
			{
				note(why, "pop expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(ok ? "true" : "false"));
				broken = true;
			}
			else if (expected)
			{
				long long want = *model->begin();

				if (got != want) note(why, "pop got=" + num(got) + " want=" + num(want));
				model->erase(model->begin());
			}
		}
		else if (op == 6)
		{
			long long got = 0;
			bool expected = !model->empty();
			bool ok = heap->top(got);

			if (ok != expected)
			{
				note(why, "top expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(ok ? "true" : "false"));
			}
			else if (expected)
			{
				long long want = *model->begin();

				if (got != want) note(why, "top got=" + num(got) + " want=" + num(want));
			}
		}
		else if (op == 7 || op == 8)
		{
			std::string target = second ? "A" : "B";
			bool ok = heap->merge(*other);
			size_t expected_target = model->size() + other_model->size();

			desc += " merge " + heap_name + "<-" + target;
			if (!ok) note(why, "merge returned false");
			for (std::multiset<long long>::const_iterator it = other_model->begin(); it != other_model->end(); ++it) model->insert(*it);
			other_model->clear();
			if (heap->size() != expected_target) note(why, "merge target size=" + unum((unsigned long long)heap->size()) + " want=" + unum((unsigned long long)expected_target));
			if (!other->empty() || other->size() != 0 || !other->validate()) note(why, "merge source not empty/valid");
		}
		else if (op == 9)
		{
			size_t before = heap->size();
			bool ok = heap->merge(*heap);

			desc += " self-merge " + heap_name;
			if (!ok) note(why, "self merge returned false");
			if (heap->size() != before) note(why, "self merge changed size");
		}
		else if (op == 10)
		{
			std::string cwhy;

			if (!meldable_content_check(a, ma, "A", cwhy)) note(why, cwhy);
			if (!meldable_content_check(b, mb, "B", cwhy)) note(why, cwhy);
			desc += " to_vector";
		}
		else
		{
			heap->clear();
			model->clear();
			desc += " clear " + heap_name;
		}

		if (!broken)
		{
			if (a.size() != ma.size()) note(why, "A size=" + unum((unsigned long long)a.size()) + " want=" + unum((unsigned long long)ma.size()));
			if (b.size() != mb.size()) note(why, "B size=" + unum((unsigned long long)b.size()) + " want=" + unum((unsigned long long)mb.size()));
			if (!a.validate()) note(why, "A validate=false");
			if (!b.validate()) note(why, "B validate=false");
			{
				long long got = 0;
				bool expected = !ma.empty();
				bool ok = a.top(got);

				if (ok != expected || (expected && got != *ma.begin())) note(why, "A top mismatch got=" + num(got));
				got = 0;
				expected = !mb.empty();
				ok = b.top(got);
				if (ok != expected || (expected && got != *mb.begin())) note(why, "B top mismatch got=" + num(got));
			}
			if (!why.empty()) broken = true;
		}
		check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));

		if (!broken && (step + 1) % 15 == 0)
		{
			std::string cwhy;
			bool ok = meldable_content_check(a, ma, "A", cwhy) && meldable_content_check(b, mb, "B", cwhy);

			check(ok, seed, group, name + " step=" + num(step) + " periodic to_vector: " + cwhy);
			if (!ok)
			{
				std::string cwhy2;

				if (!meldable_content_check(a, ma, "A", cwhy2) || !meldable_content_check(b, mb, "B", cwhy2)) broken = true;
			}
		}
		if (!broken && (step + 1) % 30 == 0)
		{
			std::string cwhy;
			bool ok = true;
			Heap copy(a);
			std::multiset<long long> cm = ma;

			if (!meldable_content_check(copy, cm, "copy", cwhy)) ok = false;
			if (ok)
			{
				long long value = 12345;

				if (!copy.push(value)) ok = false;
				cm.insert(value);
				if (ok && !meldable_content_check(copy, cm, "copy+push", cwhy)) ok = false;
				if (ok && !meldable_content_check(a, ma, "A after copy push", cwhy)) ok = false;
			}
			if (ok)
			{
				Heap assigned;

				assigned = b;
				assigned = assigned;
				if (!meldable_content_check(assigned, mb, "assigned", cwhy)) ok = false;
				if (ok && !meldable_content_check(b, mb, "B after assign", cwhy)) ok = false;
			}
			check(ok, seed, group, name + " step=" + num(step) + " copy: " + cwhy);
			if (!ok)
			{
				std::string cwhy2;

				if (!meldable_content_check(a, ma, "A", cwhy2) || !meldable_content_check(b, mb, "B", cwhy2)) broken = true;
			}
		}
	}

	if (!broken)
	{
		std::string dwhy;
		bool ok = meldable_drain_check(a, ma, "A", dwhy) && meldable_drain_check(b, mb, "B", dwhy);

		check(ok, seed, group, name + " final drain: " + dwhy);
	}
}

static void run_heaps(int seed, int steps)
{
	{
		Rng rng(seed_for(seed, 0x2001ULL));

		heap_binary_fuzz(seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x2002ULL));

		meldable_fuzz<Ctree_leftist>("leftist", seed, steps, rng);
	}
	{
		Rng rng(seed_for(seed, 0x2003ULL));

		meldable_fuzz<Ctree_skew>("skew", seed, steps, rng);
	}
}

// ---------------------------------------------------------------------
// Group 3: LCA (binary lifting) and RMQ (Euler tour sparse table)
// ---------------------------------------------------------------------

static void lca_rmq_euler_check(Ctree_rmq &rmq, const std::vector<tree_node *> &nodes, tree_node *root, std::string &why)
{
	std::vector<tree_node *> euler;

	euler.push_back(nullptr);
	if (!rmq.euler(euler))
	{
		why = "euler returned false";
		return;
	}
	if (euler.size() != nodes.size() * 2 - 1)
	{
		why = "euler size=" + unum((unsigned long long)euler.size()) + " want=" + unum((unsigned long long)(nodes.size() * 2 - 1));
		return;
	}
	if (euler.front() != root || euler.back() != root)
	{
		why = "euler endpoints mismatch";
		return;
	}
	for (size_t i = 1; i < euler.size(); ++i)
	{
		int d1 = Ctree_algo::depth(euler[i - 1]);
		int d2 = Ctree_algo::depth(euler[i]);

		if (d1 < 0 || d2 < 0 || std::abs(d1 - d2) != 1)
		{
			why = "euler adjacent depth mismatch at " + unum((unsigned long long)i);
			return;
		}
	}
	for (size_t i = 0; i < euler.size(); ++i)
	{
		if (std::find(nodes.begin(), nodes.end(), euler[i]) == nodes.end())
		{
			why = "euler contains unknown node at " + unum((unsigned long long)i);
			return;
		}
	}
}

static void lca_rmq_extra_check(Ctree_lca &lca, tree_node *a, tree_node *b,
	const std::vector<tree_node *> &nodes, Rng &rng, std::string &why)
{
	std::vector<tree_node *> path;
	std::vector<tree_node *> got;
	int depth_a;
	int target;
	size_t k;
	tree_node *want_k;
	tree_node *want_anc;
	tree_node *want_at_depth;
	tree_node *x;

	if (!Ctree_algo::path_between(a, b, path) || path.empty())
	{
		note(why, "model path failed");
		return;
	}
	got.push_back(nullptr);
	if (!lca.path(a, b, got) || got != path) note(why, "path mismatch");
	k = (size_t)rng.below((unsigned long long)(path.size() + 1));
	want_k = (k < path.size()) ? path[k] : nullptr;
	if (lca.path_kth(a, b, k) != want_k) note(why, "path_kth(" + unum((unsigned long long)k) + ") mismatch");
	depth_a = Ctree_algo::depth(a);
	k = (size_t)rng.below((unsigned long long)(depth_a + 3));
	want_anc = a;
	if (k > (size_t)depth_a) want_anc = nullptr;
	else
	{
		for (size_t i = 0; i < k; ++i) want_anc = want_anc->parent;
	}
	if (lca.kth_ancestor(a, k) != want_anc) note(why, "kth_ancestor(" + unum((unsigned long long)k) + ") mismatch");
	target = (int)rng.below((unsigned long long)(depth_a + 3)) - 1;
	want_at_depth = nullptr;
	if (target >= 0 && target <= depth_a)
	{
		want_at_depth = a;
		for (int i = 0; i < depth_a - target; ++i) want_at_depth = want_at_depth->parent;
	}
	if (lca.node_at_depth(a, target) != want_at_depth) note(why, "node_at_depth(" + num(target) + ") mismatch");
	x = nodes[(size_t)rng.below((unsigned long long)nodes.size())];
	if (lca.on_path(x, a, b) != (std::find(path.begin(), path.end(), x) != path.end())) note(why, "on_path mismatch");
	if (lca.on_path(nullptr, a, b)) note(why, "on_path(nullptr) true");
}

static void run_lca_rmq(int seed, int steps)
{
	const std::string group = "lca_rmq";
	Rng rng(seed_for(seed, 0x3001ULL));
	Ctree tree;
	std::vector<tree_node *> nodes;
	int n = 40 + (int)rng.below(41);
	tree_node *root;
	int want_max_depth = 0;

	root = tree.new_root(rng.between(-20, 20), random_label(rng, 4));
	nodes.push_back(root);
	for (int i = 1; i < n; ++i)
	{
		int parent = (int)rng.below((unsigned long long)i);
		tree_node *node = tree.new_child(nodes[(size_t)parent], rng.between(-20, 20), random_label(rng, 4));

		nodes.push_back(node);
	}
	for (int i = 0; i < n; ++i)
	{
		int d = Ctree_algo::depth(nodes[(size_t)i]);

		if (d > want_max_depth) want_max_depth = d;
	}
	{
		Ctree_lca lca(root);
		Ctree_rmq rmq(root);
		bool broken = false;
		std::string why;
		bool ok = true;

		if (lca.empty() || rmq.empty()) note(why, "empty index");
		if (lca.size() != (size_t)n) note(why, "lca size=" + unum((unsigned long long)lca.size()) + " want=" + num(n));
		if (rmq.size() != (size_t)n) note(why, "rmq size=" + unum((unsigned long long)rmq.size()) + " want=" + num(n));
		if (lca.root() != root) note(why, "lca root mismatch");
		if (rmq.root() != root) note(why, "rmq root mismatch");
		if (lca.max_depth() != want_max_depth) note(why, "lca max_depth=" + num(lca.max_depth()) + " want=" + num(want_max_depth));
		if (rmq.max_depth() != want_max_depth) note(why, "rmq max_depth=" + num(rmq.max_depth()) + " want=" + num(want_max_depth));
		if (rmq.euler_size() != (size_t)(2 * n - 1)) note(why, "rmq euler_size mismatch");
		for (int i = 0; i < n; ++i)
		{
			int d = Ctree_algo::depth(nodes[(size_t)i]);

			if (!lca.contains(nodes[(size_t)i])) ok = false;
			if (!rmq.contains(nodes[(size_t)i])) ok = false;
			if (lca.depth(nodes[(size_t)i]) != d) ok = false;
			if (rmq.depth(nodes[(size_t)i]) != d) ok = false;
		}
		if (!ok) note(why, "contains/depth mismatch");
		check(why.empty(), seed, group, "lca_rmq initial state: " + why);
		if (!why.empty()) broken = true;

		if (!broken)
		{
			Ctree other;
			tree_node *unknown = other.new_root(77, "unknown");

			why.clear();
			if (lca.contains(unknown) || rmq.contains(unknown)) note(why, "contains unknown");
			if (lca.depth(unknown) != -1 || rmq.depth(unknown) != -1) note(why, "depth unknown");
			if (lca.lca(unknown, nodes[0]) != nullptr || lca.lca(nodes[0], unknown) != nullptr) note(why, "lca unknown");
			if (rmq.lca(unknown, nodes[0]) != nullptr || rmq.lca(nodes[0], unknown) != nullptr) note(why, "rmq lca unknown");
			if (lca.lca(nullptr, nodes[0]) != nullptr || rmq.lca(nullptr, nodes[0]) != nullptr) note(why, "null lca");
			if (lca.distance(unknown, nodes[0]) != -1 || rmq.distance(unknown, nodes[0]) != -1) note(why, "unknown distance");
			if (lca.distance(nullptr, nodes[0]) != -1 || rmq.distance(nullptr, nodes[0]) != -1) note(why, "null distance");
			if (lca.depth(nullptr) != -1 || rmq.depth(nullptr) != -1) note(why, "null depth");
			if (lca.contains(nullptr) || rmq.contains(nullptr)) note(why, "contains nullptr");
			check(why.empty(), seed, group, "lca_rmq unknown/cross-tree: " + why);
		}
		if (!broken)
		{
			why.clear();
			lca_rmq_euler_check(rmq, nodes, root, why);
			check(why.empty(), seed, group, "lca_rmq euler: " + why);
		}
		if (broken) return;

		for (int step = 0; step < steps; ++step)
		{
			int ia = (int)rng.below((unsigned long long)n);
			int ib = (int)rng.below((unsigned long long)n);
			tree_node *a = nodes[(size_t)ia];
			tree_node *b = nodes[(size_t)ib];
			tree_node *want_lca = Ctree_algo::lca(a, b);
			int want_dist = Ctree_algo::distance(a, b);
			int want_da = Ctree_algo::depth(a);
			int want_db = Ctree_algo::depth(b);
			std::string desc = "lca_rmq step=" + num(step) + " a=" + num(ia) + " b=" + num(ib);

			why.clear();
			if (want_lca == nullptr) note(why, "model lca null on connected tree");
			if (lca.lca(a, b) != want_lca) note(why, "lca.lca mismatch");
			if (rmq.lca(a, b) != want_lca) note(why, "rmq.lca mismatch");
			if (lca.lca(a, b) != rmq.lca(a, b)) note(why, "lca vs rmq lca mismatch");
			if (lca.distance(a, b) != want_dist) note(why, "lca.distance=" + num(lca.distance(a, b)) + " want=" + num(want_dist));
			if (rmq.distance(a, b) != want_dist) note(why, "rmq.distance=" + num(rmq.distance(a, b)) + " want=" + num(want_dist));
			if (lca.distance(a, b) != rmq.distance(a, b)) note(why, "lca vs rmq distance mismatch");
			if (lca.depth(a) != want_da || rmq.depth(a) != want_da || want_da != Ctree_algo::depth(a)) note(why, "depth(a) mismatch");
			if (lca.depth(b) != want_db || rmq.depth(b) != want_db) note(why, "depth(b) mismatch");
			check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));

			if ((step + 1) % 4 == 0)
			{
				std::string ewhy;

				lca_rmq_extra_check(lca, a, b, nodes, rng, ewhy);
				check(ewhy.empty(), seed, group, desc + " extra: " + ewhy);
			}
		}
		{
			why.clear();
			if (lca.size() != (size_t)n || rmq.size() != (size_t)n || lca.root() != root || rmq.root() != root ||
				lca.max_depth() != want_max_depth || rmq.max_depth() != want_max_depth)
			{
				note(why, "final state mismatch");
			}
			check(why.empty(), seed, group, "lca_rmq final state: " + why);
		}
	}
}

// ---------------------------------------------------------------------
// Group 4: Heavy-light decomposition
// ---------------------------------------------------------------------

static void hld_aggregate(const std::vector<tree_node *> &subset,
	const std::map<const tree_node *, int> &index, const std::vector<long long> &values,
	long long &sum, long long &mn, long long &mx)
{
	sum = 0;
	mn = LLONG_MAX;
	mx = LLONG_MIN;
	for (size_t i = 0; i < subset.size(); ++i)
	{
		std::map<const tree_node *, int>::const_iterator it = index.find(subset[i]);
		long long value = (it == index.end()) ? 0 : values[(size_t)it->second];

		sum += value;
		if (value < mn) mn = value;
		if (value > mx) mx = value;
	}
}

static bool hld_full_check(Ctree_hld &hld, const std::vector<tree_node *> &nodes,
	const std::vector<long long> &values, std::string &why)
{
	if (hld.size() != nodes.size())
	{
		why = "size=" + unum((unsigned long long)hld.size()) + " want=" + unum((unsigned long long)nodes.size());
		return false;
	}
	for (size_t i = 0; i < nodes.size(); ++i)
	{
		long long got = 0;
		int want_depth = Ctree_algo::depth(nodes[i]);
		size_t want_sub = Ctree_algo::subtree_size(nodes[i]);

		if (!hld.contains(nodes[i]))
		{
			why = "contains=false at " + unum((unsigned long long)i);
			return false;
		}
		if (hld.depth(nodes[i]) != want_depth)
		{
			why = "depth=" + num(hld.depth(nodes[i])) + " want=" + num(want_depth) + " at " + unum((unsigned long long)i);
			return false;
		}
		if (hld.subtree_size(nodes[i]) != want_sub)
		{
			why = "subtree_size=" + unum((unsigned long long)hld.subtree_size(nodes[i])) + " want=" + unum((unsigned long long)want_sub) + " at " + unum((unsigned long long)i);
			return false;
		}
		if (!hld.value_at(nodes[i], got) || got != values[i])
		{
			why = "value_at=" + num(got) + " want=" + num(values[i]) + " at " + unum((unsigned long long)i);
			return false;
		}
	}
	return true;
}

static bool hld_copy_check(Ctree_hld &hld, const std::vector<tree_node *> &nodes,
	const std::vector<long long> &values, const std::map<const tree_node *, int> &index,
	Rng &rng, std::string &why)
{
	Ctree_hld copy(hld);
	std::vector<tree_node *> path;
	long long got = 0;
	long long sum = 0;
	long long mn = 0;
	long long mx = 0;
	int ia = (int)rng.below((unsigned long long)nodes.size());
	int ib = (int)rng.below((unsigned long long)nodes.size());

	if (copy.size() != nodes.size())
	{
		why = "copy size mismatch";
		return false;
	}
	for (size_t i = 0; i < nodes.size(); ++i)
	{
		if (!copy.value_at(nodes[i], got) || got != values[i])
		{
			why = "copy value mismatch at " + unum((unsigned long long)i);
			return false;
		}
	}
	Ctree_algo::path_between(nodes[(size_t)ia], nodes[(size_t)ib], path);
	hld_aggregate(path, index, values, sum, mn, mx);
	if (!copy.path_sum(nodes[(size_t)ia], nodes[(size_t)ib], got) || got != sum)
	{
		why = "copy path_sum mismatch";
		return false;
	}
	got = 0;
	if (!copy.path_min(nodes[(size_t)ia], nodes[(size_t)ib], got) || got != mn)
	{
		why = "copy path_min mismatch";
		return false;
	}
	got = 0;
	if (!copy.path_max(nodes[(size_t)ia], nodes[(size_t)ib], got) || got != mx)
	{
		why = "copy path_max mismatch";
		return false;
	}
	if (!copy.point_add(nodes[(size_t)ia], 7))
	{
		why = "copy point_add failed";
		return false;
	}
	if (!copy.value_at(nodes[(size_t)ia], got) || got != values[(size_t)ia] + 7)
	{
		why = "copy point_add value mismatch";
		return false;
	}
	if (!copy.path_sum(nodes[(size_t)ia], nodes[(size_t)ib], got) || got != sum + 7)
	{
		why = "copy path_sum after add mismatch";
		return false;
	}
	if (!hld.value_at(nodes[(size_t)ia], got) || got != values[(size_t)ia])
	{
		why = "original affected by copy";
		return false;
	}
	if (!hld.path_sum(nodes[(size_t)ia], nodes[(size_t)ib], got) || got != sum)
	{
		why = "original path affected by copy";
		return false;
	}
	return true;
}

static void run_hld(int seed, int steps)
{
	const std::string group = "hld";
	Rng rng(seed_for(seed, 0x4001ULL));
	Ctree tree;
	std::vector<tree_node *> nodes;
	std::map<const tree_node *, int> index;
	std::vector<long long> values;
	int n = 30 + (int)rng.below(31);
	tree_node *root;
	int want_max_depth = 0;
	bool broken = false;
	std::string why;

	root = tree.new_root(rng.between(-20, 20), random_label(rng, 3));
	nodes.push_back(root);
	index[root] = 0;
	values.push_back(root->value);
	for (int i = 1; i < n; ++i)
	{
		int parent = (int)rng.below((unsigned long long)i);
		tree_node *node = tree.new_child(nodes[(size_t)parent], rng.between(-20, 20), random_label(rng, 3));

		nodes.push_back(node);
		index[node] = i;
		values.push_back(node->value);
	}
	for (int i = 0; i < n; ++i)
	{
		int d = Ctree_algo::depth(nodes[(size_t)i]);

		if (d > want_max_depth) want_max_depth = d;
	}
	{
		Ctree_hld hld(root);

		if (hld.empty() || hld.size() != (size_t)n || hld.root() != root || hld.max_depth() != want_max_depth)
		{
			note(why, "initial index mismatch");
		}
		for (int i = 0; i < n; ++i)
		{
			int d = Ctree_algo::depth(nodes[(size_t)i]);
			size_t sub = Ctree_algo::subtree_size(nodes[(size_t)i]);

			if (!hld.contains(nodes[(size_t)i])) note(why, "contains=false at " + num(i));
			if (hld.depth(nodes[(size_t)i]) != d) note(why, "depth mismatch at " + num(i));
			if (hld.subtree_size(nodes[(size_t)i]) != sub) note(why, "subtree_size mismatch at " + num(i));
		}
		check(why.empty(), seed, group, "hld initial state: " + why);
		if (!why.empty()) broken = true;

		if (!broken)
		{
			Ctree other;
			tree_node *unknown = other.new_root(77, "unknown");
			std::vector<tree_node *> path;
			long long sentinel = -333;
			long long out = sentinel;
			bool ok = true;

			ok = ok && !hld.contains(unknown);
			ok = ok && !hld.contains(nullptr);
			ok = ok && hld.depth(unknown) == -1 && hld.depth(nullptr) == -1;
			ok = ok && hld.subtree_size(unknown) == 0 && hld.subtree_size(nullptr) == 0;
			ok = ok && hld.lca(unknown, nodes[0]) == nullptr && hld.lca(nodes[0], unknown) == nullptr;
			ok = ok && hld.lca(nullptr, nodes[0]) == nullptr;
			ok = ok && hld.distance(unknown, nodes[0]) == -1 && hld.distance(nullptr, nodes[0]) == -1;
			ok = ok && hld.kth_ancestor(unknown, 0) == nullptr && hld.kth_ancestor(nullptr, 0) == nullptr;
			ok = ok && hld.kth_on_path(unknown, nodes[0], 0) == nullptr && hld.kth_on_path(nodes[0], unknown, 0) == nullptr;
			ok = ok && !hld.on_path(unknown, nodes[0], nodes[0]) && !hld.on_path(nullptr, nodes[0], nodes[0]);
			path.push_back(nullptr);
			ok = ok && !hld.path_nodes(unknown, nodes[0], path) && path.empty() && !hld.path_nodes(nullptr, nodes[0], path) && path.empty();
			out = sentinel;
			ok = ok && !hld.path_sum(unknown, nodes[0], out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.path_sum(nodes[0], unknown, out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.path_min(unknown, nodes[0], out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.path_max(unknown, nodes[0], out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.path_add(unknown, nodes[0], 1) && !hld.path_add(nodes[0], unknown, 1);
			ok = ok && !hld.point_set(unknown, 1) && !hld.point_add(unknown, 1);
			ok = ok && !hld.value_at(unknown, out);
			out = sentinel;
			ok = ok && !hld.subtree_sum(unknown, out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.subtree_min(unknown, out) && out == sentinel;
			out = sentinel;
			ok = ok && !hld.subtree_max(unknown, out) && out == sentinel;
			ok = ok && !hld.subtree_add(unknown, 1);
			if (!ok) note(why, "unknown/cross-tree query mismatch");
			check(ok, seed, group, "hld unknown/cross-tree: " + why);
		}
		if (!broken)
		{
			std::string cwhy;
			bool cok = hld_copy_check(hld, nodes, values, index, rng, cwhy);

			check(cok, seed, group, "hld copy snapshot: " + cwhy);
			if (!cok)
			{
				std::string owhy;

				if (!hld_full_check(hld, nodes, values, owhy)) broken = true;
			}
		}
		if (broken) return;

		for (int step = 0; step < steps && !broken; ++step)
		{
			int ia = (int)rng.below((unsigned long long)n);
			int ib = (int)rng.below((unsigned long long)n);
			tree_node *x = nodes[(size_t)ia];
			tree_node *y = nodes[(size_t)ib];
			int op = (int)rng.below(8);
			long long delta = rng.between(-10, 10);
			std::string desc = "hld step=" + num(step) + " op=" + num(op) + " x=" + num(ia) + " y=" + num(ib);
			std::vector<tree_node *> path;
			std::vector<tree_node *> sub;
			long long sum = 0;
			long long mn = 0;
			long long mx = 0;
			long long got = 0;

			why.clear();
			if (op == 0)
			{
				bool ok = hld.point_set(x, delta);

				if (!ok)
				{
					note(why, "point_set returned false");
					broken = true;
				}
				else
				{
					values[(size_t)ia] = delta;
					if (!hld.value_at(x, got) || got != delta) note(why, "point_set value_at=" + num(got) + " want=" + num(delta));
				}
			}
			else if (op == 1)
			{
				bool ok = hld.point_add(x, delta);

				if (!ok)
				{
					note(why, "point_add returned false");
					broken = true;
				}
				else
				{
					values[(size_t)ia] += delta;
					if (!hld.value_at(x, got) || got != values[(size_t)ia]) note(why, "point_add value_at=" + num(got) + " want=" + num(values[(size_t)ia]));
				}
			}
			else if (op == 2)
			{
				std::vector<tree_node *> got_path;

				Ctree_algo::path_between(x, y, path);
				hld_aggregate(path, index, values, sum, mn, mx);
				got_path.push_back(nullptr);
				if (!hld.path_nodes(x, y, got_path) || got_path != path) note(why, "path_nodes mismatch");
				if (!hld.path_sum(x, y, got) || got != sum) note(why, "path_sum=" + num(got) + " want=" + num(sum));
				got = 0;
				if (!hld.path_min(x, y, got) || got != mn) note(why, "path_min=" + num(got) + " want=" + num(mn));
				got = 0;
				if (!hld.path_max(x, y, got) || got != mx) note(why, "path_max=" + num(got) + " want=" + num(mx));
				{
					int pi = (int)rng.below((unsigned long long)path.size());
					int ri = (int)rng.below((unsigned long long)n);
					bool want_on = std::find(path.begin(), path.end(), nodes[(size_t)ri]) != path.end();

					if (!hld.on_path(path[(size_t)pi], x, y)) note(why, "on_path(path node) false");
					if (hld.on_path(nodes[(size_t)ri], x, y) != want_on) note(why, "on_path mismatch");
				}
			}
			else if (op == 3)
			{
				bool ok = hld.path_add(x, y, delta);

				Ctree_algo::path_between(x, y, path);
				if (!ok)
				{
					note(why, "path_add returned false");
					broken = true;
				}
				else
				{
					for (size_t i = 0; i < path.size(); ++i) values[(size_t)index[path[i]]] += delta;
					hld_aggregate(path, index, values, sum, mn, mx);
					if (!hld.path_sum(x, y, got) || got != sum) note(why, "path_add sum=" + num(got) + " want=" + num(sum));
					got = 0;
					if (!hld.path_min(x, y, got) || got != mn) note(why, "path_add min=" + num(got) + " want=" + num(mn));
					got = 0;
					if (!hld.path_max(x, y, got) || got != mx) note(why, "path_add max=" + num(got) + " want=" + num(mx));
					got = 0;
					if (!hld.value_at(x, got) || got != values[(size_t)ia]) note(why, "path_add value_at x mismatch");
				}
			}
			else if (op == 4)
			{
				Ctree_algo::preorder(x, sub);
				hld_aggregate(sub, index, values, sum, mn, mx);
				if (hld.subtree_size(x) != sub.size()) note(why, "subtree_size=" + unum((unsigned long long)hld.subtree_size(x)) + " want=" + unum((unsigned long long)sub.size()));
				if (!hld.subtree_sum(x, got) || got != sum) note(why, "subtree_sum=" + num(got) + " want=" + num(sum));
				got = 0;
				if (!hld.subtree_min(x, got) || got != mn) note(why, "subtree_min=" + num(got) + " want=" + num(mn));
				got = 0;
				if (!hld.subtree_max(x, got) || got != mx) note(why, "subtree_max=" + num(got) + " want=" + num(mx));
			}
			else if (op == 5)
			{
				bool ok = hld.subtree_add(x, delta);

				Ctree_algo::preorder(x, sub);
				if (!ok)
				{
					note(why, "subtree_add returned false");
					broken = true;
				}
				else
				{
					for (size_t i = 0; i < sub.size(); ++i) values[(size_t)index[sub[i]]] += delta;
					hld_aggregate(sub, index, values, sum, mn, mx);
					if (!hld.subtree_sum(x, got) || got != sum) note(why, "subtree_add sum=" + num(got) + " want=" + num(sum));
					got = 0;
					if (!hld.subtree_min(x, got) || got != mn) note(why, "subtree_add min=" + num(got) + " want=" + num(mn));
					got = 0;
					if (!hld.subtree_max(x, got) || got != mx) note(why, "subtree_add max=" + num(got) + " want=" + num(mx));
					got = 0;
					if (!hld.value_at(x, got) || got != values[(size_t)ia]) note(why, "subtree_add value_at x mismatch");
				}
			}
			else if (op == 6)
			{
				std::vector<tree_node *> got_path;
				tree_node *want_lca = Ctree_algo::lca(x, y);
				int want_dist = Ctree_algo::distance(x, y);
				int depth_x = Ctree_algo::depth(x);
				size_t k = (size_t)rng.below((unsigned long long)(depth_x + 2));
				tree_node *want_anc = x;
				tree_node *want_k;

				if (k > (size_t)depth_x) want_anc = nullptr;
				else
				{
					for (size_t i = 0; i < k; ++i) want_anc = want_anc->parent;
				}
				Ctree_algo::path_between(x, y, path);
				got_path.push_back(nullptr);
				if (hld.lca(x, y) != want_lca) note(why, "lca mismatch");
				if (hld.distance(x, y) != want_dist) note(why, "distance=" + num(hld.distance(x, y)) + " want=" + num(want_dist));
				if (hld.kth_ancestor(x, k) != want_anc) note(why, "kth_ancestor mismatch");
				k = (size_t)rng.below((unsigned long long)(path.size() + 1));
				want_k = (k < path.size()) ? path[k] : nullptr;
				if (hld.kth_on_path(x, y, k) != want_k) note(why, "kth_on_path mismatch");
				if (!hld.path_nodes(x, y, got_path) || got_path != path) note(why, "topology path_nodes mismatch");
				if (hld.depth(x) != depth_x) note(why, "topology depth mismatch");
				if (hld.subtree_size(x) != Ctree_algo::subtree_size(x)) note(why, "topology subtree_size mismatch");
			}
			else
			{
				int depth_x = Ctree_algo::depth(x);
				size_t k = (size_t)rng.below((unsigned long long)(depth_x + 2));
				tree_node *want_anc = x;
				long long v = 0;

				if (k > (size_t)depth_x) want_anc = nullptr;
				else
				{
					for (size_t i = 0; i < k; ++i) want_anc = want_anc->parent;
				}
				if (!hld.value_at(x, v) || v != values[(size_t)ia]) note(why, "value_at=" + num(v) + " want=" + num(values[(size_t)ia]));
				if (hld.kth_ancestor(x, k) != want_anc) note(why, "kth_ancestor mismatch");
			}

			if (!broken)
			{
				long long post = 0;

				if (!hld.value_at(x, post) || post != values[(size_t)ia])
				{
					note(why, "post value_at x mismatch");
					broken = true;
				}
			}
			if (!broken && (step + 1) % 10 == 0)
			{
				std::string fwhy;

				if (!hld_full_check(hld, nodes, values, fwhy))
				{
					note(why, fwhy);
					broken = true;
				}
			}
			check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));
		}
		if (!broken)
		{
			std::string fwhy;
			bool fok = hld_full_check(hld, nodes, values, fwhy);

			check(fok, seed, group, "hld final state: " + fwhy);
		}
	}
}

// ---------------------------------------------------------------------
// Group 5: Link-cut tree dynamic forest differential
// ---------------------------------------------------------------------

static void lct_comp_bfs(const std::vector<std::set<int> > &adj, int start, std::vector<int> &comp)
{
	std::vector<char> seen(adj.size(), 0);
	std::queue<int> queue;

	comp.clear();
	seen[(size_t)start] = 1;
	queue.push(start);
	while (!queue.empty())
	{
		int u = queue.front();

		queue.pop();
		comp.push_back(u);
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			if (!seen[(size_t)*it])
			{
				seen[(size_t)*it] = 1;
				queue.push(*it);
			}
		}
	}
}

static bool lct_brute_connected(const std::vector<std::set<int> > &adj, int a, int b)
{
	std::vector<char> seen(adj.size(), 0);
	std::queue<int> queue;

	if (a == b) return true;
	seen[(size_t)a] = 1;
	queue.push(a);
	while (!queue.empty())
	{
		int u = queue.front();

		queue.pop();
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			int v = *it;

			if (v == b) return true;
			if (!seen[(size_t)v])
			{
				seen[(size_t)v] = 1;
				queue.push(v);
			}
		}
	}
	return false;
}

static bool lct_brute_path(const std::vector<std::set<int> > &adj, int a, int b, std::vector<int> &path)
{
	const int n = (int)adj.size();
	std::vector<int> parent((size_t)n, -1);
	std::vector<char> seen((size_t)n, 0);
	std::queue<int> queue;
	int cur;

	path.clear();
	seen[(size_t)a] = 1;
	queue.push(a);
	while (!queue.empty())
	{
		int u = queue.front();

		queue.pop();
		if (u == b) break;
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			int v = *it;

			if (!seen[(size_t)v])
			{
				seen[(size_t)v] = 1;
				parent[(size_t)v] = u;
				queue.push(v);
			}
		}
	}
	if (!seen[(size_t)b]) return false;
	cur = b;
	while (cur != -1)
	{
		path.push_back(cur);
		if (cur == a) break;
		cur = parent[(size_t)cur];
	}
	std::reverse(path.begin(), path.end());
	return !path.empty() && path.front() == a;
}

static int lct_brute_lca(const std::vector<std::set<int> > &adj, int root, int a, int b)
{
	const int n = (int)adj.size();
	std::vector<int> parent((size_t)n, -1);
	std::vector<int> depth((size_t)n, 0);
	std::vector<char> seen((size_t)n, 0);
	std::queue<int> queue;

	seen[(size_t)root] = 1;
	queue.push(root);
	while (!queue.empty())
	{
		int u = queue.front();

		queue.pop();
		for (std::set<int>::const_iterator it = adj[(size_t)u].begin(); it != adj[(size_t)u].end(); ++it)
		{
			int v = *it;

			if (!seen[(size_t)v])
			{
				seen[(size_t)v] = 1;
				parent[(size_t)v] = u;
				depth[(size_t)v] = depth[(size_t)u] + 1;
				queue.push(v);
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

static void lct_periodic_check(Ctree_lct &lct, const std::vector<tree_node *> &ns,
	const std::vector<long long> &values, const std::vector<std::set<int> > &adj,
	const std::vector<int> &roots, Rng &rng, std::string &why)
{
	const int n = (int)ns.size();

	if (lct.size() != (size_t)n)
	{
		why = "size=" + unum((unsigned long long)lct.size()) + " want=" + num(n);
		return;
	}
	for (int i = 0; i < n; ++i)
	{
		long long got = 0;

		if (!lct.contains(ns[(size_t)i]))
		{
			why = "contains=false at " + num(i);
			return;
		}
		if (!lct.value_at(ns[(size_t)i], got) || got != values[(size_t)i])
		{
			why = "value_at=" + num(got) + " want=" + num(values[(size_t)i]) + " at " + num(i);
			return;
		}
		if (lct.find_root(ns[(size_t)i]) != ns[(size_t)roots[(size_t)i]])
		{
			why = "find_root mismatch at " + num(i);
			return;
		}
	}
	for (int i = 0; i < n; ++i)
	{
		for (int j = i + 1; j < n; ++j)
		{
			bool want = lct_brute_connected(adj, i, j);
			bool got = lct.connected(ns[(size_t)i], ns[(size_t)j]);

			if (got != want)
			{
				why = "connected(" + num(i) + "," + num(j) + ")=" + std::string(got ? "true" : "false") +
					" want=" + std::string(want ? "true" : "false");
				return;
			}
		}
	}
	for (int round = 0; round < 12; ++round)
	{
		int a = (int)rng.below((unsigned long long)n);
		int b = (int)rng.below((unsigned long long)n);
		bool conn = lct_brute_connected(adj, a, b);
		std::vector<int> bpath;

		if (!conn)
		{
			if (lct.lca(ns[(size_t)a], ns[(size_t)b]) != nullptr)
			{
				why = "lca disconnected non-null";
				return;
			}
			continue;
		}
		{
			int want_lca = lct_brute_lca(adj, roots[(size_t)a], a, b);
			tree_node *got_lca = lct.lca(ns[(size_t)a], ns[(size_t)b]);

			if (want_lca < 0 || got_lca != ns[(size_t)want_lca])
			{
				why = "lca mismatch a=" + num(a) + " b=" + num(b) + " want=" + num(want_lca);
				return;
			}
		}
		if (lct_brute_path(adj, a, b, bpath))
		{
			std::vector<tree_node *> want_nodes;
			std::vector<tree_node *> got_nodes;
			long long sum = 0;
			long long mn = LLONG_MAX;
			long long mx = LLONG_MIN;
			long long out = 0;

			for (size_t i = 0; i < bpath.size(); ++i)
			{
				long long v = values[(size_t)bpath[i]];

				want_nodes.push_back(ns[(size_t)bpath[i]]);
				sum += v;
				if (v < mn) mn = v;
				if (v > mx) mx = v;
			}
			got_nodes.push_back(nullptr);
			if (!lct.path_nodes(ns[(size_t)a], ns[(size_t)b], got_nodes) || got_nodes != want_nodes)
			{
				why = "path_nodes mismatch a=" + num(a) + " b=" + num(b);
				return;
			}
			if (!lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) || out != sum)
			{
				why = "path_sum mismatch a=" + num(a) + " b=" + num(b);
				return;
			}
			out = 0;
			if (!lct.path_min(ns[(size_t)a], ns[(size_t)b], out) || out != mn)
			{
				why = "path_min mismatch a=" + num(a) + " b=" + num(b);
				return;
			}
			out = 0;
			if (!lct.path_max(ns[(size_t)a], ns[(size_t)b], out) || out != mx)
			{
				why = "path_max mismatch a=" + num(a) + " b=" + num(b);
				return;
			}
		}
	}
}

static void run_lct(int seed, int steps)
{
	const std::string group = "lct";
	Rng rng(seed_for(seed, 0x5001ULL));
	int n = 25 + (int)rng.below(16);
	Ctree forest;
	std::vector<tree_node *> ns;
	std::vector<long long> values((size_t)n);
	std::vector<std::set<int> > adj((size_t)n);
	std::vector<int> roots((size_t)n);
	bool broken = false;
	std::string why;

	{
		Ctree_lct empty;
		long long out = -222;
		std::vector<tree_node *> path;

		path.push_back(nullptr);
		if (empty.size() != 0 || empty.contains(nullptr)) note(why, "empty state");
		if (empty.link(nullptr, nullptr) || empty.cut(nullptr, nullptr) || empty.connected(nullptr, nullptr)) note(why, "null link/cut/connected");
		if (empty.find_root(nullptr) != nullptr || empty.make_root(nullptr) || empty.lca(nullptr, nullptr) != nullptr) note(why, "null root/lca");
		if (empty.path_sum(nullptr, nullptr, out) || out != -222) note(why, "null path_sum");
		out = -222;
		if (empty.path_min(nullptr, nullptr, out) || out != -222) note(why, "null path_min");
		out = -222;
		if (empty.path_max(nullptr, nullptr, out) || out != -222) note(why, "null path_max");
		if (empty.path_add(nullptr, nullptr, 1) || empty.point_set(nullptr, 1) || empty.point_add(nullptr, 1)) note(why, "null updates");
		if (empty.value_at(nullptr, out)) note(why, "null value_at true");
		if (empty.path_nodes(nullptr, nullptr, path) || !path.empty()) note(why, "null path_nodes");
		check(why.empty(), seed, group, "lct empty/nulls: " + why);
	}

	for (int i = 0; i < n; ++i)
	{
		tree_node *node = forest.new_root(rng.between(-10, 10), random_label(rng, 2));

		ns.push_back(node);
		values[(size_t)i] = node->value;
		roots[(size_t)i] = i;
	}
	{
		Ctree_lct lct;
		bool ok = true;

		why.clear();

		for (int i = 0; i < n; ++i)
		{
			long long got = 0;

			if (!lct.value_at(ns[(size_t)i], got) || got != values[(size_t)i]) ok = false;
		}
		if (lct.size() != (size_t)n) ok = false;
		for (int i = 0; i < n; ++i)
		{
			if (!lct.contains(ns[(size_t)i])) ok = false;
			if (lct.find_root(ns[(size_t)i]) != ns[(size_t)i]) ok = false;
		}
		if (!ok) note(why, "initial registration mismatch");
		check(why.empty(), seed, group, "lct initial registration: " + why);
		if (!why.empty()) return;

		for (int step = 0; step < steps && !broken; ++step)
		{
			int a = (int)rng.below((unsigned long long)n);
			int b = (int)rng.below((unsigned long long)n);
			int op = (int)rng.below(10);
			long long delta = rng.between(-5, 5);
			std::string desc = "lct step=" + num(step) + " op=" + num(op) + " a=" + num(a) + " b=" + num(b);
			std::vector<int> bpath;
			std::vector<tree_node *> got_nodes;
			std::vector<tree_node *> want_nodes;
			long long out = 0;

			why.clear();
			if (op == 0)
			{
				bool conn = lct_brute_connected(adj, a, b);
				bool expected = !conn;
				bool got = lct.link(ns[(size_t)a], ns[(size_t)b]);

				if (got != expected)
				{
					note(why, "link expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
					broken = true;
				}
				else if (expected)
				{
					std::vector<int> comp;

					lct_comp_bfs(adj, a, comp);
					adj[(size_t)a].insert(b);
					adj[(size_t)b].insert(a);
					for (size_t i = 0; i < comp.size(); ++i) roots[(size_t)comp[i]] = roots[(size_t)b];
				}
				if (!broken)
				{
					if (!lct.connected(ns[(size_t)a], ns[(size_t)b])) note(why, "connected after link");
					if (lct.find_root(ns[(size_t)a]) != ns[(size_t)roots[(size_t)a]]) note(why, "root after link");
					if (lct.find_root(ns[(size_t)b]) != ns[(size_t)roots[(size_t)b]]) note(why, "root b after link");
				}
			}
			else if (op == 1)
			{
				bool has = adj[(size_t)a].count(b) != 0;
				bool got = lct.cut(ns[(size_t)a], ns[(size_t)b]);

				if (got != has)
				{
					note(why, "cut expected=" + std::string(has ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
					broken = true;
				}
				else if (has)
				{
					std::vector<int> ca;
					std::vector<int> cb;

					adj[(size_t)a].erase(b);
					adj[(size_t)b].erase(a);
					lct_comp_bfs(adj, a, ca);
					lct_comp_bfs(adj, b, cb);
					for (size_t i = 0; i < ca.size(); ++i) roots[(size_t)ca[i]] = a;
					for (size_t i = 0; i < cb.size(); ++i) roots[(size_t)cb[i]] = b;
					if (lct.connected(ns[(size_t)a], ns[(size_t)b])) note(why, "connected after cut");
					if (lct.find_root(ns[(size_t)a]) != ns[(size_t)a]) note(why, "root a after cut");
					if (lct.find_root(ns[(size_t)b]) != ns[(size_t)b]) note(why, "root b after cut");
				}
				if (!broken)
				{
					if (lct.find_root(ns[(size_t)a]) != ns[(size_t)roots[(size_t)a]]) note(why, "root mismatch after cut");
					if (lct.find_root(ns[(size_t)b]) != ns[(size_t)roots[(size_t)b]]) note(why, "root b mismatch after cut");
					if (lct.connected(ns[(size_t)a], ns[(size_t)b]) != lct_brute_connected(adj, a, b)) note(why, "connectivity mismatch after cut");
				}
			}
			else if (op == 2)
			{
				bool expected = lct_brute_connected(adj, a, b);
				bool got = lct.connected(ns[(size_t)a], ns[(size_t)b]);

				if (got != expected) note(why, "connected=" + std::string(got ? "true" : "false") + " want=" + std::string(expected ? "true" : "false"));
				if (!lct.connected(ns[(size_t)a], ns[(size_t)a])) note(why, "connected self false");
			}
			else if (op == 3)
			{
				if (lct.find_root(ns[(size_t)a]) != ns[(size_t)roots[(size_t)a]]) note(why, "find_root a mismatch");
				if (lct.find_root(ns[(size_t)b]) != ns[(size_t)roots[(size_t)b]]) note(why, "find_root b mismatch");
			}
			else if (op == 4)
			{
				bool got = lct.make_root(ns[(size_t)a]);

				if (!got)
				{
					note(why, "make_root returned false");
					broken = true;
				}
				else
				{
					std::vector<int> comp;

					lct_comp_bfs(adj, a, comp);
					for (size_t i = 0; i < comp.size(); ++i) roots[(size_t)comp[i]] = a;
					if (lct.find_root(ns[(size_t)a]) != ns[(size_t)a]) note(why, "root not a after make_root");
					if (lct.find_root(ns[(size_t)b]) != ns[(size_t)roots[(size_t)b]]) note(why, "root b after make_root");
				}
			}
			else if (op == 5)
			{
				bool conn = lct_brute_connected(adj, a, b);

				if (conn)
				{
					int want = lct_brute_lca(adj, roots[(size_t)a], a, b);
					tree_node *got = lct.lca(ns[(size_t)a], ns[(size_t)b]);

					if (want < 0 || got != ns[(size_t)want]) note(why, "lca mismatch want=" + num(want));
				}
				else
				{
					if (lct.lca(ns[(size_t)a], ns[(size_t)b]) != nullptr) note(why, "lca disconnected non-null");
				}
			}
			else if (op == 6)
			{
				bool got;

				if ((step & 1) == 0)
				{
					got = lct.point_set(ns[(size_t)a], delta);
					if (got) values[(size_t)a] = delta;
				}
				else
				{
					got = lct.point_add(ns[(size_t)a], delta);
					if (got) values[(size_t)a] += delta;
				}
				if (!got)
				{
					note(why, "point update returned false");
					broken = true;
				}
				else
				{
					out = 0;
					if (!lct.value_at(ns[(size_t)a], out) || out != values[(size_t)a]) note(why, "point value_at=" + num(out) + " want=" + num(values[(size_t)a]));
				}
			}
			else if (op == 7)
			{
				bool conn = lct_brute_connected(adj, a, b);
				bool path_ok = conn && lct_brute_path(adj, a, b, bpath);

				if (path_ok)
				{
					long long sum = 0;
					long long mn = LLONG_MAX;
					long long mx = LLONG_MIN;

					for (size_t i = 0; i < bpath.size(); ++i)
					{
						long long v = values[(size_t)bpath[i]];

						want_nodes.push_back(ns[(size_t)bpath[i]]);
						sum += v;
						if (v < mn) mn = v;
						if (v > mx) mx = v;
					}
					got_nodes.push_back(nullptr);
					if (!lct.path_nodes(ns[(size_t)a], ns[(size_t)b], got_nodes) || got_nodes != want_nodes) note(why, "path_nodes mismatch");
					if (!lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) || out != sum) note(why, "path_sum=" + num(out) + " want=" + num(sum));
					out = 0;
					if (!lct.path_min(ns[(size_t)a], ns[(size_t)b], out) || out != mn) note(why, "path_min=" + num(out) + " want=" + num(mn));
					out = 0;
					if (!lct.path_max(ns[(size_t)a], ns[(size_t)b], out) || out != mx) note(why, "path_max=" + num(out) + " want=" + num(mx));
				}
				else
				{
					long long sentinel = -777;

					out = sentinel;
					if (lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) || out != sentinel) note(why, "disconnected path_sum");
					out = sentinel;
					if (lct.path_min(ns[(size_t)a], ns[(size_t)b], out) || out != sentinel) note(why, "disconnected path_min");
					out = sentinel;
					if (lct.path_max(ns[(size_t)a], ns[(size_t)b], out) || out != sentinel) note(why, "disconnected path_max");
					got_nodes.push_back(nullptr);
					if (lct.path_nodes(ns[(size_t)a], ns[(size_t)b], got_nodes) || !got_nodes.empty()) note(why, "disconnected path_nodes");
				}
			}
			else if (op == 8)
			{
				bool conn = lct_brute_connected(adj, a, b);
				bool path_ok = conn && lct_brute_path(adj, a, b, bpath);

				if (path_ok)
				{
					bool got = lct.path_add(ns[(size_t)a], ns[(size_t)b], delta);

					if (!got)
					{
						note(why, "path_add returned false");
						broken = true;
					}
					else
					{
						long long sum = 0;
						long long mn = LLONG_MAX;
						long long mx = LLONG_MIN;

						for (size_t i = 0; i < bpath.size(); ++i) values[(size_t)bpath[i]] += delta;
						for (size_t i = 0; i < bpath.size(); ++i)
						{
							long long v = values[(size_t)bpath[i]];

							sum += v;
							if (v < mn) mn = v;
							if (v > mx) mx = v;
						}
						if (!lct.path_sum(ns[(size_t)a], ns[(size_t)b], out) || out != sum) note(why, "path_add sum=" + num(out) + " want=" + num(sum));
						out = 0;
						if (!lct.path_min(ns[(size_t)a], ns[(size_t)b], out) || out != mn) note(why, "path_add min=" + num(out) + " want=" + num(mn));
						out = 0;
						if (!lct.path_max(ns[(size_t)a], ns[(size_t)b], out) || out != mx) note(why, "path_add max=" + num(out) + " want=" + num(mx));
						out = 0;
						if (!lct.value_at(ns[(size_t)a], out) || out != values[(size_t)a]) note(why, "path_add value_at a mismatch");
					}
				}
				else
				{
					if (lct.path_add(ns[(size_t)a], ns[(size_t)b], delta)) note(why, "disconnected path_add returned true");
					out = 0;
					if (!lct.value_at(ns[(size_t)a], out) || out != values[(size_t)a]) note(why, "path_add disconnected changed value");
				}
			}
			else
			{
				for (int i = 0; i < n; ++i)
				{
					long long v = 0;

					if (!lct.value_at(ns[(size_t)i], v) || v != values[(size_t)i])
					{
						note(why, "all value_at mismatch at " + num(i));
						break;
					}
					if (lct.find_root(ns[(size_t)i]) != ns[(size_t)roots[(size_t)i]])
					{
						note(why, "all find_root mismatch at " + num(i));
						break;
					}
				}
			}

			if (!broken)
			{
				if (lct.size() != (size_t)n) note(why, "size changed");
				if (!lct.contains(ns[(size_t)a])) note(why, "contains a false");
				if (lct.find_root(ns[(size_t)a]) != ns[(size_t)roots[(size_t)a]]) note(why, "post root a mismatch");
				if (lct.find_root(ns[(size_t)b]) != ns[(size_t)roots[(size_t)b]]) note(why, "post root b mismatch");
				if (lct.connected(ns[(size_t)a], ns[(size_t)b]) != lct_brute_connected(adj, a, b)) note(why, "post connectivity mismatch");
				if (!why.empty()) broken = true;
			}
			check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));

			if (!broken && (step + 1) % 50 == 0)
			{
				std::string pwhy;

				lct_periodic_check(lct, ns, values, adj, roots, rng, pwhy);
				check(pwhy.empty(), seed, group, "lct periodic all-pairs: " + pwhy);
				if (!pwhy.empty()) broken = true;
			}
		}
		if (!broken)
		{
			std::string pwhy;

			lct_periodic_check(lct, ns, values, adj, roots, rng, pwhy);
			check(pwhy.empty(), seed, group, "lct final state: " + pwhy);
		}
	}
}

// ---------------------------------------------------------------------
// Group 6: Centroid decomposition with dynamic nearest-marked queries
// ---------------------------------------------------------------------

static bool centroid_validate_check(Ctree_centroid &cd, std::string &why)
{
	std::string err;

	if (!cd.validate(&err))
	{
		why = "validate=false (" + err + ")";
		return false;
	}
	if (!err.empty())
	{
		why = "validate err non-empty on success (" + err + ")";
		return false;
	}
	return true;
}

static bool centroid_ancestor_check(Ctree_centroid &cd, tree_node *node, std::string &why)
{
	std::vector<tree_node *> anc;
	int depth = cd.centroid_depth(node);

	anc.push_back(nullptr);
	if (!cd.centroid_ancestors(node, anc) || anc.empty() || anc.back() != node)
	{
		why = "centroid_ancestors failed/back mismatch";
		return false;
	}
	if (depth < 0 || anc.size() != (size_t)depth + 1)
	{
		why = "ancestors size=" + unum((unsigned long long)anc.size()) + " depth=" + num(depth);
		return false;
	}
	if (cd.centroid_root() != anc[0] || cd.centroid_parent(anc[0]) != nullptr)
	{
		why = "root centroid/parent mismatch";
		return false;
	}
	for (size_t k = 1; k < anc.size(); ++k)
	{
		if (cd.centroid_parent(anc[k]) != anc[k - 1])
		{
			why = "centroid_parent chain mismatch at " + unum((unsigned long long)k);
			return false;
		}
	}
	if (!cd.contains(node))
	{
		why = "contains(node) false";
		return false;
	}
	return true;
}

static void run_centroid(int seed, int steps)
{
	const std::string group = "centroid";
	Rng rng(seed_for(seed, 0x6001ULL));
	Ctree tree;
	std::vector<tree_node *> nodes;
	int n = 30 + (int)rng.below(31);
	tree_node *root;
	bool broken = false;
	std::string why;

	root = tree.new_root(rng.between(-20, 20), random_label(rng, 3));
	nodes.push_back(root);
	for (int i = 1; i < n; ++i)
	{
		int parent = (int)rng.below((unsigned long long)i);

		nodes.push_back(tree.new_child(nodes[(size_t)parent], rng.between(-20, 20), random_label(rng, 3)));
	}
	{
		Ctree_centroid cd(root);
		std::vector<char> marked((size_t)n, 0);
		std::vector<int> marked_ids;
		int max_cd_depth = 0;

		if (cd.empty() || cd.size() != (size_t)n || cd.root() != root || cd.centroid_root() == nullptr ||
			cd.marked_count() != 0)
		{
			note(why, "initial state mismatch");
		}
		for (int i = 0; i < n; ++i)
		{
			int d = cd.centroid_depth(nodes[(size_t)i]);

			if (!cd.contains(nodes[(size_t)i])) note(why, "contains=false at " + num(i));
			if (d < 0) note(why, "centroid_depth<0 at " + num(i));
			if (d > max_cd_depth) max_cd_depth = d;
			if (!centroid_ancestor_check(cd, nodes[(size_t)i], why)) note(why, "ancestor check at " + num(i));
		}
		if (cd.max_centroid_depth() != max_cd_depth) note(why, "max_centroid_depth mismatch");
		centroid_validate_check(cd, why);
		check(why.empty(), seed, group, "centroid initial state: " + why);
		if (!why.empty()) broken = true;

		if (!broken)
		{
			Ctree other;
			tree_node *unknown = other.new_root(77, "unknown");
			std::vector<tree_node *> anc;
			int out = -99;

			why.clear();
			anc.push_back(nullptr);
			if (cd.contains(unknown) || cd.contains(nullptr)) note(why, "contains unknown/null");
			if (cd.mark(unknown) || cd.mark(nullptr)) note(why, "mark unknown/null true");
			if (cd.marked_count() != 0) note(why, "marked_count changed");
			if (cd.nearest_marked(unknown, out) || out != -99) note(why, "nearest unknown");
			out = -99;
			if (cd.nearest_marked(nullptr, out) || out != -99) note(why, "nearest nullptr");
			if (cd.centroid_depth(unknown) != -1 || cd.centroid_parent(unknown) != nullptr) note(why, "centroid depth/parent unknown");
			anc.push_back(nullptr);
			if (cd.centroid_ancestors(unknown, anc) || !anc.empty()) note(why, "ancestors unknown");
			anc.push_back(nullptr);
			if (cd.centroid_ancestors(nullptr, anc) || !anc.empty()) note(why, "ancestors nullptr");
			check(why.empty(), seed, group, "centroid unknown/cross-tree: " + why);
		}
		if (broken) return;

		for (int step = 0; step < steps && !broken; ++step)
		{
			int idx = (int)rng.below((unsigned long long)n);
			int op = (int)rng.below(12);
			tree_node *node = nodes[(size_t)idx];
			std::string desc = "centroid step=" + num(step) + " op=" + num(op) + " node=" + num(idx);

			why.clear();
			if (op <= 4)
			{
				bool got = cd.mark(node);

				if (!got)
				{
					note(why, "mark returned false");
					broken = true;
				}
				else
				{
					if (!marked[(size_t)idx])
					{
						marked[(size_t)idx] = 1;
						marked_ids.push_back(idx);
					}
					if (cd.marked_count() != marked_ids.size()) note(why, "marked_count=" + unum((unsigned long long)cd.marked_count()) + " want=" + unum((unsigned long long)marked_ids.size()));
					{
						int out = -55;
						if (!cd.nearest_marked(node, out) || out != 0) note(why, "nearest self after mark=" + num(out));
					}
				}
			}
			else if (op <= 7)
			{
				int out = -77;
				bool got = cd.nearest_marked(node, out);

				if (marked_ids.empty())
				{
					if (got || out != -77) note(why, "nearest with no marks got=" + std::string(got ? "true" : "false") + " out=" + num(out));
				}
				else
				{
					int best = INT_MAX;

					for (size_t k = 0; k < marked_ids.size(); ++k)
					{
						int d = Ctree_algo::distance(nodes[(size_t)idx], nodes[(size_t)marked_ids[k]]);

						if (d < best) best = d;
					}
					if (!got || out != best) note(why, "nearest got=" + num(out) + " want=" + num(best) + (got ? "" : " (false)"));
				}
			}
			else if (op == 8)
			{
				cd.reset_marks();
				marked.assign((size_t)n, 0);
				marked_ids.clear();
				if (cd.marked_count() != 0) note(why, "marked_count after reset=" + unum((unsigned long long)cd.marked_count()));
				{
					int out = -77;

					if (cd.nearest_marked(node, out) || out != -77) note(why, "nearest after reset");
				}
			}
			else if (op == 9)
			{
				int out = -77;
				bool want_false = marked_ids.empty();
				bool got = cd.nearest_marked(nodes[(size_t)idx], out);

				if (cd.marked_count() != marked_ids.size()) note(why, "marked_count=" + unum((unsigned long long)cd.marked_count()) + " want=" + unum((unsigned long long)marked_ids.size()));
				if (want_false && (got || out != -77)) note(why, "expected no marks");
			}
			else if (op == 10)
			{
				if (!centroid_ancestor_check(cd, nodes[(size_t)idx], why)) note(why, "ancestor consistency");
			}
			else
			{
				if (!marked_ids.empty())
				{
					int pick = marked_ids[(size_t)rng.below((unsigned long long)marked_ids.size())];
					bool got = cd.mark(nodes[(size_t)pick]);

					if (!got) note(why, "duplicate mark returned false");
					if (cd.marked_count() != marked_ids.size()) note(why, "duplicate mark changed count");
				}
				else
				{
					bool got = cd.mark(nodes[(size_t)idx]);

					if (!got) note(why, "mark returned false");
					marked[(size_t)idx] = 1;
					marked_ids.push_back(idx);
					if (cd.marked_count() != marked_ids.size()) note(why, "mark count mismatch");
				}
			}

			if (!broken && (step + 1) % 5 == 0)
			{
				centroid_validate_check(cd, why);
			}
			if (!broken && (step + 1) % 20 == 0)
			{
				for (int i = 0; i < n; ++i)
				{
					if (!centroid_ancestor_check(cd, nodes[(size_t)i], why))
					{
						note(why, "periodic ancestor check at " + num(i));
						break;
					}
				}
			}
			check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));
		}
		if (!broken)
		{
			std::string fwhy;
			bool ok = centroid_validate_check(cd, fwhy);
			int out = -77;
			bool any_marked = !marked_ids.empty();
			bool got = cd.nearest_marked(nodes[0], out);

			if (cd.marked_count() != marked_ids.size()) ok = false;
			if (any_marked)
			{
				int best = INT_MAX;

				for (size_t k = 0; k < marked_ids.size(); ++k)
				{
					int d = Ctree_algo::distance(nodes[0], nodes[(size_t)marked_ids[k]]);

					if (d < best) best = d;
				}
				if (!got || out != best) ok = false;
			}
			else if (got || out != -77)
			{
				ok = false;
			}
			check(ok, seed, group, "centroid final state: " + fwhy);
		}
	}
}

// ---------------------------------------------------------------------
// Group 7: Rooted/unrooted tree isomorphism and structural hashes
// ---------------------------------------------------------------------

static tree_node *iso_clone_node(Ctree &owner, tree_node *parent, const tree_node *src, Rng &rng, bool shuffle)
{
	tree_node *node = (parent == nullptr) ? owner.new_root(src->value, src->label) :
		owner.new_child(parent, src->value, src->label);
	std::vector<const tree_node *> kids;
	std::vector<size_t> order;

	if (node == nullptr) return nullptr;
	node->type = src->type;
	node->property = src->property;
	for (size_t i = 0; i < src->sub_node_count(); ++i)
	{
		const tree_node *kid = src->child(i);

		if (kid == nullptr) return nullptr;
		kids.push_back(kid);
		order.push_back(i);
	}
	if (shuffle)
	{
		for (size_t i = order.size(); i > 1; --i)
		{
			size_t j = (size_t)rng.below((unsigned long long)i);
			size_t tmp = order[i - 1];

			order[i - 1] = order[j];
			order[j] = tmp;
		}
	}
	for (size_t i = 0; i < order.size(); ++i)
	{
		if (iso_clone_node(owner, node, kids[order[i]], rng, shuffle) == nullptr) return nullptr;
	}
	return node;
}

static bool iso_build_variant(Ctree &out, const tree_node *src, Rng &rng, bool shuffle)
{
	out.clear();
	if (src == nullptr) return false;
	return iso_clone_node(out, nullptr, src, rng, shuffle) != nullptr;
}

static bool iso_pair_isomorphic_equal(const tree_node *a, const tree_node *b, std::string &why)
{
	unsigned long long ha = 0;
	unsigned long long hb = 0;
	unsigned long long ua = 0;
	unsigned long long ub = 0;

	if (!Ctree_iso::rooted_isomorphic(a, b))
	{
		why = "rooted_isomorphic false";
		return false;
	}
	if (!Ctree_iso::isomorphic(a, b))
	{
		why = "isomorphic false";
		return false;
	}
	if (!Ctree_iso::rooted_hash(a, ha) || !Ctree_iso::rooted_hash(b, hb) || ha != hb)
	{
		why = "rooted_hash mismatch";
		return false;
	}
	if (!Ctree_iso::hash(a, ua) || !Ctree_iso::hash(b, ub) || ua != ub)
	{
		why = "hash mismatch";
		return false;
	}
	return true;
}

static bool iso_meta_mutation_check(const tree_node *a, const tree_node *b,
	bool match_values, bool match_labels, bool match_type_property, std::string &why)
{
	unsigned long long ra = 0;
	unsigned long long rb = 0;
	unsigned long long ua = 0;
	unsigned long long ub = 0;

	if (Ctree_iso::rooted_isomorphic(a, b))
	{
		why = "default rooted_isomorphic true after metadata change";
		return false;
	}
	if (Ctree_iso::isomorphic(a, b))
	{
		why = "default isomorphic true after metadata change";
		return false;
	}
	if (!Ctree_iso::rooted_isomorphic(a, b, match_values, match_labels, match_type_property))
	{
		why = "flagged rooted_isomorphic false";
		return false;
	}
	if (!Ctree_iso::isomorphic(a, b, match_values, match_labels, match_type_property))
	{
		why = "flagged isomorphic false";
		return false;
	}
	if (!Ctree_iso::rooted_hash(a, ra, match_values, match_labels, match_type_property) ||
		!Ctree_iso::rooted_hash(b, rb, match_values, match_labels, match_type_property) || ra != rb)
	{
		why = "flagged rooted_hash mismatch";
		return false;
	}
	if (!Ctree_iso::hash(a, ua, match_values, match_labels, match_type_property) ||
		!Ctree_iso::hash(b, ub, match_values, match_labels, match_type_property) || ua != ub)
	{
		why = "flagged hash mismatch";
		return false;
	}
	ra = 0;
	rb = 0;
	if (!Ctree_iso::rooted_hash(a, ra) || !Ctree_iso::rooted_hash(b, rb))
	{
		why = "default rooted_hash failed";
		return false;
	}
	ua = 0;
	ub = 0;
	if (!Ctree_iso::hash(a, ua) || !Ctree_iso::hash(b, ub))
	{
		why = "default hash failed";
		return false;
	}
	return true;
}

static bool iso_rejects_root(const tree_node *root, std::string &why)
{
	unsigned long long sentinel = 0x123456789abcdef0ULL;
	unsigned long long out = sentinel;

	if (Ctree_iso::isomorphic(root, root))
	{
		why = "isomorphic accepted invalid";
		return false;
	}
	if (Ctree_iso::rooted_isomorphic(root, root))
	{
		why = "rooted_isomorphic accepted invalid";
		return false;
	}
	if (Ctree_iso::hash(root, out) || out != sentinel)
	{
		why = "hash accepted invalid or changed out";
		return false;
	}
	out = sentinel;
	if (Ctree_iso::rooted_hash(root, out) || out != sentinel)
	{
		why = "rooted_hash accepted invalid or changed out";
		return false;
	}
	return true;
}

static bool iso_structural_check(const tree_node *src_root, Ctree &variant, Rng &rng, std::string &why)
{
	Ctree mut(variant);
	std::vector<tree_node *> mut_nodes = mut.preorder();
	std::vector<size_t> leaves;
	tree_node *leaf;
	tree_node *old_parent;
	tree_node *target = nullptr;
	bool rooted_iso;
	bool unrooted_iso;
	unsigned long long ra = 0;
	unsigned long long rb = 0;
	unsigned long long ua = 0;
	unsigned long long ub = 0;

	if (mut.root() == nullptr || mut_nodes.size() < 3)
	{
		why = "copy setup failed";
		return false;
	}
	for (size_t i = 0; i < mut_nodes.size(); ++i)
	{
		if (mut_nodes[i] != nullptr && mut_nodes[i]->parent != nullptr && mut_nodes[i]->sub_node_count() == 0)
		{
			leaves.push_back(i);
		}
	}
	if (leaves.empty())
	{
		why = "no movable leaf";
		return false;
	}
	leaf = mut_nodes[leaves[(size_t)rng.below((unsigned long long)leaves.size())]];
	old_parent = leaf->parent;
	for (int tries = 0; tries < (int)mut_nodes.size() * 4; ++tries)
	{
		tree_node *candidate = mut_nodes[(size_t)rng.below((unsigned long long)mut_nodes.size())];

		if (candidate != nullptr && candidate != leaf && candidate != old_parent)
		{
			target = candidate;
			break;
		}
	}
	if (target == nullptr)
	{
		why = "no target parent";
		return false;
	}
	leaf->detach();
	if (!target->add_sub_node(leaf))
	{
		why = "add_sub_node failed";
		return false;
	}
	rooted_iso = Ctree_iso::rooted_isomorphic(src_root, mut.root());
	unrooted_iso = Ctree_iso::isomorphic(src_root, mut.root());
	if (rooted_iso && !unrooted_iso) note(why, "rooted isomorphic but unrooted false");
	if (Ctree_iso::rooted_hash(src_root, ra) && Ctree_iso::rooted_hash(mut.root(), rb))
	{
		if (rooted_iso && ra != rb) note(why, "rooted hash mismatch for isomorphic pair");
	}
	else
	{
		note(why, "rooted_hash failed");
	}
	if (Ctree_iso::hash(src_root, ua) && Ctree_iso::hash(mut.root(), ub))
	{
		if (unrooted_iso && ua != ub) note(why, "hash mismatch for isomorphic pair");
	}
	else
	{
		note(why, "hash failed");
	}
	if (unrooted_iso)
	{
		if (mut.root()->parent != nullptr || Ctree_algo::has_cycle(mut.root())) note(why, "isomorphic true but internal structure invalid");
		if (!Ctree_iso::rooted_isomorphic(mut.root(), mut.root()) || !Ctree_iso::isomorphic(mut.root(), mut.root())) note(why, "self isomorphism false values=" + nodes_str(mut.preorder()));
		if (mut.size() != mut_nodes.size()) note(why, "mutated size changed");
	}
	return why.empty();
}

static void run_iso(int seed, int steps)
{
	const std::string group = "iso";
	Rng rng(seed_for(seed, 0x7001ULL));
	Ctree src;
	std::vector<tree_node *> src_nodes;
	int n = 20 + (int)rng.below(31);
	tree_node *root;
	Ctree variant;
	bool broken = false;
	std::string why;

	root = src.new_root(rng.between(-5, 5), random_label(rng, 4));
	root->type = (int)rng.between(-3, 3);
	root->property = (int)rng.between(-3, 3);
	src_nodes.push_back(root);
	for (int i = 1; i < n; ++i)
	{
		int parent = (int)rng.below((unsigned long long)i);
		tree_node *node = src.new_child(src_nodes[(size_t)parent], rng.between(-5, 5), random_label(rng, 4));

		node->type = (int)rng.between(-3, 3);
		node->property = (int)rng.between(-3, 3);
		src_nodes.push_back(node);
	}
	if (!iso_build_variant(variant, src.root(), rng, true) || variant.root() == nullptr || variant.size() != (size_t)n)
	{
		note(why, "variant build failed");
	}
	else
	{
		std::string bwhy;

		if (!iso_pair_isomorphic_equal(src.root(), variant.root(), bwhy)) note(why, bwhy);
		if (src.size() != (size_t)n) note(why, "src size mismatch");
	}
	check(why.empty(), seed, group, "iso initial variant: " + why);
	if (!why.empty()) return;

	{
		unsigned long long sentinel = 0x123456789abcdef0ULL;
		unsigned long long out = sentinel;
		bool ok = true;
		tree_node x(1, "x");
		tree_node y(2, "y");
		tree_node z(3, "z");
		tree_node w(4, "w");
		std::string iwhy;

		ok = ok && !Ctree_iso::isomorphic(nullptr, nullptr) && !Ctree_iso::rooted_isomorphic(nullptr, nullptr);
		out = sentinel;
		ok = ok && !Ctree_iso::hash(nullptr, out) && out == sentinel;
		out = sentinel;
		ok = ok && !Ctree_iso::rooted_hash(nullptr, out) && out == sentinel;
		check(ok, seed, group, "iso null roots rejected");

		x.sub_node.push_back((void *)&y);
		y.sub_node.push_back((void *)&z);
		z.sub_node.push_back((void *)&x);
		if (!iso_rejects_root(&x, iwhy)) note(why, "cycle: " + iwhy);
		x.sub_node.clear();
		y.sub_node.clear();
		z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back((void *)&z);
		y.sub_node.push_back((void *)&w);
		z.sub_node.push_back((void *)&w);
		if (!iso_rejects_root(&x, iwhy)) note(why, "shared: " + iwhy);
		x.sub_node.clear();
		y.sub_node.clear();
		z.sub_node.clear();
		x.sub_node.push_back((void *)&y);
		x.sub_node.push_back(nullptr);
		if (!iso_rejects_root(&x, iwhy)) note(why, "null child: " + iwhy);
		x.sub_node.clear();
		y.sub_node.clear();
		x.sub_node.push_back((void *)&x);
		if (!iso_rejects_root(&x, iwhy)) note(why, "self loop: " + iwhy);
		x.sub_node.clear();
		check(why.empty(), seed, group, "iso invalid inputs: " + why);
	}

	for (int step = 0; step < steps && !broken; ++step)
	{
		int op = (int)rng.below(5);
		std::string desc = "iso step=" + num(step) + " op=" + num(op);

		why.clear();
		if (op <= 3)
		{
			std::vector<tree_node *> var_nodes = variant.preorder();

			if (var_nodes.size() != (size_t)n)
			{
				note(why, "variant node count=" + unum((unsigned long long)var_nodes.size()));
				broken = true;
			}
			else
			{
				int idx = (int)rng.below((unsigned long long)n);
				tree_node *node = var_nodes[(size_t)idx];

				if (op == 0)
				{
					long long old = node->value;

					node->value = (old == LLONG_MAX) ? LLONG_MIN : old + 1;
					iso_meta_mutation_check(src.root(), variant.root(), false, true, true, why);
					node->value = old;
				}
				else if (op == 1)
				{
					std::string old = node->label;

					node->label.push_back((char)(1 + (int)rng.below(254)));
					iso_meta_mutation_check(src.root(), variant.root(), true, false, true, why);
					node->label = old;
				}
				else if (op == 2)
				{
					int old = node->type;

					node->type = (old == INT_MAX) ? INT_MIN : old + 1;
					iso_meta_mutation_check(src.root(), variant.root(), true, true, false, why);
					node->type = old;
				}
				else
				{
					int old = node->property;

					node->property = (old == INT_MAX) ? INT_MIN : old + 1;
					iso_meta_mutation_check(src.root(), variant.root(), true, true, false, why);
					node->property = old;
				}
				if (why.empty())
				{
					std::string rwhy;

					if (!iso_pair_isomorphic_equal(src.root(), variant.root(), rwhy))
					{
						note(why, "restore failed: " + rwhy);
						broken = true;
					}
				}
			}
		}
		else
		{
			iso_structural_check(src.root(), variant, rng, why);
			if (!why.empty()) broken = true;
		}
		check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));
	}

	if (!broken)
	{
		std::string fwhy;
		bool ok = iso_pair_isomorphic_equal(src.root(), variant.root(), fwhy) && variant.size() == (size_t)n;

		check(ok, seed, group, "iso final variant: " + fwhy);
	}
}

// ---------------------------------------------------------------------
// Group 8: Text codec round-trip and decoder mutation fuzz
// ---------------------------------------------------------------------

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

static bool codec_forest_equal(const Ctree &a, const Ctree &b)
{
	if (a.root_count() != b.root_count() || a.size() != b.size()) return false;
	for (size_t i = 0; i < a.root_count(); ++i)
	{
		if (!codec_struct_equal(a.root(i), b.root(i))) return false;
	}
	return true;
}

static void text_line_spans(const std::string &text, std::vector<std::pair<size_t, size_t> > &spans)
{
	size_t pos = 0;

	spans.clear();
	while (pos < text.size())
	{
		size_t end = pos;

		while (end < text.size() && text[end] != '\n') ++end;
		if (end < text.size()) ++end;
		spans.push_back(std::make_pair(pos, end));
		pos = end;
	}
}

static std::string text_insert_blank_line(Rng &rng, const std::string &text)
{
	std::vector<size_t> positions;
	std::string out = text;

	positions.push_back(0);
	for (size_t i = 0; i < out.size(); ++i)
	{
		if (out[i] == '\n') positions.push_back(i + 1);
	}
	out.insert(positions[(size_t)rng.below((unsigned long long)positions.size())], "\n");
	return out;
}

static std::string text_delete_first_char(const std::string &text)
{
	if (text.empty()) return text;
	return text.substr(1);
}

static void mutate_text(Rng &rng, std::string &text, std::string &kind)
{
	static const char pool[] = "0123456789abcdefABCDEF-+ xyz\t";
	static const char insert_bytes[] = { '\n', ' ', '\t', '-', '0', '9', 'a', 'f', 'g', 'x', (char)0, (char)0xff };
	const size_t max_len = 8192;
	int op = (int)rng.below(9);

	kind.clear();
	if (op == 0)
	{
		kind = "delete";
		if (!text.empty()) text.erase((size_t)rng.below((unsigned long long)text.size()), 1);
	}
	else if (op == 1)
	{
		kind = "insert";
		if (text.size() + 1 <= max_len)
		{
			size_t pos = (size_t)rng.below((unsigned long long)(text.size() + 1));
			char c = insert_bytes[(size_t)rng.below(sizeof(insert_bytes))];

			text.insert(pos, 1, c);
		}
	}
	else if (op == 2)
	{
		kind = "flip";
		if (!text.empty())
		{
			size_t pos = (size_t)rng.below((unsigned long long)text.size());
			unsigned char value = (unsigned char)text[pos];

			value ^= (unsigned char)(1u << (unsigned int)rng.below(8));
			text[pos] = (char)value;
		}
	}
	else if (op == 3)
	{
		kind = "truncate";
		text.erase((size_t)rng.below((unsigned long long)(text.size() + 1)));
	}
	else if (op == 4)
	{
		kind = "replace";
		if (!text.empty())
		{
			size_t pos = (size_t)rng.below((unsigned long long)text.size());
			char c;

			if (rng.chance(1, 4)) c = (char)rng.below(256);
			else c = pool[(size_t)rng.below(sizeof(pool) - 1)];
			text[pos] = c;
		}
	}
	else if (op == 5)
	{
		std::vector<size_t> positions;
		const std::string garbage = "garbage-line\n";

		kind = "garbage_line";
		positions.push_back(0);
		for (size_t i = 0; i < text.size(); ++i)
		{
			if (text[i] == '\n') positions.push_back(i + 1);
		}
		if (text.size() + garbage.size() <= max_len)
		{
			text.insert(positions[(size_t)rng.below((unsigned long long)positions.size())], garbage);
		}
	}
	else if (op == 6)
	{
		std::vector<std::pair<size_t, size_t> > spans;

		kind = "duplicate_line";
		text_line_spans(text, spans);
		if (!spans.empty())
		{
			std::pair<size_t, size_t> span = spans[(size_t)rng.below((unsigned long long)spans.size())];
			std::string line = text.substr(span.first, span.second - span.first);

			if (text.size() + line.size() <= max_len) text.insert(span.second, line);
		}
	}
	else if (op == 7)
	{
		kind = "blank_line";
		text = text_insert_blank_line(rng, text);
	}
	else
	{
		const std::string tail = "trailing-garbage\n";

		kind = "append";
		if (text.size() + tail.size() <= max_len) text += tail;
	}
}

static void run_codec(int seed, int steps)
{
	const std::string group = "codec";
	Rng rng(seed_for(seed, 0x8001ULL));
	Ctree forest;
	int root_count = 1 + (int)rng.below(4);
	int total = 5 + (int)rng.below(36);
	std::vector<int> per_root((size_t)root_count, 1);
	std::string text;
	std::string why;
	Ctree decoded;

	for (int i = 0; i < total - root_count; ++i)
	{
		per_root[(size_t)rng.below((unsigned long long)root_count)]++;
	}
	for (int r = 0; r < root_count; ++r)
	{
		long long value = rng.between(-1000, 1000);
		std::string label = (r == 0) ? fixed_weird_label() : random_label(rng, 8);
		tree_node *root;
		std::vector<tree_node *> rn;

		if (rng.chance(1, 20)) value = rng.chance(1, 2) ? LLONG_MIN : LLONG_MAX;
		root = forest.new_root(value, label);
		root->type = (int)rng.between(-10, 10);
		root->property = (int)rng.between(-10, 10);
		rn.push_back(root);
		for (int j = 1; j < per_root[(size_t)r]; ++j)
		{
			int parent = (int)rng.below((unsigned long long)j);
			long long v = rng.between(-1000, 1000);
			std::string l = random_label(rng, 8);
			tree_node *node;

			if (rng.chance(1, 20)) v = rng.chance(1, 2) ? LLONG_MIN : LLONG_MAX;
			node = forest.new_child(rn[(size_t)parent], v, l);
			node->type = (int)rng.between(-10, 10);
			node->property = (int)rng.between(-10, 10);
			rn.push_back(node);
		}
	}
	{
		bool encode_ok = Ctree_codec::encode(forest, text);
		std::string err = "sentinel";
		bool decode_ok = encode_ok && Ctree_codec::decode(text, decoded, &err);
		bool ok = encode_ok && decode_ok && err.empty();

		if (!encode_ok) note(why, "encode failed");
		else
		{
			if (text.find("tree-codec/1\n") != 0) note(why, "header prefix");
			if (!decode_ok) note(why, "decode failed: " + err);
		}
		if (ok)
		{
			std::string reencoded;

			if (!codec_forest_equal(forest, decoded)) note(why, "round-trip forest mismatch");
			if (decoded.root_count() != forest.root_count() || decoded.size() != forest.size()) note(why, "round-trip size mismatch");
			if (decoded.owned_nodes.size() != forest.size()) note(why, "decoded owned_nodes size=" + unum((unsigned long long)decoded.owned_nodes.size()));
			for (size_t r = 0; r < decoded.root_count(); ++r)
			{
				if (decoded.root(r) == nullptr || Ctree_algo::has_cycle(decoded.root(r))) note(why, "decoded cycle/null root");
			}
			if (!Ctree_codec::encode(decoded, reencoded) || reencoded != text) note(why, "re-encode differs from original text");
		}
		check(why.empty(), seed, group, "codec initial round-trip: " + why);
		if (!why.empty()) return;
	}
	{
		Ctree empty;
		Ctree empty_out;
		std::string empty_text;
		std::string eerr;
		bool ok = Ctree_codec::encode(empty, empty_text) && empty_text == "tree-codec/1\nroots 0\n";

		ok = ok && Ctree_codec::decode(empty_text, empty_out, &eerr) && empty_out.empty() &&
			empty_out.root_count() == 0 && eerr.empty();
		check(ok, seed, group, "codec empty forest");
	}

	{
		int mutations = steps / 2;
		int valid_mutants = 0;
		int invalid_mutants = 0;

		if (mutations < 2) mutations = 2;
		for (int it = 0; it < mutations; ++it)
		{
			std::string mutant;
			std::string kind;
			Ctree dec;
			std::string mwhy;
			std::string merr = "sentinel";
			std::string reencoded;
			bool got;

			dec.new_root(99, "pre-existing");
			if (it == 0)
			{
				mutant = text_insert_blank_line(rng, text);
				kind = "blank_line";
			}
			else if (it == 1)
			{
				mutant = text_delete_first_char(text);
				kind = "delete_header";
			}
			else
			{
				mutant = text;
				mutate_text(rng, mutant, kind);
			}
			got = Ctree_codec::decode(mutant, dec, &merr);
			if (got)
			{
				Ctree dec2;
				std::string err2;

				++valid_mutants;
				if (!merr.empty()) note(mwhy, "err non-empty on success: " + merr);
				if (dec.size() != dec.owned_nodes.size()) note(mwhy, "owned_nodes size mismatch");
				for (size_t r = 0; r < dec.root_count(); ++r)
				{
					tree_node *rroot = dec.root(r);

					if (rroot == nullptr || rroot->parent != nullptr || Ctree_algo::has_cycle(rroot))
					{
						note(mwhy, "decoded structure invalid");
						break;
					}
				}
				if (!Ctree_codec::encode(dec, reencoded) || reencoded.empty()) note(mwhy, "re-encode failed");
				else if (!Ctree_codec::decode(reencoded, dec2, &err2) || !err2.empty()) note(mwhy, "re-decode failed: " + err2);
				else if (!codec_forest_equal(dec, dec2)) note(mwhy, "re-decode forest mismatch");
				if (it == 0)
				{
					if (dec.root_count() != forest.root_count() || dec.size() != forest.size() ||
						!codec_forest_equal(forest, dec)) note(mwhy, "blank-line mutant changed structure");
					if (reencoded != text) note(mwhy, "blank-line mutant canonical text differs");
				}
				if (it == 1) note(mwhy, "deleted header unexpectedly decoded");
			}
			else
			{
				Ctree dec2;
				bool got2 = Ctree_codec::decode(mutant, dec2, nullptr);

				++invalid_mutants;
				if (!dec.empty() || !dec.owned_nodes.empty()) note(mwhy, "out not empty after failure");
				if (merr.empty()) note(mwhy, "err empty after failure");
				if (got2 || !dec2.empty()) note(mwhy, "null-err decode mismatch");
				if (it == 0) note(mwhy, "blank-line mutant rejected");
			}
			check(mwhy.empty(), seed, group, "codec mutation=" + num(it) + " kind=" + kind + ": " + mwhy);
		}
		{
			std::string fwhy;
			std::string t2;
			std::string t3;
			bool ok = Ctree_codec::encode(forest, t2) && t2 == text;

			ok = ok && Ctree_codec::encode(decoded, t3) && t3 == text;
			if (!ok) note(fwhy, "original forest/decoded modified");
			if (valid_mutants == 0 || invalid_mutants == 0) note(fwhy, "valid/invalid mutation classes not both covered");
			check(fwhy.empty(), seed, group, "codec final: " + fwhy);
		}
	}
}

// ---------------------------------------------------------------------
// Group 9: Persistent tree store (Ctree_db) model differential and text
// deserialization mutation/atomicity fuzz
// ---------------------------------------------------------------------

struct DbNodeModel
{
	long long parent;
	long long value;
	int type;
	int property;
	std::string label;

	DbNodeModel()
		: parent(0), value(0), type(0), property(0)
	{
	}
};

struct DbModel
{
	std::map<long long, DbNodeModel> nodes;
	std::map<long long, std::vector<long long> > children;
	std::vector<long long> roots;
	long long next_id;

	DbModel()
		: next_id(1)
	{
	}
};

static long long db_model_pick_id(const DbModel &model, Rng &rng)
{
	std::map<long long, DbNodeModel>::const_iterator it = model.nodes.begin();
	size_t index;

	if (model.nodes.empty()) return 0;
	index = (size_t)rng.below((unsigned long long)model.nodes.size());
	for (size_t i = 0; i < index; ++i) ++it;
	return it->first;
}

static long long db_model_unknown_id(const DbModel &model, Rng &rng)
{
	return model.next_id + 1 + (long long)rng.below(50);
}

static long long db_model_max_id(const DbModel &model)
{
	long long max_id = 0;

	for (std::map<long long, DbNodeModel>::const_iterator it = model.nodes.begin(); it != model.nodes.end(); ++it)
	{
		if (it->first > max_id) max_id = it->first;
	}
	return max_id;
}

static long long db_model_next_after_load(const DbModel &model)
{
	if (model.nodes.empty()) return 1;
	return db_model_max_id(model) + 1;
}

static void db_model_detach(DbModel &model, long long id)
{
	std::map<long long, DbNodeModel>::iterator nit = model.nodes.find(id);
	long long parent;

	if (nit == model.nodes.end()) return;
	parent = nit->second.parent;
	if (parent == 0)
	{
		for (size_t i = 0; i < model.roots.size(); ++i)
		{
			if (model.roots[i] == id)
			{
				model.roots.erase(model.roots.begin() + (std::ptrdiff_t)i);
				break;
			}
		}
		return;
	}
	{
		std::map<long long, std::vector<long long> >::iterator cit = model.children.find(parent);

		if (cit == model.children.end()) return;
		for (size_t i = 0; i < cit->second.size(); ++i)
		{
			if (cit->second[i] == id)
			{
				cit->second.erase(cit->second.begin() + (std::ptrdiff_t)i);
				break;
			}
		}
	}
}

static bool db_model_children(const DbModel &model, long long id, std::vector<long long> &out)
{
	std::map<long long, DbNodeModel>::const_iterator nit = model.nodes.find(id);
	std::map<long long, std::vector<long long> >::const_iterator cit;

	out.clear();
	if (nit == model.nodes.end()) return false;
	cit = model.children.find(id);
	if (cit != model.children.end()) out = cit->second;
	return true;
}

static bool db_model_path(const DbModel &model, long long id, std::vector<long long> &out)
{
	long long cur = id;
	size_t guard = 0;

	out.clear();
	if (model.nodes.find(id) == model.nodes.end()) return false;
	while (cur != 0)
	{
		std::map<long long, DbNodeModel>::const_iterator it = model.nodes.find(cur);

		if (it == model.nodes.end() || guard > model.nodes.size()) return false;
		out.push_back(cur);
		cur = it->second.parent;
		++guard;
	}
	std::reverse(out.begin(), out.end());
	return true;
}

static bool db_model_subtree(const DbModel &model, long long id, std::vector<long long> &out)
{
	std::vector<long long> stack;

	out.clear();
	if (model.nodes.find(id) == model.nodes.end()) return false;
	stack.push_back(id);
	while (!stack.empty())
	{
		long long cur = stack.back();
		std::map<long long, std::vector<long long> >::const_iterator cit = model.children.find(cur);

		stack.pop_back();
		out.push_back(cur);
		if (out.size() > model.nodes.size()) return false;
		if (cit != model.children.end())
		{
			for (size_t i = cit->second.size(); i > 0; --i) stack.push_back(cit->second[i - 1]);
		}
	}
	return true;
}

static int db_model_depth(const DbModel &model, long long id)
{
	long long cur = id;
	int depth = 0;
	size_t guard = 0;

	if (model.nodes.find(id) == model.nodes.end()) return -1;
	while (cur != 0)
	{
		std::map<long long, DbNodeModel>::const_iterator it = model.nodes.find(cur);

		if (it == model.nodes.end() || guard > model.nodes.size()) return -1;
		cur = it->second.parent;
		++depth;
		++guard;
	}
	return depth - 1;
}

static bool db_model_is_ancestor(const DbModel &model, long long ancestor, long long node)
{
	long long cur = node;
	size_t guard = 0;

	if (model.nodes.find(ancestor) == model.nodes.end()) return false;
	if (model.nodes.find(node) == model.nodes.end()) return false;
	if (ancestor == node) return true;
	while (cur != 0)
	{
		std::map<long long, DbNodeModel>::const_iterator it = model.nodes.find(cur);

		if (it == model.nodes.end() || guard > model.nodes.size()) return false;
		if (cur == ancestor) return true;
		cur = it->second.parent;
		++guard;
	}
	return false;
}

static size_t db_model_find_label(const DbModel &model, const std::string &label, std::vector<long long> &out)
{
	out.clear();
	for (std::map<long long, DbNodeModel>::const_iterator it = model.nodes.begin(); it != model.nodes.end(); ++it)
	{
		if (it->second.label == label) out.push_back(it->first);
	}
	return out.size();
}

static size_t db_model_find_value(const DbModel &model, long long value, std::vector<long long> &out)
{
	out.clear();
	for (std::map<long long, DbNodeModel>::const_iterator it = model.nodes.begin(); it != model.nodes.end(); ++it)
	{
		if (it->second.value == value) out.push_back(it->first);
	}
	return out.size();
}

static void db_model_add_root(DbModel &model, long long id, long long value, const std::string &label,
	int type, int property)
{
	DbNodeModel node;

	node.parent = 0;
	node.value = value;
	node.type = type;
	node.property = property;
	node.label = label;
	model.nodes[id] = node;
	model.children[id].clear();
	model.roots.push_back(id);
	model.next_id = id + 1;
}

static void db_model_add_child(DbModel &model, long long parent, long long id, long long value,
	const std::string &label, int type, int property)
{
	DbNodeModel node;

	node.parent = parent;
	node.value = value;
	node.type = type;
	node.property = property;
	node.label = label;
	model.nodes[id] = node;
	model.children[id].clear();
	model.children[parent].push_back(id);
	model.next_id = id + 1;
}

static void db_model_remove_subtree(DbModel &model, long long id)
{
	std::vector<long long> doomed;

	db_model_subtree(model, id, doomed);
	if (doomed.empty()) return;
	db_model_detach(model, id);
	for (size_t i = 0; i < doomed.size(); ++i)
	{
		model.nodes.erase(doomed[i]);
		model.children.erase(doomed[i]);
	}
}

static void db_rebuild_model(const Ctree_db &db, DbModel &model)
{
	std::vector<long long> stack;

	model.nodes.clear();
	model.children.clear();
	model.roots.clear();
	db.roots(model.roots);
	model.next_id = db.next_id();
	for (size_t i = model.roots.size(); i > 0; --i) stack.push_back(model.roots[i - 1]);
	while (!stack.empty())
	{
		long long id = stack.back();
		Ctree_db_node rec;
		std::vector<long long> kids;
		DbNodeModel node;

		stack.pop_back();
		if (!db.get_node(id, rec)) continue;
		node.parent = rec.parent;
		node.value = rec.value;
		node.type = rec.type;
		node.property = rec.property;
		node.label = rec.label;
		model.nodes[id] = node;
		db.children(id, kids);
		model.children[id] = kids;
		for (size_t i = kids.size(); i > 0; --i) stack.push_back(kids[i - 1]);
	}
}

static long long db_random_value(Rng &rng)
{
	if (rng.chance(1, 25)) return rng.chance(1, 2) ? LLONG_MIN : LLONG_MAX;
	return rng.between(-10, 10);
}

static int db_random_int(Rng &rng)
{
	if (rng.chance(1, 25)) return rng.chance(1, 2) ? INT_MIN : INT_MAX;
	return (int)rng.between(-10, 10);
}

static std::string db_random_label(Rng &rng)
{
	switch ((int)rng.below(8))
	{
	case 0:
		return "";
	case 1:
		return "a";
	case 2:
		return "dup";
	case 3:
		return fixed_weird_label();
	case 4:
		return "line\nbreak";
	case 5:
		{
			std::string out = "nul";

			out.push_back((char)0);
			out += "end";
			return out;
		}
	case 6:
		return random_label(rng, 4);
	default:
		return random_label(rng, 8);
	}
}

static bool db_check_node_fields(Ctree_db &db, long long id, const DbNodeModel &node, std::string &why)
{
	Ctree_db_node rec;

	if (!db.get_node(id, rec))
	{
		why = "get_node false";
		return false;
	}
	if (rec.id != id || rec.parent != node.parent || rec.value != node.value ||
		rec.type != node.type || rec.property != node.property)
	{
		why = "fields mismatch parent=" + num(rec.parent) + " value=" + num(rec.value) + " type=" + num(rec.type) + " property=" + num(rec.property);
		return false;
	}
	if (rec.label != node.label)
	{
		why = "label mismatch got=" + bytes_label_of(rec.label) + " want=" + bytes_label_of(node.label);
		return false;
	}
	return true;
}

static bool db_check_core(Ctree_db &db, const DbModel &model, std::string &why)
{
	std::string err;
	std::vector<long long> roots;

	if (!db.validate(&err))
	{
		why = "validate: " + err;
		return false;
	}
	if (!err.empty())
	{
		why = "validate err non-empty: " + err;
		return false;
	}
	if (db.size() != model.nodes.size())
	{
		why = "size=" + unum((unsigned long long)db.size()) + " want=" + unum((unsigned long long)model.nodes.size());
		return false;
	}
	if (db.root_count() != model.roots.size())
	{
		why = "root_count=" + unum((unsigned long long)db.root_count()) + " want=" + unum((unsigned long long)model.roots.size());
		return false;
	}
	if (db.empty() != model.nodes.empty()) return false;
	if (db.next_id() != model.next_id)
	{
		why = "next_id=" + num(db.next_id()) + " want=" + num(model.next_id);
		return false;
	}
	roots.push_back(999);
	if (!db.roots(roots) || roots != model.roots)
	{
		why = "roots mismatch";
		return false;
	}
	return true;
}

static bool db_check_node_queries(Ctree_db &db, const DbModel &model, long long id, std::string &why)
{
	std::map<long long, DbNodeModel>::const_iterator nit = model.nodes.find(id);
	std::vector<long long> out;

	if (nit != model.nodes.end())
	{
		const DbNodeModel &node = nit->second;
		std::vector<long long> expected_children;
		std::vector<long long> expected_path;
		std::vector<long long> expected_subtree;

		if (!db_check_node_fields(db, id, node, why)) return false;
		if (!db.contains(id))
		{
			why = "contains false";
			return false;
		}
		if (db.parent_of(id) != node.parent)
		{
			why = "parent_of=" + num(db.parent_of(id)) + " want=" + num(node.parent);
			return false;
		}
		db_model_children(model, id, expected_children);
		if (db.child_count(id) != expected_children.size())
		{
			why = "child_count=" + unum((unsigned long long)db.child_count(id)) + " want=" + unum((unsigned long long)expected_children.size());
			return false;
		}
		out.push_back(999);
		if (!db.children(id, out) || out != expected_children)
		{
			why = "children mismatch";
			return false;
		}
		if (db.depth(id) != db_model_depth(model, id))
		{
			why = "depth=" + num(db.depth(id)) + " want=" + num(db_model_depth(model, id));
			return false;
		}
		db_model_path(model, id, expected_path);
		out.assign(1, 999);
		if (!db.path(id, out) || out != expected_path)
		{
			why = "path mismatch";
			return false;
		}
		db_model_subtree(model, id, expected_subtree);
		out.assign(1, 999);
		if (!db.subtree(id, out) || out != expected_subtree)
		{
			why = "subtree mismatch";
			return false;
		}
		if (!db.is_ancestor(id, id))
		{
			why = "is_ancestor(self) false";
			return false;
		}
		return true;
	}
	if (db.contains(id))
	{
		why = "contains unknown true id=" + num(id);
		return false;
	}
	if (db.parent_of(id) != -1)
	{
		why = "parent_of unknown id=" + num(id);
		return false;
	}
	if (db.child_count(id) != 0)
	{
		why = "child_count unknown id=" + num(id);
		return false;
	}
	if (db.depth(id) != -1)
	{
		why = "depth unknown id=" + num(id);
		return false;
	}
	{
		Ctree_db_node rec;

		if (db.get_node(id, rec))
		{
			why = "get_node unknown true id=" + num(id);
			return false;
		}
	}
	out.assign(1, 999);
	if (db.children(id, out) || !out.empty())
	{
		why = "children unknown id=" + num(id);
		return false;
	}
	out.assign(1, 999);
	if (db.path(id, out) || !out.empty())
	{
		why = "path unknown id=" + num(id);
		return false;
	}
	out.assign(1, 999);
	if (db.subtree(id, out) || !out.empty())
	{
		why = "subtree unknown id=" + num(id);
		return false;
	}
	if (db.is_ancestor(id, id))
	{
		why = "is_ancestor unknown true id=" + num(id);
		return false;
	}
	return true;
}

static bool db_check_full(Ctree_db &db, const DbModel &model, Rng &rng, std::string &why)
{
	std::set<std::string> labels;
	std::set<long long> values;

	if (!db_check_core(db, model, why)) return false;
	for (std::map<long long, DbNodeModel>::const_iterator it = model.nodes.begin(); it != model.nodes.end(); ++it)
	{
		std::string qwhy;

		if (!db_check_node_queries(db, model, it->first, qwhy))
		{
			why = "node " + num(it->first) + ": " + qwhy;
			return false;
		}
		labels.insert(it->second.label);
		values.insert(it->second.value);
	}
	{
		long long unknown = model.next_id + 37;

		if (!db_check_node_queries(db, model, unknown, why)) return false;
		if (!db_check_node_queries(db, model, 0, why)) return false;
		if (!db_check_node_queries(db, model, -5, why)) return false;
	}
	labels.insert("__missing_label__");
	for (std::set<std::string>::const_iterator it = labels.begin(); it != labels.end(); ++it)
	{
		std::vector<long long> expected;
		std::vector<long long> got;
		size_t count;

		db_model_find_label(model, *it, expected);
		got.push_back(999);
		count = db.find_label(*it, got);
		if (count != expected.size() || got != expected)
		{
			why = "find_label mismatch for " + bytes_label_of(*it);
			return false;
		}
	}
	values.insert(LLONG_MIN);
	values.insert(LLONG_MAX);
	values.insert(model.next_id + 1234567);
	for (std::set<long long>::const_iterator it = values.begin(); it != values.end(); ++it)
	{
		std::vector<long long> expected;
		std::vector<long long> got;
		size_t count;

		db_model_find_value(model, *it, expected);
		got.push_back(999);
		count = db.find_value(*it, got);
		if (count != expected.size() || got != expected)
		{
			why = "find_value mismatch for " + num(*it);
			return false;
		}
	}
	for (int trial = 0; trial < 24; ++trial)
	{
		long long a;
		long long b;
		bool expected;
		bool got;

		if (model.nodes.empty() || trial == 0)
		{
			a = 0;
			b = model.next_id + 3;
		}
		else
		{
			a = db_model_pick_id(model, rng);
			b = db_model_pick_id(model, rng);
			if (trial == 1) a = model.next_id + 5;
			if (trial % 6 == 0) b = model.next_id + 5;
		}
		expected = db_model_is_ancestor(model, a, b);
		got = db.is_ancestor(a, b);
		if (got != expected)
		{
			why = "is_ancestor(" + num(a) + "," + num(b) + ")=" + std::string(got ? "true" : "false") +
				" want=" + std::string(expected ? "true" : "false");
			return false;
		}
	}
	return true;
}

static bool db_round_trip_check(Ctree_db &db, const DbModel &model, Rng &rng, std::string &why)
{
	std::string text;
	Ctree_db out;
	std::string err = "sentinel";
	std::string err2;
	std::string text2;
	DbModel loaded;

	if (!db.serialize(text))
	{
		why = "serialize failed";
		return false;
	}
	if (!out.deserialize(text, &err) || !err.empty())
	{
		why = "deserialize failed: " + err;
		return false;
	}
	if (!out.validate(&err2) || !err2.empty())
	{
		why = "validate failed: " + err2;
		return false;
	}
	if (!out.serialize(text2) || text2 != text)
	{
		why = "re-serialize differs";
		return false;
	}
	loaded = model;
	loaded.next_id = db_model_next_after_load(model);
	{
		std::string qwhy;

		if (!db_check_full(out, loaded, rng, qwhy))
		{
			why = "round-trip queries: " + qwhy;
			return false;
		}
	}
	return true;
}

static bool db_serialize_mutation_check(Ctree_db &db, DbModel &model, Rng &rng, int iteration, std::string &why)
{
	std::string base_text;
	std::string mutant;
	std::string kind;
	long long before_next;
	std::string err = "sentinel";
	bool got;

	if (!db.serialize(base_text))
	{
		why = "serialize before mutation failed";
		return false;
	}
	before_next = db.next_id();
	if (iteration == 0)
	{
		mutant = text_insert_blank_line(rng, base_text);
		kind = "blank_line";
	}
	else if (iteration == 1)
	{
		mutant = text_delete_first_char(base_text);
		kind = "delete_header";
	}
	else
	{
		mutant = base_text;
		mutate_text(rng, mutant, kind);
	}
	got = db.deserialize(mutant, &err);
	if (got)
	{
		std::string err2;
		std::string after;

		if (iteration == 1) note(why, "deleted header unexpectedly accepted");
		if (!err.empty()) note(why, "err non-empty on success: " + err);
		if (!db.validate(&err2) || !err2.empty()) note(why, "validate after load: " + err2);
		if (!db.serialize(after)) note(why, "serialize after load failed");
		else if (iteration == 0 && after != base_text) note(why, "blank-line reload changed text");
		db_rebuild_model(db, model);
		{
			std::string cwhy;

			if (!db_check_core(db, model, cwhy)) note(why, "core after load: " + cwhy);
		}
		{
			std::string fwhy;

			if (!db_check_full(db, model, rng, fwhy)) note(why, "full after load: " + fwhy);
		}
	}
	else
	{
		std::string after;

		if (iteration == 0) note(why, "blank-line mutant rejected");
		if (err.empty()) note(why, "err empty on failure");
		if (db.next_id() != before_next) note(why, "next_id changed on failed load");
		if (!db.serialize(after)) note(why, "serialize after failed load failed");
		else if (after != base_text) note(why, "state text changed on failed load");
		{
			std::string cwhy;

			if (!db_check_core(db, model, cwhy)) note(why, "core after failed load: " + cwhy);
		}
		{
			Ctree_db copy(db);
			std::string copy_text;
			bool got2 = copy.deserialize(mutant, nullptr);

			if (got2) note(why, "null-err deserialize returned true");
			if (!copy.validate()) note(why, "copy invalid after null-err load");
			if (!copy.serialize(copy_text) || copy_text != base_text) note(why, "copy state changed after null-err load");
		}
	}
	if (!why.empty() && !kind.empty()) why = kind + ": " + why;
	return why.empty();
}

static void run_db(int seed, int steps)
{
	const std::string group = "db";
	Rng rng(seed_for(seed, 0x9001ULL));
	Ctree_db db;
	DbModel model;
	bool broken = false;
	std::string why;

	{
		std::vector<long long> out;
		Ctree_db_node rec;
		std::string err;
		std::string text;
		bool ok = db.empty() && db.size() == 0 && db.root_count() == 0 && db.next_id() == 1;

		ok = ok && !db.contains(1) && !db.get_node(1, rec) && db.parent_of(1) == -1 &&
			db.child_count(1) == 0 && db.depth(1) == -1;
		out.push_back(999);
		ok = ok && !db.children(1, out) && out.empty();
		out.push_back(999);
		ok = ok && db.roots(out) && out.empty();
		out.push_back(999);
		ok = ok && !db.path(1, out) && out.empty();
		out.push_back(999);
		ok = ok && !db.subtree(1, out) && out.empty();
		out.push_back(999);
		ok = ok && db.find_label("x", out) == 0 && out.empty();
		out.push_back(999);
		ok = ok && db.find_value(0, out) == 0 && out.empty();
		ok = ok && db.validate(&err) && err.empty();
		ok = ok && db.serialize(text) && text == "tree-db/1\ncount 0\n";
		check(ok, seed, group, "db empty state");
	}

	for (int step = 0; step < steps && !broken; ++step)
	{
		int op;
		std::string desc;

		if (model.nodes.empty()) op = 0;
		else if (model.nodes.size() > 55) op = 6 + (int)rng.below(2);
		else op = (int)rng.below(11);
		desc = "db step=" + num(step) + " op=" + num(op);
		why.clear();

		if (op == 0)
		{
			long long value = db_random_value(rng);
			std::string label = db_random_label(rng);
			int type = db_random_int(rng);
			int property = db_random_int(rng);
			long long expected = model.next_id;
			long long id = db.add_root(value, label, type, property);

			desc += " add_root";
			if (id != expected)
			{
				note(why, "add_root id=" + num(id) + " want=" + num(expected));
				broken = true;
			}
			else
			{
				std::string fwhy;

				db_model_add_root(model, id, value, label, type, property);
				if (!db_check_node_fields(db, id, model.nodes[id], fwhy)) note(why, "add_root " + fwhy);
				if (db.parent_of(id) != 0) note(why, "add_root parent_of");
			}
		}
		else if (op == 1)
		{
			long long parent = db_model_pick_id(model, rng);
			long long value = db_random_value(rng);
			std::string label = db_random_label(rng);
			int type = db_random_int(rng);
			int property = db_random_int(rng);
			long long expected = model.next_id;
			long long id = db.add_child(parent, value, label, type, property);

			desc += " add_child parent=" + num(parent);
			if (id != expected)
			{
				note(why, "add_child id=" + num(id) + " want=" + num(expected));
				broken = true;
			}
			else
			{
				std::string fwhy;
				std::vector<long long> got_children;

				db_model_add_child(model, parent, id, value, label, type, property);
				if (!db_check_node_fields(db, id, model.nodes[id], fwhy)) note(why, "add_child " + fwhy);
				if (db.parent_of(id) != parent) note(why, "add_child parent_of");
				if (!db.children(parent, got_children) || got_children != model.children[parent]) note(why, "add_child children order");
			}
		}
		else if (op == 2)
		{
			long long id = rng.chance(4, 5) ? db_model_pick_id(model, rng) : db_model_unknown_id(model, rng);
			long long value = db_random_value(rng);
			std::string label = db_random_label(rng);
			int type = db_random_int(rng);
			int property = db_random_int(rng);
			bool expected = model.nodes.count(id) != 0;
			bool got = db.update_node(id, value, label, type, property);

			desc += " update id=" + num(id);
			if (got != expected)
			{
				note(why, "update expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				std::string fwhy;

				model.nodes[id].value = value;
				model.nodes[id].label = label;
				model.nodes[id].type = type;
				model.nodes[id].property = property;
				if (!db_check_node_fields(db, id, model.nodes[id], fwhy)) note(why, "update " + fwhy);
			}
		}
		else if (op == 3)
		{
			long long id = rng.chance(1, 5) ? db_model_unknown_id(model, rng) : db_model_pick_id(model, rng);
			long long value = db_random_value(rng);
			bool expected = model.nodes.count(id) != 0;
			bool got = db.set_value(id, value);

			desc += " set_value id=" + num(id);
			if (got != expected)
			{
				note(why, "set_value expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				std::string fwhy;

				model.nodes[id].value = value;
				if (!db_check_node_fields(db, id, model.nodes[id], fwhy)) note(why, "set_value " + fwhy);
			}
		}
		else if (op == 4)
		{
			long long id = rng.chance(1, 5) ? db_model_unknown_id(model, rng) : db_model_pick_id(model, rng);
			std::string label = db_random_label(rng);
			bool expected = model.nodes.count(id) != 0;
			bool got = db.set_label(id, label);

			desc += " set_label id=" + num(id);
			if (got != expected)
			{
				note(why, "set_label expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				std::string fwhy;

				model.nodes[id].label = label;
				if (!db_check_node_fields(db, id, model.nodes[id], fwhy)) note(why, "set_label " + fwhy);
			}
		}
		else if (op == 5)
		{
			long long id = rng.chance(1, 6) ? db_model_unknown_id(model, rng) : db_model_pick_id(model, rng);
			long long new_parent;
			bool id_exists = model.nodes.count(id) != 0;
			bool parent_exists;
			bool expected = false;
			bool got;

			if (rng.chance(1, 5)) new_parent = 0;
			else if (rng.chance(1, 10)) new_parent = db_model_unknown_id(model, rng);
			else new_parent = db_model_pick_id(model, rng);
			parent_exists = (new_parent == 0) || (model.nodes.count(new_parent) != 0);
			if (id_exists && parent_exists)
			{
				if (new_parent == id) expected = false;
				else if (new_parent != 0 && db_model_is_ancestor(model, id, new_parent)) expected = false;
				else expected = true;
			}
			got = db.move_node(id, new_parent);
			desc += " move id=" + num(id) + " to=" + num(new_parent);
			if (got != expected)
			{
				note(why, "move expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				if (model.nodes[id].parent != new_parent)
				{
					db_model_detach(model, id);
					model.nodes[id].parent = new_parent;
					if (new_parent == 0) model.roots.push_back(id);
					else model.children[new_parent].push_back(id);
				}
				if (db.parent_of(id) != new_parent) note(why, "move parent_of");
				if (new_parent == 0)
				{
					std::vector<long long> got_roots;

					if (!db.roots(got_roots) || got_roots != model.roots) note(why, "move roots order");
				}
				else
				{
					std::vector<long long> got_children;

					if (!db.children(new_parent, got_children) || got_children != model.children[new_parent]) note(why, "move children order");
				}
			}
		}
		else if (op == 6)
		{
			long long id = rng.chance(4, 5) ? db_model_pick_id(model, rng) : db_model_unknown_id(model, rng);
			bool exists = model.nodes.count(id) != 0;
			bool expected = false;
			bool got;

			if (exists)
			{
				std::vector<long long> kids;

				db_model_children(model, id, kids);
				expected = kids.empty();
			}
			got = db.remove_node(id, false);
			desc += " remove_leaf id=" + num(id);
			if (got != expected)
			{
				note(why, "remove_leaf expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				db_model_detach(model, id);
				model.nodes.erase(id);
				model.children.erase(id);
				if (db.contains(id)) note(why, "remove_leaf still contains");
			}
		}
		else if (op == 7)
		{
			long long id = rng.chance(6, 7) ? db_model_pick_id(model, rng) : db_model_unknown_id(model, rng);
			bool expected = model.nodes.count(id) != 0;
			bool got = db.remove_node(id, true);
			std::vector<long long> doomed;

			desc += " remove_subtree id=" + num(id);
			if (got != expected)
			{
				note(why, "remove_subtree expected=" + std::string(expected ? "true" : "false") + " got=" + std::string(got ? "true" : "false"));
				broken = true;
			}
			else if (got)
			{
				db_model_subtree(model, id, doomed);
				db_model_remove_subtree(model, id);
				for (size_t i = 0; i < doomed.size(); ++i)
				{
					if (db.contains(doomed[i])) note(why, "remove_subtree still contains " + num(doomed[i]));
				}
			}
		}
		else if (op == 8)
		{
			long long id = rng.chance(1, 7) ? db_model_unknown_id(model, rng) : db_model_pick_id(model, rng);
			std::string qwhy;
			std::string label;
			long long value;
			std::vector<long long> expected;
			std::vector<long long> got;
			size_t count;

			if (!db_check_node_queries(db, model, id, qwhy)) note(why, "query node " + num(id) + ": " + qwhy);
			if (!model.nodes.empty() && rng.chance(1, 2))
			{
				long long pick = db_model_pick_id(model, rng);

				label = model.nodes[pick].label;
				value = model.nodes[pick].value;
			}
			else
			{
				label = db_random_label(rng);
				value = db_random_value(rng);
			}
			db_model_find_label(model, label, expected);
			got.push_back(999);
			count = db.find_label(label, got);
			if (count != expected.size() || got != expected) note(why, "query find_label " + bytes_label_of(label));
			db_model_find_value(model, value, expected);
			got.assign(1, 999);
			count = db.find_value(value, got);
			if (count != expected.size() || got != expected) note(why, "query find_value " + num(value));
		}
		else if (op == 9)
		{
			long long unknown = db_model_unknown_id(model, rng);
			std::string before_text;
			std::string after_text;
			long long before_next = db.next_id();
			std::vector<long long> out;
			Ctree_db_node rec;
			bool before_ok = db.serialize(before_text);
			bool ok = before_ok;

			ok = ok && db.add_child(unknown, 1, "x", 0, 0) == -1;
			ok = ok && db.add_child(-3, 1, "x", 0, 0) == -1;
			ok = ok && !db.update_node(unknown, 1, "u", 0, 0);
			ok = ok && !db.set_value(unknown, 1) && !db.set_label(unknown, "u");
			ok = ok && !db.remove_node(unknown, false) && !db.remove_node(unknown, true);
			ok = ok && !db.move_node(unknown, 0);
			if (!model.nodes.empty())
			{
				long long existing = db_model_pick_id(model, rng);

				ok = ok && !db.move_node(existing, unknown);
				ok = ok && !db.move_node(existing, existing);
				{
					std::vector<long long> kids;

					db_model_children(model, existing, kids);
					if (!kids.empty()) ok = ok && !db.move_node(existing, kids[0]);
				}
			}
			out.push_back(999);
			ok = ok && !db.children(unknown, out) && out.empty();
			out.push_back(999);
			ok = ok && !db.path(unknown, out) && out.empty();
			out.push_back(999);
			ok = ok && !db.subtree(unknown, out) && out.empty();
			ok = ok && !db.get_node(unknown, rec) && !db.contains(unknown);
			ok = ok && db.parent_of(unknown) == -1 && db.child_count(unknown) == 0 && db.depth(unknown) == -1;
			ok = ok && !db.is_ancestor(unknown, unknown) && !db.is_ancestor(0, unknown);
			{
				std::string missing = "__db_missing_label__";
				std::vector<long long> got;
				long long missing_value = model.next_id + 424242;

				got.push_back(999);
				ok = ok && db.find_label(missing, got) == 0 && got.empty();
				got.push_back(999);
				ok = ok && db.find_value(missing_value, got) == 0 && got.empty();
			}
			if (!ok)
			{
				note(why, "invalid operation returned unexpected result");
				broken = true;
			}
			if (db.next_id() != before_next)
			{
				note(why, "invalid operation changed next_id");
				broken = true;
			}
			if (!db.serialize(after_text))
			{
				note(why, "serialize after invalid ops failed");
				broken = true;
			}
			else if (before_ok && after_text != before_text)
			{
				note(why, "invalid operations changed serialized state");
				broken = true;
			}
		}
		else
		{
			std::string before_text;
			std::string after_text;
			long long before_next = db.next_id();
			bool before_ok = db.serialize(before_text);
			bool ok = before_ok;

			{
				Ctree_db copy(db);
				long long copy_next = copy.next_id();
				long long new_id = copy.add_root(424242, "copy-only", 3, 4);
				std::string copy_text;
				std::vector<long long> got_roots;

				ok = ok && new_id == copy_next;
				ok = ok && copy.size() == db.size() + 1;
				ok = ok && copy.validate();
				ok = ok && copy.roots(got_roots);
				if (!db.serialize(after_text) || after_text != before_text) ok = false;
				if (db.next_id() != before_next) ok = false;
				if (!copy.serialize(copy_text)) ok = false;
			}
			{
				Ctree_db assigned;

				assigned = db;
				assigned = assigned;
				if (assigned.serialize(after_text) && after_text != before_text) ok = false;
				assigned.update_node(db_model_pick_id(model, rng), 7, "assigned", 1, 2);
				if (!db.serialize(after_text) || after_text != before_text) ok = false;
			}
			desc += " copy";
			if (!ok)
			{
				note(why, "copy/assignment independence failed");
				broken = true;
			}
		}

		if (!broken)
		{
			std::string cwhy;

			if (!db_check_core(db, model, cwhy))
			{
				note(why, cwhy);
				broken = true;
			}
		}
		check(why.empty(), seed, group, desc + (why.empty() ? "" : " " + why));

		if (!broken && (step + 1) % 10 == 0)
		{
			std::string fwhy;
			bool fok = db_check_full(db, model, rng, fwhy);

			check(fok, seed, group, "db step=" + num(step) + " full: " + fwhy);
			if (!fok) broken = true;
		}
		if (!broken && (step + 1) % 15 == 0)
		{
			std::string rwhy;
			bool rok = db_round_trip_check(db, model, rng, rwhy);

			check(rok, seed, group, "db step=" + num(step) + " round-trip: " + rwhy);
		}
	}

	if (!broken)
	{
		std::string fwhy;
		bool fok = db_check_full(db, model, rng, fwhy);

		check(fok, seed, group, "db final full: " + fwhy);
		if (fok)
		{
			std::string rwhy;
			bool rok = db_round_trip_check(db, model, rng, rwhy);
			int mutations = steps / 4;

			check(rok, seed, group, "db final round-trip: " + rwhy);
			if (mutations < 2) mutations = 2;
			for (int it = 0; it < mutations; ++it)
			{
				std::string mwhy;
				bool mok = db_serialize_mutation_check(db, model, rng, it, mwhy);

				check(mok, seed, group, "db mutation=" + num(it) + ": " + mwhy);
			}
			{
				std::string mfwhy;
				bool mfok = db_check_full(db, model, rng, mfwhy);

				check(mfok, seed, group, "db final after mutations: " + mfwhy);
			}
		}
	}
}

// ---------------------------------------------------------------------
// Command line and entry point
// ---------------------------------------------------------------------


// ---------------------------------------------------------------------
// Group 10: ordered maps (Ctree_map / Ctree_payload_map) differential and
// iterator/range/copy/self-assignment checks.
// ---------------------------------------------------------------------

static unsigned long long ll_magnitude(long long value)
{
	return (value < 0) ? (unsigned long long)(-(value + 1)) + 1ULL : (unsigned long long)value;
}

template <typename Map, typename Model>
static bool map_verify(Map &m, const Model &model, Rng &rng, std::string &why)
{
	std::vector<long long> ek;
	std::vector<long long> ev;
	typename Model::const_iterator mit;
	std::vector<std::pair<long long, long long> > in;
	typename Map::iterator it;
	typename Map::const_iterator cit;
	size_t i;

	if (!m.validate()) { why = "validate"; return false; }
	if (m.size() != model.size()) { why = "size"; return false; }
	if (m.empty() != model.empty()) { why = "empty"; return false; }
	if (m.height() < 0 || (m.height() == 0) != model.empty()) { why = "height"; return false; }
	for (mit = model.begin(); mit != model.end(); ++mit)
	{
		ek.push_back(mit->first);
		ev.push_back(mit->second);
	}
	m.inorder(in);
	if (in.size() != ek.size()) { why = "inorder size"; return false; }
	for (i = 0; i < ek.size(); ++i)
	{
		if (in[i].first != ek[i] || in[i].second != ev[i]) { why = "inorder content"; return false; }
	}
	//Forward and reverse iterator walks must reproduce model order/value.
	it = m.begin();
	for (i = 0; i < ek.size(); ++i, ++it)
	{
		if (it == m.end() || it->first != ek[i] || it->second != ev[i]) { why = "forward iterator"; return false; }
	}
	if (it != m.end()) { why = "forward end"; return false; }
	it = m.end();
	for (i = ek.size(); i > 0; --i)
	{
		if (it == m.begin()) { why = "reverse begin"; return false; }
		--it;
		if (it->first != ek[i - 1] || it->second != ev[i - 1]) { why = "reverse iterator"; return false; }
	}
	//Random point/range queries against the model.
	for (int q = 0; q < 7; ++q)
	{
		long long k = rng.between(-26, 26);
		long long expected = 0;
		bool has = false;
		typename Model::const_iterator lb = model.lower_bound(k);
		typename Model::const_iterator ub = model.upper_bound(k);
		std::pair<typename Map::iterator, typename Map::iterator> eq;
		typename Map::iterator lit;
		typename Map::iterator uit;

		has = (lb != model.end() && lb->first == k);
		{
			bool exact = has;

			if (m.contains(k) != exact || m.count(k) != (exact ? (size_t)1 : (size_t)0))
		{
			why = "contains/count"; return false;
		}
		expected = 0;
		for (mit = model.begin(); mit != model.end() && mit != lb; ++mit) ++expected;
		if (m.rank(k) != (size_t)expected) { why = "rank"; return false; }
		//floor: greatest key <= k in comparator order
		{
			long long ok = 0;
			long long ov = 0;
			long long want_value = 0;

			has = (ub != model.begin());
			if (has) { typename Model::const_iterator p = ub; --p; expected = p->first; want_value = p->second; }
			if (m.floor(k, ok, ov) != has ||
				(has && (ok != expected || ov != want_value))) { why = "floor"; return false; }
			has = (lb != model.end());
			if (has) { expected = lb->first; want_value = lb->second; }
			if (m.ceil(k, ok, ov) != has ||
				(has && (ok != expected || ov != want_value))) { why = "ceil"; return false; }
			has = (lb != model.begin());
			if (has) { typename Model::const_iterator p = lb; --p; expected = p->first; want_value = p->second; }
			if (m.predecessor(k, ok, ov) != has ||
				(has && (ok != expected || ov != want_value))) { why = "predecessor"; return false; }
			has = (ub != model.end());
			if (has) { expected = ub->first; want_value = ub->second; }
			if (m.successor(k, ok, ov) != has ||
				(has && (ok != expected || ov != want_value))) { why = "successor"; return false; }
		}
		lit = m.lower_bound(k);
		if ((lb == model.end()) != (lit == m.end()) ||
			(lb != model.end() && lit->first != lb->first)) { why = "lower_bound"; return false; }
		uit = m.upper_bound(k);
		if ((ub == model.end()) != (uit == m.end()) ||
			(ub != model.end() && uit->first != ub->first)) { why = "upper_bound"; return false; }
		eq = m.equal_range(k);
		if ((eq.first == m.end()) != (lit == m.end()) ||
			(eq.first != m.end() && eq.first->first != lit->first) ||
			(eq.second == m.end()) != (uit == m.end()) ||
			(eq.second != m.end() && eq.second->first != uit->first)) { why = "equal_range"; return false; }
		//point lookup
		{
			long long got = 0;

			if (m.get(k, got) != exact || (exact && got != model.find(k)->second))
			{
				why = "get"; return false;
			}
			if ((m.find(k) != nullptr) != exact) { why = "find"; return false; }
			it = m.find_it(k);
			if ((it == m.end()) != !exact || (exact && it->second != model.find(k)->second))
			{
				why = "find_it"; return false;
			}
		}
		}
	}
	if (!model.empty())
	{
		size_t idx = (size_t)rng.below((unsigned long long)model.size());
		long long ok = 0;
		long long ov = 0;
		typename Model::const_iterator p = model.begin();
		long long mk = 0;
		long long mv = 0;

		for (i = 0; i < idx; ++i) ++p;
		if (!m.kth(idx, ok, ov) || ok != p->first || ov != p->second)
		{
			why = "kth"; return false;
		}
		ok = 777;
		ov = 777;
		if (m.kth(model.size(), ok, ov) || ok != 777 || ov != 777)
		{
			why = "kth out of range"; return false;
		}
		typename Model::const_iterator first = model.begin();
		typename Model::const_reverse_iterator last = model.rbegin();

		if (!m.min(mk, mv) || mk != first->first || mv != first->second)
		{
			why = "min"; return false;
		}
		if (!m.max(mk, mv) || mk != last->first || mv != last->second)
		{
			why = "max"; return false;
		}
	}
	//Inclusive range in comparator order.
	{
		typename Map::key_compare comp = m.key_comp();
		long long x = rng.between(-20, 20);
		long long y = rng.between(-20, 20);
		std::vector<long long> expected;
		std::pair<typename Map::iterator, typename Map::iterator> r;
		size_t count = 0;

		if (comp(y, x)) std::swap(x, y);//x precedes y in comparator order
		for (mit = model.begin(); mit != model.end(); ++mit)
		{
			if (!comp(mit->first, x) && !comp(y, mit->first))
			{
				expected.push_back(mit->first);
				++count;
			}
		}
		r = m.range(x, y);
		i = 0;
		for (it = r.first; it != r.second; ++it, ++i)
		{
			if (i >= expected.size() || it->first != expected[i]) { why = "range"; return false; }
		}
		if (i != expected.size()) { why = "range count"; return false; }
		if (m.range_count(x, y) != count) { why = "range_count"; return false; }
	}
	return true;
}

template <typename Map, typename Model>
static void run_map_typed(int seed, int steps, const std::string &tag, unsigned long long salt)
{
	const std::string group = "map";
	Rng rng(seed_for(seed, salt));
	Map m;
	Model model;
	std::string why;
	bool ok = map_verify(m, model, rng, why);

	check(ok, seed, group, tag + " initial: " + why);
	for (int step = 0; step < steps; ++step)
	{
		int op = (int)rng.below(12);
		long long k = rng.between(-18, 18);
		long long v = rng.between(-500, 500);
		std::string step_why;
		bool got = false;
		bool want = false;

		switch (op)
		{
			case 0:
				got = m.insert(k, v);
				want = model.insert(std::make_pair(k, v)).second;
				if (got != want) step_why = "insert result";
				break;
			case 1:
			{
				bool existed = model.find(k) != model.end();

				got = m.insert_or_assign(k, v);
				model[k] = v;
				if (got != !existed) step_why = "insert_or_assign result";
				break;
			}
			case 2:
			{
				long long mk = k;
				long long mv = v;

				got = m.insert(std::move(mk), std::move(mv));
				want = model.insert(std::make_pair(k, v)).second;
				if (got != want) step_why = "move insert result";
				break;
			}
			case 3:
				got = m.erase(k);
				want = (model.erase(k) != 0);
				if (got != want) step_why = "erase result";
				break;
			case 4:
				m[k] = v;
				model[k] = v;
				break;
			case 5:
			{
				std::vector<long long> keys;
				typename Model::const_iterator mit;
				size_t idx;
				typename Map::iterator it;
				typename Map::iterator next_expected;
				typename Map::iterator ret;

				if (m.empty()) break;
				for (mit = model.begin(); mit != model.end(); ++mit) keys.push_back(mit->first);
				idx = (size_t)rng.below((unsigned long long)keys.size());
				it = m.begin();
				for (size_t j = 0; j < idx; ++j) ++it;
				next_expected = it;
				++next_expected;
				if (next_expected != m.end())
				{
					long long expected_key = keys[idx + 1];

					model.erase(keys[idx]);
					ret = m.erase(it);
					if (ret == m.end() || ret->first != expected_key) step_why = "erase(iterator) next";
				}
				else
				{
					model.erase(keys[idx]);
					ret = m.erase(it);
					if (ret != m.end()) step_why = "erase(iterator) end";
				}
				break;
			}
			case 6:
			{
				std::vector<long long> keys;
				typename Model::const_iterator mit;
				size_t a;
				size_t b;
				typename Map::iterator first;
				typename Map::iterator last;
				typename Map::iterator ret;

				if (m.empty()) break;
				for (mit = model.begin(); mit != model.end(); ++mit) keys.push_back(mit->first);
				a = (size_t)rng.below((unsigned long long)(keys.size() + 1));
				b = a + (size_t)rng.below((unsigned long long)(keys.size() - a + 1));
				first = m.begin();
				for (size_t j = 0; j < a; ++j) ++first;
				last = m.begin();
				for (size_t j = 0; j < b; ++j) ++last;
				for (size_t j = a; j < b; ++j) model.erase(keys[j]);
				ret = m.erase(first, last);
				if (b == keys.size())
				{
					if (ret != m.end()) step_why = "erase(range) end";
				}
				else if (ret == m.end() || ret->first != keys[b]) step_why = "erase(range) next";
				break;
			}
			case 7:
				if (rng.chance(1, 8))
				{
					m.clear();
					model.clear();
				}
				break;
			case 8:
			{
				Map cp(m);
				Map assigned;
				std::vector<long long> one;
				std::vector<long long> two;

				if (!cp.validate() || cp.size() != model.size()) step_why = "copy validate/size";
				assigned = cp;
				if (!assigned.validate() || assigned.size() != model.size()) step_why = "assign validate/size";
				cp = cp;
				if (!cp.validate() || cp.size() != model.size()) step_why = "self-assign validate/size";
				if (step_why.empty() && !model.empty())
				{
					typename Model::const_iterator mit = model.begin();
					typename Map::iterator copy_it = cp.begin();

					if (copy_it->first != mit->first || copy_it->second != mit->second)
					{
						step_why = "copy content";
					}
				}
				(void)one;
				(void)two;
				break;
			}
			case 9:
			{
				Map empty;

				m.swap(empty);
				if (!m.empty() || empty.size() != model.size()) step_why = "swap hands over content";
				m.swap(empty);
				if (m.size() != model.size()) step_why = "swap hand back";
				break;
			}
			case 10:
			{
				if (model.empty())
				{
					m.clear();
					model.clear();
				}
				break;
			}
			case 11:
			{
				long long x = rng.between(-18, 18);
				long long y = rng.between(-500, 500);

				m.insert_or_assign(x, y);
				model[x] = y;
				break;
			}
		}
		check(step_why.empty(), seed, group, tag + " step=" + num(step) + " op=" + num(op) + ": " + step_why);
		if (step % 2 == 0)
		{
			why.clear();
			ok = map_verify(m, model, rng, why);
			check(ok, seed, group, tag + " step=" + num(step) + " verify: " + why);
		}
	}
	why.clear();
	ok = map_verify(m, model, rng, why);
	check(ok, seed, group, tag + " final: " + why);
}

static int payload_abs_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	long long x = 0;
	long long y = 0;
	unsigned long long ax;
	unsigned long long ay;
	bool reversed = (ctx == nullptr);

	a.to_int(x);
	b.to_int(y);
	ax = ll_magnitude(x);
	ay = ll_magnitude(y);
	if (ax != ay) return reversed ? (ax < ay ? 1 : -1) : (ax < ay ? -1 : 1);
	if (x != y) return reversed ? (x < y ? 1 : -1) : (x < y ? -1 : 1);
	return 0;
}

struct PayloadAbsModelLess
{
	bool operator()(long long a, long long b) const
	{
		unsigned long long aa = ll_magnitude(a);
		unsigned long long bb = ll_magnitude(b);

		if (aa != bb) return aa < bb;
		return a < b;
	}
};

static bool payload_map_verify(Ctree_payload_map &pm, const std::map<long long, long long> &model,
	Rng &rng, bool custom, std::string &why)
{
	std::vector<long long> ek;
	std::vector<long long> ev;
	std::vector<tree_payload> keys;
	std::vector<tree_payload> values;
	Ctree_payload_map::iterator it;
	std::map<long long, long long>::const_iterator mit;
	size_t i;
	long long outk = 0;
	long long outv = 0;

	if (!pm.validate()) { why = "validate"; return false; }
	if (pm.size() != model.size() || pm.empty() != model.empty() || pm.height() < 0)
	{
		why = "size/empty/height"; return false;
	}
	for (mit = model.begin(); mit != model.end(); ++mit)
	{
		ek.push_back(mit->first);
		ev.push_back(mit->second);
	}
	pm.inorder_keys(keys);
	pm.inorder_values(values);
	if (keys.size() != ek.size() || values.size() != ek.size()) { why = "inorder size"; return false; }
	for (i = 0; i < ek.size(); ++i)
	{
		long long k = 0;
		long long v = 0;

		if (!keys[i].to_int(k) || !values[i].to_int(v) || k != ek[i] || v != ev[i])
		{
			why = "inorder content"; return false;
		}
	}
	it = pm.begin();
	for (i = 0; i < ek.size(); ++i, ++it)
	{
		long long k = 0;
		long long v = 0;

		if (it == pm.end() || !it->first.to_int(k) || !it->second.to_int(v) ||
			k != ek[i] || v != ev[i]) { why = "iterator"; return false; }
	}
	if (it != pm.end()) { why = "iterator end"; return false; }
	for (int q = 0; q < 6; ++q)
	{
		long long k = rng.between(-18, 18);
		tree_payload pk = tree_payload::make_int(k);
		tree_payload ok;
		tree_payload ov;
		bool has = (model.find(k) != model.end());
		bool expected = false;
		long long want = 0;

		if (pm.contains(pk) != has || pm.count(pk) != (has ? (size_t)1 : (size_t)0))
		{
			why = "contains/count"; return false;
		}
		if (pm.get_value(pk, ov) != has || (has && (!ov.to_int(want) || want != model.find(k)->second)))
		{
			why = "get_value"; return false;
		}
		if ((pm.find_value(pk) != nullptr) != has) { why = "find_value"; return false; }
		{
			size_t rank = 0;

			for (mit = model.begin(); mit != model.end() && mit->first < k; ++mit) ++rank;
			if (pm.rank(pk) != rank) { why = "rank"; return false; }
		}
		if (!custom)
		{
			std::map<long long, long long>::const_iterator lb = model.lower_bound(k);
			std::map<long long, long long>::const_iterator ub = model.upper_bound(k);
			Ctree_payload_map::iterator lit = pm.lower_bound(pk);
			Ctree_payload_map::iterator uit = pm.upper_bound(pk);

			if ((lb == model.end()) != (lit == pm.end())) { why = "lower_bound"; return false; }
			if (lb != model.end() && (!lit->first.to_int(want) || want != lb->first))
			{
				why = "lower_bound key"; return false;
			}
			if ((ub == model.end()) != (uit == pm.end())) { why = "upper_bound"; return false; }
			if (ub != model.end() && (!uit->first.to_int(want) || want != ub->first))
			{
				why = "upper_bound key"; return false;
			}
			expected = (ub != model.begin());
			if (expected) { std::map<long long, long long>::const_iterator p = ub; --p; want = p->first; }
			if (pm.floor(pk, ok, ov) != expected || (expected && (!ok.to_int(outk) || outk != want)))
			{
				why = "floor"; return false;
			}
			expected = (lb != model.end());
			if (expected) want = lb->first;
			if (pm.ceil(pk, ok, ov) != expected || (expected && (!ok.to_int(outk) || outk != want)))
			{
				why = "ceil"; return false;
			}
			expected = (lb != model.begin());
			if (expected) { std::map<long long, long long>::const_iterator p = lb; --p; want = p->first; }
			if (pm.predecessor(pk, ok, ov) != expected ||
				(expected && (!ok.to_int(outk) || outk != want))) { why = "predecessor"; return false; }
			expected = (ub != model.end());
			if (expected) want = ub->first;
			if (pm.successor(pk, ok, ov) != expected ||
				(expected && (!ok.to_int(outk) || outk != want))) { why = "successor"; return false; }
		}
	}
	if (!model.empty())
	{
		size_t idx = (size_t)rng.below((unsigned long long)model.size());
		std::map<long long, long long>::const_iterator p = model.begin();
		tree_payload ok;
		tree_payload ov;

		for (i = 0; i < idx; ++i) ++p;
		if (!pm.kth(idx, ok, ov) || !ok.to_int(outk) || outk != p->first ||
			!ov.to_int(outv) || outv != p->second) { why = "kth"; return false; }
	}
	if (!custom && !model.empty())
	{
		long long x = rng.between(-15, 15);
		long long y = rng.between(-15, 15);
		long long lo = std::min(x, y);
		long long hi = std::max(x, y);
		std::vector<long long> expected;
		Ctree_payload_map::iterator first;
		Ctree_payload_map::iterator last;

		for (mit = model.begin(); mit != model.end(); ++mit)
		{
			if (mit->first >= lo && mit->first <= hi) expected.push_back(mit->first);
		}
		std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator> r =
			pm.range(tree_payload::make_int(lo), tree_payload::make_int(hi));
		first = r.first;
		last = r.second;
		i = 0;
		for (it = first; it != last; ++it, ++i)
		{
			long long k = 0;

			if (i >= expected.size() || !it->first.to_int(k) || k != expected[i])
			{
				why = "range"; return false;
			}
		}
		if (i != expected.size()) { why = "range count"; return false; }
		if (pm.range_count(tree_payload::make_int(lo), tree_payload::make_int(hi)) != expected.size())
		{
			why = "range_count"; return false;
		}
	}
	return true;
}

static void run_map(int seed, int steps)
{
	const std::string group = "map";

	run_map_typed<Ctree_map<long long, long long>, std::map<long long, long long> >(
		seed, steps, "asc", 0x4D415031ULL);
	run_map_typed<Ctree_map<long long, long long, std::greater<long long> >,
		std::map<long long, long long, std::greater<long long> > >(
		seed, steps / 2 + 10, "desc", 0x4D415032ULL);

	//Ctree_payload_map default order, then custom comparator + preserved ctx.
	{
		Rng rng(seed_for(seed, 0x50415931ULL));
		Ctree_payload_map pm;
		std::map<long long, long long> model;
		std::string why;
		bool ok = payload_map_verify(pm, model, rng, false, why);

		check(ok, seed, group, "payload initial: " + why);
		for (int step = 0; step < steps; ++step)
		{
			int op = (int)rng.below(7);
			long long k = rng.between(-16, 16);
			long long v = rng.between(-400, 400);
			tree_payload pk = tree_payload::make_int(k);
			tree_payload pv = tree_payload::make_int(v);
			std::string step_why;

			switch (op)
			{
				case 0:
				{
					bool want = (model.find(k) == model.end());
					bool got = pm.insert(pk, pv);

					if (want) model[k] = v;
					if (got != want) step_why = "insert";
					break;
				}
				case 1:
				{
					bool want = (model.find(k) == model.end());
					bool got = pm.insert_or_assign(pk, pv);

					model[k] = v;
					if (got != want) step_why = "insert_or_assign";
					break;
				}
				case 2:
					if (pm.erase(pk) != (model.erase(k) != 0)) step_why = "erase";
					break;
				case 3:
					pm[pk] = pv;
					model[k] = v;
					break;
				case 4:
					if (pm.empty())
					{
						if (!model.empty()) step_why = "model/empty mismatch";
					}
					else
					{
						size_t idx = (size_t)rng.below((unsigned long long)model.size());
						Ctree_payload_map::iterator it = pm.begin();
						std::map<long long, long long>::const_iterator mit = model.begin();
						long long key = 0;
						long long next_key = 0;
						bool has_next = false;

						for (size_t j = 0; j < idx; ++j, ++it, ++mit) {}
						if (!it->first.to_int(key)) step_why = "iterator key";
						else
						{
							std::map<long long, long long>::const_iterator nmit = mit;
							++nmit;
							if (nmit != model.end()) { has_next = true; next_key = nmit->first; }
							model.erase(key);
							it = pm.erase(it);
							if (has_next)
							{
								long long got = 0;

								if (it == pm.end() || !it->first.to_int(got) || got != next_key)
								{
									step_why = "erase(iterator) next";
								}
							}
							else if (it != pm.end()) step_why = "erase(iterator) end";
						}
					}
					break;
				case 5:
					if (rng.chance(1, 10))
					{
						pm.clear();
						model.clear();
					}
					break;
				case 6:
				{
					Ctree_payload_map copy(pm);
					Ctree_payload_map assigned;

					if (!copy.validate() || copy.size() != model.size())
					{
						step_why = "copy validate/size";
					}
					assigned = copy;
					if (!assigned.validate() || assigned.size() != model.size())
					{
						step_why = "assign validate/size";
					}
					pm = pm;
					if (!pm.validate() || pm.size() != model.size())
					{
						step_why = "self-assign validate/size";
					}
					break;
				}
			}
			check(step_why.empty(), seed, group,
				"payload step=" + num(step) + " op=" + num(op) + ": " + step_why);
			if (step % 2 == 0)
			{
				why.clear();
				ok = payload_map_verify(pm, model, rng, false, why);
				check(ok, seed, group, "payload step=" + num(step) + " verify: " + why);
			}
		}
		why.clear();
		ok = payload_map_verify(pm, model, rng, false, why);
		check(ok, seed, group, "payload final: " + why);
	}
	{
		Rng rng(seed_for(seed, 0x50415932ULL));
		void *ctx = (void *)(std::uintptr_t)0x1234;
		Ctree_payload_map pm(payload_abs_cmp, ctx);
		std::map<long long, long long, PayloadAbsModelLess> model;
		std::string why;

		for (int step = 0; step < steps; ++step)
		{
			int op = (int)rng.below(5);
			long long k = rng.between(-12, 12);
			long long v = rng.between(-300, 300);
			tree_payload pk = tree_payload::make_int(k);
			tree_payload pv = tree_payload::make_int(v);
			std::string step_why;

			switch (op)
			{
				case 0:
				{
					bool want = (model.find(k) == model.end());
					bool got = pm.insert(pk, pv);

					if (want) model[k] = v;
					if (got != want) step_why = "insert";
					break;
				}
				case 1:
					if (pm.erase(pk) != (model.erase(k) != 0)) step_why = "erase";
					break;
				case 2:
					pm[pk] = pv;
					model[k] = v;
					break;
				case 3:
				{
					Ctree_payload_map copy(pm);
					Ctree_payload_map assigned;
					bool mk = false;

					copy.min(pk, pv);
					assigned = pm;
					pm = pm;
					if (pm.key_comparator() != payload_abs_cmp ||
						pm.key_comparator_ctx() != ctx)
					{
						step_why = "ctx not preserved";
					}
					else if (!pm.validate() || !copy.validate() || !assigned.validate())
					{
						step_why = "copy validate";
					}
					(void)mk;
					break;
				}
				case 4:
					if (rng.chance(1, 12))
					{
						pm.clear();
						model.clear();
					}
					break;
			}
			check(step_why.empty(), seed, group,
				"payload-abs step=" + num(step) + " op=" + num(op) + ": " + step_why);
			if (step % 3 == 0)
			{
				std::vector<long long> ek;
				std::vector<tree_payload> keys;
				std::vector<tree_payload> values;
				std::map<long long, long long, PayloadAbsModelLess>::const_iterator mit;

				if (!pm.validate()) why = "validate";
				for (mit = model.begin(); mit != model.end(); ++mit) ek.push_back(mit->first);
				pm.inorder_keys(keys);
				pm.inorder_values(values);
				if (keys.size() != ek.size() || values.size() != ek.size())
				{
					why = "inorder size";
				}
				else
				{
					for (size_t i = 0; i < ek.size(); ++i)
					{
						long long k = 0;
						long long v = 0;

						if (!keys[i].to_int(k) || k != ek[i] || !values[i].to_int(v) ||
							v != model.find(ek[i])->second) { why = "inorder content"; break; }
					}
				}
				if (why.empty() && !model.empty())
				{
					tree_payload ok;
					tree_payload ov;
					long long got = 0;

					if (!pm.min(ok, ov) || !ok.to_int(got) ||
						got != ek.front()) why = "min";
					else if (!pm.max(ok, ov) || !ok.to_int(got) ||
						got != ek.back()) why = "max";
					else if (!pm.kth(ek.size() / 2, ok, ov) || !ok.to_int(got) ||
						got != ek[ek.size() / 2]) why = "kth";
				}
				check(why.empty(), seed, group,
					"payload-abs verify step=" + num(step) + ": " + why);
			}
		}
		why.clear();
		check(pm.validate() && pm.size() == model.size() && pm.key_comparator() == payload_abs_cmp &&
			pm.key_comparator_ctx() == ctx, seed, group,
			"payload-abs final: " + why);
	}
}

// ---------------------------------------------------------------------
// Group 11: wrapping-aggregate differential fuzz (segment/HLD/LCT/Fenwick/
// legacy algo) with LLONG_MIN/LLONG_MAX values and lazy updates.
// ---------------------------------------------------------------------

static long long fuzz_wrap_add(long long a, long long b)
{
	return (long long)((unsigned long long)a + (unsigned long long)b);
}

static long long fuzz_extreme(Rng &rng)
{
	static const long long values[] = {
		0, 1, -1, 2, -2, 42, -42, LLONG_MAX, LLONG_MIN,
		LLONG_MAX - 1, LLONG_MIN + 1, LLONG_MAX / 2, LLONG_MIN / 2
	};

	return values[rng.below(sizeof(values) / sizeof(values[0]))];
}

static void run_overflow(int seed, int steps)
{
	const std::string group = "overflow";

	//Segment tree: exact sum/min/max under wrapping lazy range adds.
	{
		Rng rng(seed_for(seed, 0x53454731ULL));
		Ctree_segment seg;
		std::vector<long long> model;
		int n = 1 + (int)rng.below(12);
		bool ok = true;
		std::string why;

		for (int i = 0; i < n; ++i) model.push_back(fuzz_extreme(rng));
		seg.build(model);
		check(seg.size() == (size_t)n, seed, group, "segment size");
		for (int s = 0; s < 26 && ok; ++s)
		{
			int op = (int)rng.below(4);
			int a = (int)rng.below((unsigned long long)n);
			int b = (int)rng.below((unsigned long long)n);
			long long delta = fuzz_extreme(rng);

			if (a > b) std::swap(a, b);
			if (op == 0)
			{
				seg.point_set(a, delta);
				model[(size_t)a] = delta;
			}
			else if (op == 1)
			{
				seg.point_add(a, delta);
				model[(size_t)a] = fuzz_wrap_add(model[(size_t)a], delta);
			}
			else if (op == 2)
			{
				seg.range_add(a, b, delta);
				for (int i = a; i <= b; ++i) model[(size_t)i] = fuzz_wrap_add(model[(size_t)i], delta);
			}
			else
			{
				seg.range_add(0, n - 1, delta);
				for (int i = 0; i < n; ++i) model[(size_t)i] = fuzz_wrap_add(model[(size_t)i], delta);
			}
			for (int i = 0; i < n && ok; ++i)
			{
				long long v = 0;

				if (!seg.value_at(i, v) || v != model[(size_t)i]) { ok = false; why = "segment value"; }
			}
			if (ok)
			{
				long long s1 = 0;
				long long lo = LLONG_MAX;
				long long hi = LLONG_MIN;
				long long q = 0;

				for (int i = 0; i < n; ++i)
				{
					s1 = fuzz_wrap_add(s1, model[(size_t)i]);
					if (model[(size_t)i] < lo) lo = model[(size_t)i];
					if (model[(size_t)i] > hi) hi = model[(size_t)i];
				}
				if (!seg.range_sum(0, n - 1, q) || q != s1) { ok = false; why = "segment sum"; }
				else if (!seg.range_min(0, n - 1, q) || q != lo) { ok = false; why = "segment min"; }
				else if (!seg.range_max(0, n - 1, q) || q != hi) { ok = false; why = "segment max"; }
			}
		}
		check(ok, seed, group, "segment wrap differential: " + why);
	}

	//Fenwick prefix/range wrapping.
	{
		Rng rng(seed_for(seed, 0x46454E31ULL));
		Ctree_fenwick bit;
		std::vector<long long> model;
		int n = 1 + (int)rng.below(12);
		bool ok = true;
		std::string why;

		for (int i = 0; i < n; ++i) model.push_back(fuzz_extreme(rng));
		bit.build(model);
		for (int s = 0; s < 20 && ok; ++s)
		{
			int idx = (int)rng.below((unsigned long long)n);
			long long delta = fuzz_extreme(rng);

			bit.add(idx, delta);
			model[(size_t)idx] = fuzz_wrap_add(model[(size_t)idx], delta);
			for (int i = 0; i < n && ok; ++i)
			{
				long long sum = 0;
				long long q = 0;

				for (int j = 0; j <= i; ++j) sum = fuzz_wrap_add(sum, model[(size_t)j]);
				if (!bit.prefix_sum(i, q) || q != sum) { ok = false; why = "prefix"; }
			}
			if (ok)
			{
				int a = (int)rng.below((unsigned long long)n);
				int b = (int)rng.below((unsigned long long)n);
				long long sum = 0;
				long long q = 0;

				if (a > b) std::swap(a, b);
				for (int j = a; j <= b; ++j) sum = fuzz_wrap_add(sum, model[(size_t)j]);
				if (!bit.range_sum(a, b, q) || q != sum) { ok = false; why = "range"; }
			}
		}
		check(ok, seed, group, "fenwick wrap differential: " + why);
	}

	//HLD chain: path/subtree wraps vs brute model.
	{
		Rng rng(seed_for(seed, 0x484C4431ULL));
		Ctree tree;
		tree_node *root = tree.new_root(fuzz_extreme(rng), "n");
		std::vector<tree_node *> nodes;
		std::vector<long long> model;
		int n = 4 + (int)rng.below(6);
		bool ok = true;
		std::string why;
		Ctree_hld hld;

		nodes.push_back(root);
		model.push_back(root->value);
		for (int i = 1; i < n; ++i)
		{
			long long v = fuzz_extreme(rng);
			tree_node *child = tree.new_child(nodes[(size_t)(i - 1)], v, "n");

			nodes.push_back(child);
			model.push_back(v);
		}
		hld.build(root);
		for (int s = 0; s < 24 && ok; ++s)
		{
			int op = (int)rng.below(4);
			int a = (int)rng.below((unsigned long long)n);
			int b = (int)rng.below((unsigned long long)n);
			long long delta = fuzz_extreme(rng);

			if (a > b) std::swap(a, b);
			if (op == 0)
			{
				hld.path_add(nodes[(size_t)a], nodes[(size_t)b], delta);
				for (int i = a; i <= b; ++i) model[(size_t)i] = fuzz_wrap_add(model[(size_t)i], delta);
			}
			else if (op == 1)
			{
				hld.point_add(nodes[(size_t)a], delta);
				model[(size_t)a] = fuzz_wrap_add(model[(size_t)a], delta);
			}
			else if (op == 2)
			{
				hld.subtree_add(nodes[(size_t)a], delta);
				for (int i = a; i < n; ++i) model[(size_t)i] = fuzz_wrap_add(model[(size_t)i], delta);
			}
			else
			{
				hld.point_set(nodes[(size_t)a], delta);
				model[(size_t)a] = delta;
			}
			for (int i = 0; i < n && ok; ++i)
			{
				long long got = 0;

				if (!hld.value_at(nodes[(size_t)i], got) || got != model[(size_t)i])
				{
					ok = false;
					why = "hld value";
				}
			}
			if (ok)
			{
				int x = (int)rng.below((unsigned long long)n);
				int y = (int)rng.below((unsigned long long)n);
				long long sum = 0;
				long long lo = LLONG_MAX;
				long long hi = LLONG_MIN;
				long long q = 0;

				if (x > y) std::swap(x, y);
				for (int i = x; i <= y; ++i)
				{
					sum = fuzz_wrap_add(sum, model[(size_t)i]);
					if (model[(size_t)i] < lo) lo = model[(size_t)i];
					if (model[(size_t)i] > hi) hi = model[(size_t)i];
				}
				if (!hld.path_sum(nodes[(size_t)x], nodes[(size_t)y], q) || q != sum)
				{
					ok = false;
					why = "hld path_sum";
				}
				else if (!hld.path_min(nodes[(size_t)x], nodes[(size_t)y], q) || q != lo)
				{
					ok = false;
					why = "hld path_min";
				}
				else if (!hld.path_max(nodes[(size_t)x], nodes[(size_t)y], q) || q != hi)
				{
					ok = false;
					why = "hld path_max";
				}
				if (ok)
				{
					int z = (int)rng.below((unsigned long long)n);
					long long s2 = 0;
					long long l2 = LLONG_MAX;
					long long h2 = LLONG_MIN;

					for (int i = z; i < n; ++i)
					{
						s2 = fuzz_wrap_add(s2, model[(size_t)i]);
						if (model[(size_t)i] < l2) l2 = model[(size_t)i];
						if (model[(size_t)i] > h2) h2 = model[(size_t)i];
					}
					if (!hld.subtree_sum(nodes[(size_t)z], q) || q != s2)
					{
						ok = false;
						why = "hld subtree_sum";
					}
					else if (!hld.subtree_min(nodes[(size_t)z], q) || q != l2)
					{
						ok = false;
						why = "hld subtree_min";
					}
					else if (!hld.subtree_max(nodes[(size_t)z], q) || q != h2)
					{
						ok = false;
						why = "hld subtree_max";
					}
				}
			}
		}
		check(ok, seed, group, "hld wrap differential: " + why);
	}

	//LCT chain: wrapping path/point updates, including batches before queries
	//so stale min/max aggregates must be refreshed.
	{
		Rng rng(seed_for(seed, 0x4C435431ULL));
		tree_node nodes[8];
		std::vector<long long> model;
		int n = 3 + (int)rng.below(6);
		bool ok = true;
		std::string why;
		Ctree_lct lct;

		for (int i = 0; i < n; ++i)
		{
			nodes[i].value = fuzz_extreme(rng);
			model.push_back(nodes[i].value);
		}
		for (int i = 0; i + 1 < n; ++i)
		{
			if (!lct.link(&nodes[i], &nodes[i + 1])) { ok = false; why = "link"; }
		}
		if (ok)
		{
			for (int batch = 0; batch < 6 && ok; ++batch)
			{
				for (int k = 0; k < 5; ++k)
				{
					int a = (int)rng.below((unsigned long long)n);
					int b = (int)rng.below((unsigned long long)n);
					long long delta = fuzz_extreme(rng);

					if (a > b) std::swap(a, b);
					if (k % 3 == 2)
					{
						lct.point_add(&nodes[a], delta);
						model[(size_t)a] = fuzz_wrap_add(model[(size_t)a], delta);
					}
					else
					{
						lct.path_add(&nodes[a], &nodes[b], delta);
						for (int i = a; i <= b; ++i)
						{
							model[(size_t)i] = fuzz_wrap_add(model[(size_t)i], delta);
						}
					}
				}
				for (int i = 0; i < n && ok; ++i)
				{
					long long got = 0;

					if (!lct.value_at(&nodes[i], got) || got != model[(size_t)i])
					{
						ok = false;
						why = "lct value";
					}
				}
				for (int a = 0; a < n && ok; ++a)
				{
					for (int b = a; b < n && ok; ++b)
					{
						long long sum = 0;
						long long lo = LLONG_MAX;
						long long hi = LLONG_MIN;
						long long q = 0;

						for (int i = a; i <= b; ++i)
						{
							sum = fuzz_wrap_add(sum, model[(size_t)i]);
							if (model[(size_t)i] < lo) lo = model[(size_t)i];
							if (model[(size_t)i] > hi) hi = model[(size_t)i];
						}
						if (!lct.path_sum(&nodes[a], &nodes[b], q) || q != sum)
						{
							ok = false;
							why = "lct path_sum";
						}
						else if (!lct.path_min(&nodes[a], &nodes[b], q) || q != lo)
						{
							ok = false;
							why = "lct path_min";
						}
						else if (!lct.path_max(&nodes[a], &nodes[b], q) || q != hi)
						{
							ok = false;
							why = "lct path_max";
						}
					}
				}
			}
		}
		check(ok, seed, group, "lct wrap differential: " + why);
	}

	//Legacy Ctree_algo DP and Ctree_generic agree on LLONG extremes.
	{
		Rng rng(seed_for(seed, 0x414C4731ULL));
		int n = 2 + (int)rng.below(7);
		tree_node nodes[9];
		long long out = 0;
		bool ok = true;
		std::string why;

		for (int i = 0; i < n; ++i) nodes[i].value = fuzz_extreme(rng);
		for (int i = 1; i < n; ++i)
		{
			int parent = (int)rng.below((unsigned long long)i);
			nodes[parent].add_sub_node(&nodes[i]);
		}
		{
			long long legacy = Ctree_algo::max_path_sum(&nodes[0]);
			long long generic = 0;
			bool g = Ctree_generic::max_path_sum(&nodes[0], generic);

			if (!g || legacy != generic)
			{
				ok = false;
				why = "max_path_sum";
			}
		}
		{
			long long legacy = Ctree_algo::tree_max_independent_set(&nodes[0]);
			long long generic = 0;
			bool g = Ctree_generic::tree_max_independent_set(&nodes[0], generic);

			if (!g || legacy != generic) { ok = false; why = "MWIS"; }
		}
		(void)out;
		check(ok, seed, group, "algo wrap differential: " + why);
	}
}

// ---------------------------------------------------------------------
// Group 12: Ctree core ownership/copy/traversal/removal differential.
// ---------------------------------------------------------------------

static void run_core(int seed, int steps)
{
	const std::string group = "core";
	Rng rng(seed_for(seed, 0x43545231ULL));
	Ctree tree;
	std::vector<tree_node *> nodes;
	std::vector<int> parents;
	int roots = 1 + (int)rng.below(3);
	int target = 6 + (int)rng.below((unsigned long long)std::max(1, steps / 20));
	bool ok = true;
	std::string why;

	for (int r = 0; r < roots && ok; ++r)
	{
		long long v = fuzz_extreme(rng);
		tree_node *root = tree.new_root(v, random_label(rng, 3));

		if (root == nullptr) { ok = false; why = "new_root"; break; }
		nodes.push_back(root);
		parents.push_back(-1);
	}
	while ((int)nodes.size() < target && ok)
	{
		int p = (int)rng.below((unsigned long long)nodes.size());
		long long v = fuzz_extreme(rng);
		tree_node *child = tree.new_child(nodes[(size_t)p], v, random_label(rng, 3));

		if (child == nullptr) { ok = false; why = "new_child"; break; }
		nodes.push_back(child);
		parents.push_back(p);
	}
	check(ok && tree.size() == nodes.size() && tree.root_count() == (size_t)roots,
		seed, group, "core build: " + why);
	//Expected height from parent chain depths.
	if (ok)
	{
		std::vector<int> depth(nodes.size(), 0);
		int expected_height = 0;

		for (size_t i = 0; i < nodes.size(); ++i)
		{
			int d = 0;
			int p = parents[i];

			while (p >= 0) { d++; p = parents[(size_t)p]; }
			depth[i] = d;
			if (d + 1 > expected_height) expected_height = d + 1;
		}
		check(tree.height() == expected_height, seed, group, "core height");
		{
			std::vector<tree_node *> pre = tree.preorder();
			std::vector<tree_node *> post = tree.postorder();
			std::vector<tree_node *> level = tree.level_order();
			std::set<const tree_node *> expect(nodes.begin(), nodes.end());
			std::set<const tree_node *> got;
			bool all_contains = true;

			for (size_t i = 0; i < pre.size(); ++i) got.insert(pre[i]);
			if (pre.size() != nodes.size() || got != expect) ok = false;
			got.clear();
			for (size_t i = 0; i < post.size(); ++i) got.insert(post[i]);
			if (post.size() != nodes.size() || got != expect) ok = false;
			got.clear();
			for (size_t i = 0; i < level.size(); ++i) got.insert(level[i]);
			if (level.size() != nodes.size() || got != expect) ok = false;
			for (size_t i = 0; i < nodes.size(); ++i)
			{
				if (!tree.contains(nodes[i])) all_contains = false;
			}
			check(pre.size() == nodes.size() && post.size() == nodes.size() &&
				level.size() == nodes.size() && all_contains, seed, group, "core traversals");
		}
	}
	//Copy/assign/self/mutation independence.
	if (ok)
	{
		Ctree copy(tree);
		Ctree assigned;
		std::vector<tree_node *> before = tree.preorder();
		std::vector<tree_node *> after = copy.preorder();
		bool same_values = (before.size() == after.size());
		std::set<const tree_node *> original(before.begin(), before.end());
		std::set<const tree_node *> cloned(after.begin(), after.end());

		for (size_t i = 0; i < before.size() && i < after.size(); ++i)
		{
			if (before[i]->value != after[i]->value || before[i] == after[i]) same_values = false;
		}
		assigned = tree;
		assigned = assigned;
		if (copy.size() != tree.size() || copy.height() != tree.height() ||
			!same_values || (!original.empty() && !cloned.empty() && original == cloned) ||
			assigned.size() != tree.size() || assigned.height() != tree.height())
		{
			ok = false;
			why = "copy/assign";
		}
		if (ok && !after.empty())
		{
			long long old = before[0]->value;

			after[0]->value = fuzz_wrap_add(old, 1);
			if (before[0]->value != old) { ok = false; why = "copy independence"; }
		}
		copy.clear();
		if (tree.size() != nodes.size()) { ok = false; why = "copy clear affected original"; }
		check(ok, seed, group, "core copy independence: " + why);
	}
	//Remove an owned non-root leaf, then an external root.
	if (ok && nodes.size() > (size_t)roots)
	{
		int leaf_idx = -1;

		for (int i = (int)nodes.size() - 1; i >= 0; --i)
		{
			bool has_child = false;

			for (size_t j = 0; j < nodes.size(); ++j)
			{
				if (parents[j] == i) { has_child = true; break; }
			}
			if (!has_child && parents[(size_t)i] >= 0) { leaf_idx = i; break; }
		}
		if (leaf_idx >= 0)
		{
			tree_node *leaf = nodes[(size_t)leaf_idx];
			size_t before_size = tree.size();

			tree.remove_node(leaf, true);
			check(tree.size() == before_size - 1 && !tree.contains(leaf),
				seed, group, "core remove_node");
			nodes.erase(nodes.begin() + leaf_idx);
		}
	}
	if (ok)
	{
		tree_node ext(7, "ext");

		tree.add_root(&ext);
		if (!tree.contains(&ext) || tree.root_count() != (size_t)roots + 1)
		{
			ok = false;
			why = "external add_root";
		}
		else
		{
			tree.remove_root(&ext, true);
			if (tree.contains(&ext) || tree.root_count() != (size_t)roots ||
				ext.parent != nullptr) { ok = false; why = "external remove_root"; }
		}
		check(ok, seed, group, "core external node: " + why);
	}
	tree.clear();
	check(tree.empty() && tree.size() == 0 && tree.root_count() == 0 && tree.height() == 0,
		seed, group, "core final clear");
}

static bool parse_nonnegative_int(const char *text, int &out)
{
	char *end = nullptr;
	long value;

	if (text == nullptr || *text == '\0') return false;
	errno = 0;
	value = std::strtol(text, &end, 10);
	if (errno != 0 || end == text || *end != '\0' || value < 0 || value > 1000000000L) return false;
	out = (int)value;
	return true;
}

static bool parse_positive_int(const char *text, int &out)
{
	char *end = nullptr;
	long long value;

	if (text == nullptr || text[0] == '\0') return false;
	errno = 0;
	value = std::strtoll(text, &end, 10);
	if (errno != 0 || end == text || *end != '\0') return false;
	if (value <= 0 || value > 1000000000LL) return false;
	out = (int)value;
	return true;
}

static void usage(const char *program)
{
	std::fprintf(stderr, "usage: %s [--seeds N] [--steps N] [--seed-base N] [--verbose]\n", program);
}

int main(int argc, char *argv[])
{
	int seeds = 8;
	int steps = 100;
	int seed_base = 0;
	bool verbose = false;

	for (int i = 1; i < argc; ++i)
	{
		std::string arg = argv[i];

		if (arg == "--seeds")
		{
			int value = 0;

			if (i + 1 >= argc || !parse_positive_int(argv[i + 1], value))
			{
				std::fprintf(stderr, "tree_fuzz: invalid or missing value for --seeds\n");
				usage(argv[0]);
				return 2;
			}
			seeds = value;
			++i;
		}
		else if (arg == "--steps")
		{
			int value = 0;

			if (i + 1 >= argc || !parse_positive_int(argv[i + 1], value))
			{
				std::fprintf(stderr, "tree_fuzz: invalid or missing value for --steps\n");
				usage(argv[0]);
				return 2;
			}
			steps = value;
			++i;
		}
		else if (arg == "--seed-base")
		{
			int value = 0;

			if (i + 1 >= argc || !parse_nonnegative_int(argv[i + 1], value))
			{
				std::fprintf(stderr, "tree_fuzz: invalid or missing value for --seed-base\n");
				usage(argv[0]);
				return 2;
			}
			seed_base = value;
			++i;
		}
		else if (arg == "--verbose")
		{
			verbose = true;
		}
		else
		{
			std::fprintf(stderr, "tree_fuzz: unknown argument: %s\n", arg.c_str());
			usage(argv[0]);
			return 2;
		}
	}

	for (int seed = seed_base; seed < seed_base + seeds; ++seed)
	{
		run_ordered(seed, steps);
		run_heaps(seed, steps);
		run_lca_rmq(seed, steps);
		run_hld(seed, steps);
		run_lct(seed, steps);
		run_centroid(seed, steps);
		run_iso(seed, steps);
		run_codec(seed, steps);
		run_db(seed, steps);
		run_map(seed, steps);
		run_overflow(seed, steps);
		run_core(seed, steps);
	}

	if (verbose)
	{
		for (size_t i = 0; i < sizeof(GROUP_ORDER) / sizeof(GROUP_ORDER[0]); ++i)
		{
			std::map<std::string, std::pair<int, int> >::const_iterator it = g_group_stats.find(GROUP_ORDER[i]);
			int pass = 0;
			int fail = 0;

			if (it != g_group_stats.end())
			{
				pass = it->second.first;
				fail = it->second.second;
			}
			std::printf("STATS group=%s pass=%d fail=%d\n", GROUP_ORDER[i], pass, fail);
		}
	}
	std::printf("TREE_FUZZ pass=%d fail=%d seeds=%d steps=%d\n", g_pass, g_fail, seeds, steps);
	return (g_fail == 0) ? 0 : 1;
}
