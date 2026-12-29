// ai/tree-class/validation/bench_main.cpp
// Reproducible performance + correctness benchmark for the generic tree
// library in src/tree.  Round 16 check: deep chain / star construction with
// Ctree::new_child(), Ctree copy and clear should scale near-linearly after
// the tree_node::add_sub_node() and Ctree::new_root()/copy fast paths.
//
// Usage: tree_bench [--n N] [--quick] [--verbose]
//   --n N      node count for the scenarios, 1..1000000 (default 50000)
//   --quick    set n=10000; a later --n overrides it (arguments are parsed
//              left to right, so the last of --quick / --n wins)
//   --verbose  print extra VERBOSE lines (high-precision sub-timings); the
//              BENCH lines and the final TREE_BENCH line are unchanged
//
// Output: one "BENCH <name> ok checks=<c> ms=<ms> [detail]" line per benchmark
// ("fail" instead of "ok" when one of its checks failed), one
// "FAIL <name>: <detail>" line per failed check, and a final line
// "TREE_BENCH pass=<passed> fail=<failed> n=<N> total_ms=<ms>".
// Exit code: 0 when fail==0, 1 otherwise, 2 on invalid arguments.
#include "tree/tree.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
	typedef std::chrono::steady_clock BenchClock;

	static bool g_verbose = false;
	static int g_pass = 0;
	static int g_fail = 0;

	static double ms_since(BenchClock::time_point start)
	{
		return std::chrono::duration<double, std::milli>(BenchClock::now() - start).count();
	}

	//One correctness assertion.  Timed loops aggregate their per-iteration
	//results into one check, so checks= counts assertions rather than queries.
	static void check(bool ok, const std::string &name, const std::string &detail)
	{
		if (ok)
		{
			++g_pass;
			return;
		}
		++g_fail;
		std::printf("FAIL %s: %s\n", name.c_str(), detail.c_str());
	}

	static void verbose_line(const std::string &text)
	{
		if (g_verbose) std::printf("VERBOSE %s\n", text.c_str());
	}

	static std::string ll_str(long long value)
	{
		char buf[32];

		std::snprintf(buf, sizeof(buf), "%lld", value);
		return std::string(buf);
	}

	//RAII reporter: captures the counters and start time on construction,
	//prints the BENCH line on destruction (after local fixtures are freed, so
	//ms= includes setup/verification/cleanup while detail isolates phases).
	class BenchReporter
	{
	public:
		std::string name;
		BenchClock::time_point start;
		int pass_start;
		int fail_start;
		std::string detail;
		std::vector<std::pair<std::string, double> > sub_ms;
		bool emitted;
	public:
		explicit BenchReporter(const std::string &bench_name)
			: name(bench_name), start(BenchClock::now()), pass_start(g_pass),
			  fail_start(g_fail), emitted(false)
		{
		}
		~BenchReporter()
		{
			this->finish();
		}
		void add_ms(const std::string &key, double ms)
		{
			char buf[64];

			std::snprintf(buf, sizeof(buf), "%.1f", ms);
			if (!this->detail.empty()) this->detail += " ";
			this->detail += key;
			this->detail += "=";
			this->detail += buf;
			this->sub_ms.push_back(std::make_pair(key, ms));
		}
		void add_kv(const std::string &key, long long value)
		{
			if (!this->detail.empty()) this->detail += " ";
			this->detail += key;
			this->detail += "=";
			this->detail += ll_str(value);
		}
		void finish()
		{
			int passed;
			int failed;
			int checks;
			double elapsed;

			if (this->emitted) return;
			this->emitted = true;
			passed = g_pass - this->pass_start;
			failed = g_fail - this->fail_start;
			checks = passed + failed;
			elapsed = ms_since(this->start);
			std::printf("BENCH %s %s checks=%d ms=%.1f%s%s\n",
				this->name.c_str(), failed == 0 ? "ok" : "fail", checks, elapsed,
				this->detail.empty() ? "" : " ", this->detail.c_str());
			if (g_verbose)
			{
				for (size_t i = 0; i < this->sub_ms.size(); ++i)
				{
					std::printf("VERBOSE %s %s=%.3f\n", this->name.c_str(),
						this->sub_ms[i].first.c_str(), this->sub_ms[i].second);
				}
				std::printf("VERBOSE %s checks_ok=%d checks_fail=%d ms=%.3f\n",
					this->name.c_str(), passed, failed, elapsed);
			}
		}
	};

	static long long digits10(long long value)
	{
		long long digits = 1;

		if (value < 0) value = -value;
		while (value >= 10)
		{
			value /= 10;
			++digits;
		}
		return digits;
	}

	//Sum of decimal digit counts of 0..last (inclusive); 0 has one digit.
	static long long sum_digits_0_to(long long last)
	{
		long long total = 0;
		long long first = 0;
		long long pow10 = 10;
		long long digits = 1;

		if (last < 0) return 0;
		while (first <= last)
		{
			long long upper = (pow10 - 1 < last) ? pow10 - 1 : last;

			total += (upper - first + 1) * digits;
			if (upper == last) break;
			first = pow10;
			pow10 *= 10;
			++digits;
		}
		return total;
	}

	//Expected Ctree_db "tree-db/1" text length for a chain of n nodes with
	//label "n" (hex "6e"), ids 1..n, parents 0,1,..,n-1 and values 0..n-1.
	static long long db_expected_text_len(long long n)
	{
		long long sum_0_to_n = sum_digits_0_to(n);
		long long sum_0_to_n_minus_1 = sum_digits_0_to(n - 1);
		long long sum_ids = sum_0_to_n - 1;//node ids start at 1; digit count of 0 is 1

		return 10 + (6 + digits10(n) + 1) + 15 * n + sum_ids + 2 * sum_0_to_n_minus_1;
	}

	//Expected Ctree_codec "tree-codec/1" text length for the same chain.
	static long long codec_expected_text_len(long long n)
	{
		return 13 + 8 + 15 * n + sum_digits_0_to(n - 1);
	}

	//Deterministic 64-bit LCG (SplitMix-style constants; full-period stream).
	class Lcg
	{
	public:
		unsigned long long state;
	public:
		explicit Lcg(unsigned long long seed) : state(seed) {}
		unsigned long long next()
		{
			this->state = this->state * 6364136223846793005ULL + 1442695040888963407ULL;
			return this->state;
		}
		long long below(long long limit)
		{
			if (limit <= 1) return 0;
			return (long long)((this->next() >> 11) % (unsigned long long)limit);
		}
	};

	//Deterministic random values with duplicates allowed (meldable heaps).
	static void make_random_values(long long count, std::vector<long long> &out)
	{
		Lcg rng(0x5EED1234ABCD9876ULL ^ ((unsigned long long)count * 0x9E3779B97F4A7C15ULL));

		out.resize((size_t)count);
		for (long long i = 0; i < count; ++i)
		{
			out[(size_t)i] = (long long)(rng.next() % 1000000ULL);
		}
	}

	//Deterministic Fisher-Yates permutation of 0..count-1 (unique keys).
	static void make_permutation(long long count, std::vector<long long> &out)
	{
		Lcg rng(0xA5A5A5A5DEADBEEFULL ^ ((unsigned long long)count * 0x9E3779B97F4A7C15ULL));

		out.resize((size_t)count);
		for (long long i = 0; i < count; ++i) out[(size_t)i] = i;
		for (long long i = count - 1; i > 0; --i)
		{
			long long j = rng.below(i + 1);

			std::swap(out[(size_t)i], out[(size_t)j]);
		}
	}

	//Build a chain of count nodes (value i, label "n") with new_root/new_child.
	static bool build_chain(Ctree &tree, std::vector<tree_node *> &nodes, long long count)
	{
		tree_node *root;
		tree_node *cur;

		nodes.clear();
		nodes.reserve((size_t)count);
		if (count <= 0) return true;
		root = tree.new_root(0, "n");
		if (root == nullptr) return false;
		nodes.push_back(root);
		cur = root;
		for (long long i = 1; i < count; ++i)
		{
			tree_node *child = tree.new_child(cur, i, "n");

			if (child == nullptr) return false;
			nodes.push_back(child);
			cur = child;
		}
		return true;
	}

	//Walk child(0) links; verify count, values start_value+i, label "n",
	//parent links and exact child arity (one child except the last leaf).
	static bool chain_matches(const tree_node *root, long long count, long long start_value)
	{
		const tree_node *cur = root;
		const tree_node *prev = nullptr;

		if (count <= 0) return root == nullptr;
		for (long long i = 0; i < count; ++i)
		{
			if (cur == nullptr) return false;
			if (cur->value != start_value + i) return false;
			if (cur->label != "n") return false;
			if (cur->parent != prev) return false;
			if (i + 1 < count)
			{
				if (cur->sub_node_count() != 1) return false;
				prev = cur;
				cur = cur->child(0);
			}
			else if (cur->sub_node_count() != 0)
			{
				return false;
			}
		}
		return true;
	}

	static tree_node *chain_last(tree_node *root)
	{
		if (root == nullptr) return nullptr;
		while (root->sub_node_count() > 0) root = root->child(0);
		return root;
	}

	//--------------------------------------------------------------------
	// 1. ctree_chain_build: n-node deep chain via new_child, copy, clear
	//--------------------------------------------------------------------
	static void bench_ctree_chain_build(long long n)
	{
		BenchReporter rep("ctree_chain_build");
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool built;
		double build_ms;
		size_t sz;
		int h;
		double size_height_ms;

		t0 = BenchClock::now();
		built = build_chain(tree, nodes, n);
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(built && nodes.size() == (size_t)n, rep.name,
			"new_child chain build failed; nodes=" + ll_str((long long)nodes.size()));
		check(tree.root_count() == 1 && tree.root(0) == (nodes.empty() ? nullptr : nodes[0]),
			rep.name, "root/root_count mismatch");
		check(chain_matches(nodes.empty() ? nullptr : nodes[0], n, 0), rep.name,
			"chain values/parents/labels mismatch");

		t0 = BenchClock::now();
		sz = tree.size();
		h = tree.height();
		size_height_ms = ms_since(t0);
		rep.add_ms("size_height_ms", size_height_ms);
		check(sz == (size_t)n && h == (int)n, rep.name,
			"size/height expected=" + ll_str(n) + " got size=" + ll_str((long long)sz) +
			" height=" + ll_str((long long)h));

		t0 = BenchClock::now();
		Ctree copy(tree);
		double copy_ms = ms_since(t0);
		rep.add_ms("copy_ms", copy_ms);
		check(copy.root_count() == 1 && copy.root(0) != nullptr &&
			copy.root(0) != (nodes.empty() ? nullptr : nodes[0]), rep.name,
			"copy root independence mismatch");
		check(copy.size() == (size_t)n, rep.name,
			"copy size expected=" + ll_str(n) + " got=" +
			ll_str((long long)copy.size()));
		check(chain_matches(copy.root(0), n, 0), rep.name,
			"copy chain values/parents/labels mismatch");

		t0 = BenchClock::now();
		tree.clear();
		double clear_ms = ms_since(t0);
		rep.add_ms("clear_ms", clear_ms);
		check(tree.empty() && tree.root_count() == 0 && tree.size() == 0, rep.name,
			"clear left nodes behind");
		check(!copy.empty() && copy.root_count() == 1 && copy.size() == (size_t)n,
			rep.name, "original clear affected the copy");
	}

	//--------------------------------------------------------------------
	// 2. ctree_star_build: one root + n leaves via new_child, copy, clear
	//--------------------------------------------------------------------
	static void bench_ctree_star_build(long long n)
	{
		BenchReporter rep("ctree_star_build");
		Ctree tree;
		tree_node *root = nullptr;
		bool built = true;
		BenchClock::time_point t0;
		double build_ms;
		bool kids_ok;
		std::vector<tree_node *> kids;
		size_t sz;
		int h;
		double size_height_ms;
		tree_node *copy_root;
		bool copy_kids_ok;
		std::vector<tree_node *> copy_kids;
		double clear_ms;

		t0 = BenchClock::now();
		root = tree.new_root(0, "n");
		if (root == nullptr) built = false;
		for (long long i = 1; i <= n && built; ++i)
		{
			if (tree.new_child(root, i, "n") == nullptr) built = false;
		}
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(built, rep.name, "new_root/new_child star build failed");
		check(tree.size() == (size_t)(n + 1), rep.name,
			"size expected=" + ll_str(n + 1) + " got=" + ll_str((long long)tree.size()));
		check(tree.root_count() == 1 && tree.root(0) == root && root != nullptr, rep.name,
			"root/root_count mismatch");
		check(root != nullptr && root->sub_node_count() == (size_t)n, rep.name,
			"root sub_node_count expected=" + ll_str(n) + " got=" +
			ll_str(root == nullptr ? -1 : (long long)root->sub_node_count()));

		t0 = BenchClock::now();
		sz = tree.size();
		h = tree.height();
		size_height_ms = ms_since(t0);
		rep.add_ms("size_height_ms", size_height_ms);
		check(sz == (size_t)(n + 1) && h == 2, rep.name,
			"size/height expected size=" + ll_str(n + 1) + " height=2 got size=" +
			ll_str((long long)sz) + " height=" + ll_str((long long)h));

		kids_ok = true;
		if (root != nullptr) kids = root->children();
		if (kids.size() != (size_t)n) kids_ok = false;
		for (size_t i = 0; i < kids.size(); ++i)
		{
			if (kids[i] == nullptr || kids[i]->value != (long long)i + 1 ||
				kids[i]->label != "n" || kids[i]->parent != root)
			{
				kids_ok = false;
			}
		}
		check(kids_ok, rep.name, "star leaf values/labels/parents mismatch");

		t0 = BenchClock::now();
		Ctree copy(tree);
		double copy_ms = ms_since(t0);
		rep.add_ms("copy_ms", copy_ms);
		copy_root = copy.root(0);
		check(copy.root_count() == 1 && copy_root != nullptr && copy_root != root, rep.name,
			"copy root independence mismatch");
		check(copy.size() == (size_t)(n + 1), rep.name,
			"copy size expected=" + ll_str(n + 1) + " got=" +
			ll_str((long long)copy.size()));
		copy_kids_ok = (copy_root != nullptr && copy_root->sub_node_count() == (size_t)n);
		if (copy_root != nullptr) copy_kids = copy_root->children();
		if (copy_kids.size() != (size_t)n) copy_kids_ok = false;
		for (size_t i = 0; i < copy_kids.size(); ++i)
		{
			if (copy_kids[i] == nullptr || copy_kids[i]->value != (long long)i + 1 ||
				copy_kids[i]->label != "n" || copy_kids[i]->parent != copy_root)
			{
				copy_kids_ok = false;
			}
		}
		check(copy_kids_ok, rep.name, "copied star leaf values/labels/parents mismatch");

		t0 = BenchClock::now();
		tree.clear();
		clear_ms = ms_since(t0);
		rep.add_ms("clear_ms", clear_ms);
		check(tree.empty() && tree.root_count() == 0 && tree.size() == 0, rep.name,
			"clear left nodes behind");
		check(!copy.empty() && copy.root_count() == 1, rep.name,
			"original clear affected the copy");
	}

	//--------------------------------------------------------------------
	// 3. lca: binary-lifting LCA over an n-node chain
	//--------------------------------------------------------------------
	static void bench_lca(long long n)
	{
		BenchReporter rep("lca");
		const long long q = (n < 20000) ? n : 20000;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		Ctree_lca index;
		bool build_ok;
		double build_ms;
		tree_node *root;
		tree_node *last;
		Lcg rng(0x51A7C0DE12345678ULL);
		long long bad_lca = 0;
		long long bad_dist = 0;
		double query_ms;
		long long sample;
		bool depth_ok = true;

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, n);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)n, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)n) return;
		root = nodes[0];
		last = nodes[(size_t)(n - 1)];

		t0 = BenchClock::now();
		build_ok = index.build(root);
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(build_ok, rep.name, "Ctree_lca::build failed");
		check(index.size() == (size_t)n && index.root() == root, rep.name,
			"index size/root mismatch");
		check(index.max_depth() == (int)(n - 1), rep.name,
			"max_depth expected=" + ll_str(n - 1) + " got=" +
			ll_str((long long)index.max_depth()));
		check(index.depth(root) == 0 && index.depth(last) == (int)(n - 1), rep.name,
			"endpoint depth mismatch");
		check(index.contains(root) && index.contains(last) && !index.contains(nullptr),
			rep.name, "contains mismatch");
		check(index.lca(root, last) == root && index.lca(last, root) == root, rep.name,
			"lca(root,last) expected root");
		check(index.distance(root, last) == (int)(n - 1), rep.name,
			"distance(root,last) expected=" + ll_str(n - 1) + " got=" +
			ll_str((long long)index.distance(root, last)));

		t0 = BenchClock::now();
		for (long long i = 0; i < q; ++i)
		{
			long long ia;
			long long ib;
			tree_node *a;
			tree_node *b;
			tree_node *l;
			int d;
			long long shallow;
			long long expected_dist;

			if ((i & 1) == 0)
			{
				ia = 0;
				ib = n - 1;
			}
			else
			{
				ia = rng.below(n);
				ib = rng.below(n);
			}
			a = nodes[(size_t)ia];
			b = nodes[(size_t)ib];
			l = index.lca(a, b);
			d = index.distance(a, b);
			shallow = (ia < ib) ? ia : ib;
			expected_dist = (ia < ib) ? (ib - ia) : (ia - ib);
			if (l != nodes[(size_t)shallow]) ++bad_lca;
			if ((long long)d != expected_dist) ++bad_dist;
		}
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);
		rep.add_kv("q", q);
		check(bad_lca == 0, rep.name, "lca mismatches=" + ll_str(bad_lca));
		check(bad_dist == 0, rep.name, "distance mismatches=" + ll_str(bad_dist));

		//Cross-check the depth API and the chain formula on a small sample.
		sample = (q < 64) ? q : 64;
		{
			Lcg rng2(0x7E57D3A7C0FFEE11ULL);

			for (long long i = 0; i < sample; ++i)
			{
				long long ia = rng2.below(n);
				long long ib = rng2.below(n);
				tree_node *a = nodes[(size_t)ia];
				tree_node *b = nodes[(size_t)ib];
				tree_node *l = index.lca(a, b);
				int da = index.depth(a);
				int db = index.depth(b);
				int dl = index.depth(l);
				int d = index.distance(a, b);
				long long shallow = (ia < ib) ? ia : ib;
				long long expected_dist = (ia < ib) ? (ib - ia) : (ia - ib);
				long long depth_diff = (da > db) ? (long long)(da - db) : (long long)(db - da);

				if (da != (int)ia || db != (int)ib) depth_ok = false;
				if (dl != (int)shallow) depth_ok = false;
				if ((long long)d != expected_dist) depth_ok = false;
				if (depth_diff != expected_dist) depth_ok = false;
			}
		}
		check(depth_ok, rep.name, "depth-based chain formula mismatch on sample");
	}

	//--------------------------------------------------------------------
	// 4. rmq: Euler tour + sparse-table LCA over an n-node chain
	//--------------------------------------------------------------------
	static void bench_rmq(long long n)
	{
		BenchReporter rep("rmq");
		const long long q = (n < 20000) ? n : 20000;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		Ctree_rmq index;
		bool build_ok;
		double build_ms;
		tree_node *root;
		tree_node *last;
		Lcg rng(0x2B7E151628AED2A6ULL);
		long long bad_lca = 0;
		long long bad_dist = 0;
		double query_ms;
		long long sample;
		bool depth_ok = true;
		std::vector<tree_node *> euler_nodes;
		bool euler_ok;
		bool euler_shape_ok;

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, n);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)n, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)n) return;
		root = nodes[0];
		last = nodes[(size_t)(n - 1)];

		t0 = BenchClock::now();
		build_ok = index.build(root);
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(build_ok, rep.name, "Ctree_rmq::build failed");
		check(index.size() == (size_t)n && index.root() == root, rep.name,
			"index size/root mismatch");
		check(index.euler_size() == (size_t)(2 * n - 1), rep.name,
			"euler_size expected=" + ll_str(2 * n - 1) + " got=" +
			ll_str((long long)index.euler_size()));
		check(index.max_depth() == (int)(n - 1), rep.name,
			"max_depth expected=" + ll_str(n - 1) + " got=" +
			ll_str((long long)index.max_depth()));
		check(index.depth(root) == 0 && index.depth(last) == (int)(n - 1), rep.name,
			"endpoint depth mismatch");
		check(index.lca(root, last) == root && index.lca(last, root) == root, rep.name,
			"lca(root,last) expected root");
		check(index.distance(root, last) == (int)(n - 1), rep.name,
			"distance(root,last) expected=" + ll_str(n - 1) + " got=" +
			ll_str((long long)index.distance(root, last)));

		t0 = BenchClock::now();
		for (long long i = 0; i < q; ++i)
		{
			long long ia;
			long long ib;
			tree_node *a;
			tree_node *b;
			tree_node *l;
			int d;
			long long shallow;
			long long expected_dist;

			if ((i & 1) == 0)
			{
				ia = 0;
				ib = n - 1;
			}
			else
			{
				ia = rng.below(n);
				ib = rng.below(n);
			}
			a = nodes[(size_t)ia];
			b = nodes[(size_t)ib];
			l = index.lca(a, b);
			d = index.distance(a, b);
			shallow = (ia < ib) ? ia : ib;
			expected_dist = (ia < ib) ? (ib - ia) : (ia - ib);
			if (l != nodes[(size_t)shallow]) ++bad_lca;
			if ((long long)d != expected_dist) ++bad_dist;
		}
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);
		rep.add_kv("q", q);
		check(bad_lca == 0, rep.name, "lca mismatches=" + ll_str(bad_lca));
		check(bad_dist == 0, rep.name, "distance mismatches=" + ll_str(bad_dist));

		sample = (q < 64) ? q : 64;
		{
			Lcg rng2(0x0DDC0FFEE1234567ULL);

			for (long long i = 0; i < sample; ++i)
			{
				long long ia = rng2.below(n);
				long long ib = rng2.below(n);
				tree_node *a = nodes[(size_t)ia];
				tree_node *b = nodes[(size_t)ib];
				tree_node *l = index.lca(a, b);
				int da = index.depth(a);
				int db = index.depth(b);
				int dl = index.depth(l);
				int d = index.distance(a, b);
				long long shallow = (ia < ib) ? ia : ib;
				long long expected_dist = (ia < ib) ? (ib - ia) : (ia - ib);
				long long depth_diff = (da > db) ? (long long)(da - db) : (long long)(db - da);

				if (da != (int)ia || db != (int)ib) depth_ok = false;
				if (dl != (int)shallow) depth_ok = false;
				if ((long long)d != expected_dist) depth_ok = false;
				if (depth_diff != expected_dist) depth_ok = false;
			}
		}
		check(depth_ok, rep.name, "depth-based chain formula mismatch on sample");

		//Euler tour shape for a chain: 0,1,..,n-1,n-2,..,0 (length 2n-1).
		euler_ok = index.euler(euler_nodes);
		euler_shape_ok = euler_ok && euler_nodes.size() == (size_t)(2 * n - 1) &&
			euler_nodes[0] == root && euler_nodes[(size_t)(n - 1)] == last &&
			euler_nodes[(size_t)(2 * n - 2)] == root;
		check(euler_shape_ok, rep.name, "Euler sequence shape mismatch");
	}

	//--------------------------------------------------------------------
	// 5. hld: chain path aggregates / updates + a small branching tree check
	//--------------------------------------------------------------------
	static void hld_branch_checks(BenchReporter &rep, long long n)
	{
		const long long b = (n < 255) ? n : 255;
		Ctree bt;
		std::vector<tree_node *> bn;
		std::vector<long long> exp;
		std::vector<long long> par;
		std::vector<int> dep;
		tree_node *broot;
		Ctree_hld bh;
		bool branch_ok = true;
		Lcg rng(0x0BADC0DE5EED1234ULL);

		broot = bt.new_root(0, "b");
		if (broot == nullptr)
		{
			check(false, rep.name, "branching tree root build failed");
			return;
		}
		bn.push_back(broot);
		exp.push_back(0);
		par.push_back(-1);
		dep.push_back(0);
		for (long long i = 1; i < b; ++i)
		{
			long long p = (i - 1) / 2;
			tree_node *node = bt.new_child(bn[(size_t)p], i, "b");

			if (node == nullptr)
			{
				check(false, rep.name, "branching tree child build failed");
				return;
			}
			bn.push_back(node);
			exp.push_back(i);
			par.push_back(p);
			dep.push_back(dep[(size_t)p] + 1);
		}
		if (!bh.build(broot) || bh.size() != (size_t)b)
		{
			check(false, rep.name, "branching HLD build failed");
			return;
		}
		for (long long step = 0; step < 100; ++step)
		{
			long long u = rng.below(b);
			long long v = rng.below(b);
			long long x = u;
			long long y = v;
			long long lca_idx;
			long long expected_sum = 0;
			long long expected_min;
			long long expected_max;
			long long got = 0;
			long long delta;
			std::vector<long long> path;

			while (dep[(size_t)x] > dep[(size_t)y]) x = par[(size_t)x];
			while (dep[(size_t)y] > dep[(size_t)x]) y = par[(size_t)y];
			while (x != y)
			{
				x = par[(size_t)x];
				y = par[(size_t)y];
			}
			lca_idx = x;
			for (long long z = u; ; z = par[(size_t)z])
			{
				path.push_back(z);
				if (z == lca_idx) break;
			}
			for (long long z = v; z != lca_idx; z = par[(size_t)z]) path.push_back(z);
			expected_min = exp[(size_t)path[0]];
			expected_max = expected_min;
			for (size_t i = 0; i < path.size(); ++i)
			{
				long long val = exp[(size_t)path[i]];

				expected_sum += val;
				if (val < expected_min) expected_min = val;
				if (val > expected_max) expected_max = val;
			}
			if (!bh.path_sum(bn[(size_t)u], bn[(size_t)v], got) || got != expected_sum)
			{
				branch_ok = false;
			}
			if (!bh.path_min(bn[(size_t)u], bn[(size_t)v], got) || got != expected_min)
			{
				branch_ok = false;
			}
			if (!bh.path_max(bn[(size_t)u], bn[(size_t)v], got) || got != expected_max)
			{
				branch_ok = false;
			}
			if (bh.lca(bn[(size_t)u], bn[(size_t)v]) != bn[(size_t)lca_idx])
			{
				branch_ok = false;
			}
			delta = (step % 7) + 1;
			if (!bh.path_add(bn[(size_t)u], bn[(size_t)v], delta)) branch_ok = false;
			for (size_t i = 0; i < path.size(); ++i) exp[(size_t)path[i]] += delta;
			if (!bh.value_at(bn[(size_t)u], got) || got != exp[(size_t)u]) branch_ok = false;
		}
		check(branch_ok, rep.name, "branching-tree path checks mismatch");
		rep.add_kv("branch", b);
	}

	static void bench_hld(long long n)
	{
		BenchReporter rep("hld");
		const long long q = (n < 20000) ? n : 20000;
		const long long full_sum = n * (n - 1) / 2;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		tree_node *root;
		tree_node *last;
		Ctree_hld hld;
		bool build_ok;
		double build_ms;
		long long bad_sum = 0;
		long long bad_min = 0;
		long long bad_max = 0;
		double query_ms;
		long long qv;
		std::vector<long long> expected;
		std::vector<std::pair<long long, long long> > ops;
		const long long c = (n < 1000) ? n : 1000;
		long long total;
		bool point_ok = true;
		double point_set_ms;
		bool path_add_ok = true;
		long long add_total = 0;
		double path_add_ms;
		long long got_min = 0;
		long long got_max = 0;
		long long exp_min;
		long long exp_max;
		long long got_val = 0;
		long long t;
		long long part_sum = 0;
		long long part_min;
		long long part_max;
		long long got_part_sum = 0;
		long long got_part_min = 0;
		long long got_part_max = 0;

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, n);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)n, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)n) return;
		root = nodes[0];
		last = nodes[(size_t)(n - 1)];

		t0 = BenchClock::now();
		build_ok = hld.build(root);
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(build_ok, rep.name, "Ctree_hld::build failed");
		check(hld.size() == (size_t)n && hld.root() == root, rep.name,
			"index size/root mismatch");
		check(hld.max_depth() == (int)(n - 1), rep.name,
			"max_depth expected=" + ll_str(n - 1) + " got=" +
			ll_str((long long)hld.max_depth()));
		check(hld.depth(root) == 0 && hld.depth(last) == (int)(n - 1), rep.name,
			"endpoint depth mismatch");
		check(hld.lca(root, last) == root && hld.distance(root, last) == (int)(n - 1),
			rep.name, "lca/distance mismatch");
		check(hld.subtree_size(root) == (size_t)n, rep.name,
			"subtree_size(root) mismatch");

		//Phase 1: q path_sum + q path_min + q path_max calls on root..last.
		t0 = BenchClock::now();
		for (long long i = 0; i < q; ++i)
		{
			qv = 0;
			if (!hld.path_sum(root, last, qv) || qv != full_sum) ++bad_sum;
		}
		for (long long i = 0; i < q; ++i)
		{
			qv = 0;
			if (!hld.path_min(root, last, qv) || qv != 0) ++bad_min;
		}
		for (long long i = 0; i < q; ++i)
		{
			qv = 0;
			if (!hld.path_max(root, last, qv) || qv != n - 1) ++bad_max;
		}
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);
		rep.add_kv("q", q);
		check(bad_sum == 0, rep.name,
			"path_sum mismatches=" + ll_str(bad_sum) + " expected=" + ll_str(full_sum));
		check(bad_min == 0, rep.name,
			"path_min mismatches=" + ll_str(bad_min) + " expected=0");
		check(bad_max == 0, rep.name,
			"path_max mismatches=" + ll_str(bad_max) + " expected=" + ll_str(n - 1));

		//Phase 2: point_set(last, 1000000) plus c deterministic point sets.
		expected.resize((size_t)n);
		for (long long i = 0; i < n; ++i) expected[(size_t)i] = i;
		total = full_sum;
		ops.push_back(std::make_pair(n - 1, 1000000LL));
		for (long long j = 0; j < c; ++j)
		{
			ops.push_back(std::make_pair((j * 37 + 11) % n, 1000000LL + j));
		}
		t0 = BenchClock::now();
		for (size_t i = 0; i < ops.size(); ++i)
		{
			if (!hld.point_set(nodes[(size_t)ops[i].first], ops[i].second)) point_ok = false;
		}
		point_set_ms = ms_since(t0);
		rep.add_ms("point_set_ms", point_set_ms);
		for (size_t i = 0; i < ops.size(); ++i)
		{
			long long idx = ops[i].first;
			long long oldv = expected[(size_t)idx];
			long long newv = ops[i].second;

			expected[(size_t)idx] = newv;
			total += newv - oldv;
		}
		for (size_t i = 0; i < ops.size(); ++i)
		{
			long long idx = ops[i].first;
			long long got = 0;

			if (!hld.value_at(nodes[(size_t)idx], got) || got != expected[(size_t)idx])
			{
				point_ok = false;
			}
		}
		check(point_ok, rep.name, "point_set/value_at mismatch");
		qv = 0;
		check(hld.path_sum(root, last, qv) && qv == total, rep.name,
			"path_sum after point_set expected=" + ll_str(total) + " got=" + ll_str(qv));

		//Phase 3: c full-chain path_add calls (lazy add on the segment tree).
		t0 = BenchClock::now();
		for (long long j = 0; j < c; ++j)
		{
			long long delta = (j % 5) + 1;

			if (!hld.path_add(root, last, delta)) path_add_ok = false;
			add_total += delta;
			total += delta * n;
		}
		path_add_ms = ms_since(t0);
		rep.add_ms("path_add_ms", path_add_ms);
		check(path_add_ok, rep.name, "path_add returned false");
		qv = 0;
		check(hld.path_sum(root, last, qv) && qv == total, rep.name,
			"path_sum after path_add expected=" + ll_str(total) + " got=" + ll_str(qv));

		exp_min = expected[0] + add_total;
		exp_max = exp_min;
		for (long long i = 1; i < n; ++i)
		{
			long long v = expected[(size_t)i] + add_total;

			if (v < exp_min) exp_min = v;
			if (v > exp_max) exp_max = v;
		}
		check(hld.path_min(root, last, got_min) && got_min == exp_min &&
			hld.path_max(root, last, got_max) && got_max == exp_max, rep.name,
			"path_min/max mismatch; expected min=" + ll_str(exp_min) + " max=" +
			ll_str(exp_max) + " got min=" + ll_str(got_min) + " max=" + ll_str(got_max));
		check(hld.value_at(last, got_val) && got_val == expected[(size_t)(n - 1)] + add_total,
			rep.name, "value_at(last) mismatch after updates");
		check(hld.value_at(nodes[0], got_val) && got_val == expected[0] + add_total,
			rep.name, "value_at(root) mismatch after updates");

		//Sub-path root..nodes[n/2] (contiguous positions 0..t on a chain).
		t = n / 2;
		part_min = expected[0] + add_total;
		part_max = part_min;
		for (long long i = 0; i <= t; ++i)
		{
			long long v = expected[(size_t)i] + add_total;

			part_sum += v;
			if (v < part_min) part_min = v;
			if (v > part_max) part_max = v;
		}
		check(hld.path_sum(root, nodes[(size_t)t], got_part_sum) &&
			got_part_sum == part_sum, rep.name,
			"partial path_sum expected=" + ll_str(part_sum) + " got=" +
			ll_str(got_part_sum));
		check(hld.path_min(root, nodes[(size_t)t], got_part_min) &&
			got_part_min == part_min, rep.name,
			"partial path_min expected=" + ll_str(part_min) + " got=" +
			ll_str(got_part_min));
		check(hld.path_max(root, nodes[(size_t)t], got_part_max) &&
			got_part_max == part_max, rep.name,
			"partial path_max expected=" + ll_str(part_max) + " got=" +
			ll_str(got_part_max));

		//Extra correctness: a small complete binary tree exercises multiple
		//heavy chains and partial-segment lazy propagation (the chain above is
		//one heavy chain).  Its cost is negligible and included in ms=.
		hld_branch_checks(rep, n);
	}

	//--------------------------------------------------------------------
	// 6. tree_db: persistent tree store on an n-node chain, text roundtrip
	//--------------------------------------------------------------------
	static void bench_tree_db(long long n)
	{
		BenchReporter rep("tree_db");
		Ctree_db db;
		BenchClock::time_point t0;
		long long root_id;
		long long last_id;
		bool build_ok;
		double build_ms;
		Ctree_db_node rec;
		std::vector<long long> children;
		std::vector<long long> roots;
		std::vector<long long> path;
		std::vector<long long> subtree;
		bool get_ok;
		bool children_ok;
		bool roots_ok;
		bool path_ok;
		bool subtree_ok;
		double query_ms;
		std::string verr;
		bool validate_ok;
		double validate_ms;
		std::string text;
		bool ser_ok;
		double serialize_ms;
		long long expected_len;
		long long lines;
		Ctree_db loaded;
		std::string derr;
		bool des_ok;
		double deserialize_ms;
		Ctree_db_node rec2;
		std::vector<long long> path2;
		std::vector<long long> roots2;
		std::string text2;
		bool ser2_ok;
		double reserialize_ms;

		t0 = BenchClock::now();
		root_id = db.add_root(0, "n");
		last_id = root_id;
		build_ok = (root_id > 0);
		for (long long i = 1; i < n && build_ok; ++i)
		{
			long long id = db.add_child(last_id, i, "n");

			if (id <= 0) build_ok = false;
			else last_id = id;
		}
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(build_ok, rep.name, "add_root/add_child failed");
		check(db.size() == (size_t)n && db.root_count() == 1 && db.next_id() == n + 1,
			rep.name, "store shape mismatch");
		check(db.contains(root_id) && db.contains(last_id), rep.name,
			"contains endpoints failed");

		t0 = BenchClock::now();
		get_ok = db.get_node(last_id, rec) && rec.id == last_id &&
			rec.parent == last_id - 1 && rec.value == n - 1 && rec.label == "n";
		children_ok = db.children(root_id, children) &&
			(n == 1 ? children.empty() : (children.size() == 1 && children[0] == root_id + 1));
		roots_ok = db.roots(roots) && roots.size() == 1 && roots[0] == root_id;
		path_ok = db.path(last_id, path) && path.size() == (size_t)n &&
			path.front() == root_id && path.back() == last_id;
		subtree_ok = db.subtree(root_id, subtree) && subtree.size() == (size_t)n &&
			subtree.front() == root_id && subtree.back() == last_id;
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);

		t0 = BenchClock::now();
		validate_ok = db.validate(&verr);
		validate_ms = ms_since(t0);
		rep.add_ms("validate_ms", validate_ms);
		check(get_ok, rep.name, "get_node(last) mismatch");
		check(children_ok, rep.name, "children(root) mismatch");
		check(roots_ok, rep.name, "roots() mismatch");
		check(path_ok, rep.name, "path(last) mismatch");
		check(subtree_ok, rep.name, "subtree(root) mismatch");
		check(validate_ok, rep.name, "validate failed: " + verr);
		check(db.child_count(root_id) == (size_t)(n == 1 ? 0 : 1), rep.name,
			"child_count(root) mismatch");

		t0 = BenchClock::now();
		ser_ok = db.serialize(text);
		serialize_ms = ms_since(t0);
		rep.add_ms("serialize_ms", serialize_ms);
		expected_len = db_expected_text_len(n);
		lines = 0;
		for (size_t i = 0; i < text.size(); ++i)
		{
			if (text[i] == '\n') ++lines;
		}
		check(ser_ok, rep.name, "serialize failed");
		check((long long)text.size() == expected_len, rep.name,
			"text length expected=" + ll_str(expected_len) + " got=" +
			ll_str((long long)text.size()));
		check(text.compare(0, 10, "tree-db/1\n") == 0, rep.name,
			"serialized header mismatch");
		check(lines == n + 2, rep.name,
			"serialized line count expected=" + ll_str(n + 2) + " got=" + ll_str(lines));
		rep.add_kv("text_len", (long long)text.size());

		//Release the source store before decoding to keep the peak bounded.
		db.clear();
		check(db.empty(), rep.name, "db clear failed");
		t0 = BenchClock::now();
		des_ok = loaded.deserialize(text, &derr);
		deserialize_ms = ms_since(t0);
		rep.add_ms("deserialize_ms", deserialize_ms);
		check(des_ok, rep.name, "deserialize failed: " + derr);
		check(loaded.size() == (size_t)n && loaded.root_count() == 1 &&
			loaded.next_id() == n + 1, rep.name, "deserialized store shape mismatch");
		rec2 = Ctree_db_node();
		check(loaded.get_node(last_id, rec2) && rec2.parent == last_id - 1 &&
			rec2.value == n - 1 && rec2.label == "n", rep.name,
			"deserialized last node mismatch");
		check(loaded.path(last_id, path2) && path2.size() == (size_t)n &&
			path2.front() == root_id && path2.back() == last_id, rep.name,
			"deserialized path(last) mismatch");
		check(loaded.roots(roots2) && roots2.size() == 1 && roots2[0] == root_id,
			rep.name, "deserialized roots() mismatch");

		//Re-serialize the decoded store and require byte-identical text.
		t0 = BenchClock::now();
		ser2_ok = loaded.serialize(text2);
		reserialize_ms = ms_since(t0);
		rep.add_ms("reserialize_ms", reserialize_ms);
		check(ser2_ok && text2 == text, rep.name,
			"roundtrip text mismatch; original len=" + ll_str((long long)text.size()) +
			" reserialized len=" + ll_str((long long)text2.size()));
	}

	//--------------------------------------------------------------------
	// 7. codec: Ctree encode / decode on an n-node chain
	//--------------------------------------------------------------------
	static void bench_codec(long long n)
	{
		BenchReporter rep("codec");
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		std::string text;
		bool enc_ok;
		double encode_ms;
		long long expected_len;
		Ctree decoded;
		std::string derr;
		bool dec_ok;
		double decode_ms;
		std::string text2;
		bool reenc_ok;
		double reencode_ms;

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, n);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)n, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)n) return;

		t0 = BenchClock::now();
		enc_ok = Ctree_codec::encode(tree, text);
		encode_ms = ms_since(t0);
		rep.add_ms("encode_ms", encode_ms);
		expected_len = codec_expected_text_len(n);
		check(enc_ok, rep.name, "Ctree_codec::encode failed");
		check((long long)text.size() == expected_len, rep.name,
			"text length expected=" + ll_str(expected_len) + " got=" +
			ll_str((long long)text.size()));
		check(text.compare(0, 13, "tree-codec/1\n") == 0, rep.name,
			"encoded header mismatch");
		rep.add_kv("text_len", (long long)text.size());

		//Release the source tree before decoding to keep the peak bounded.
		tree.clear();
		t0 = BenchClock::now();
		dec_ok = Ctree_codec::decode(text, decoded, &derr);
		decode_ms = ms_since(t0);
		rep.add_ms("decode_ms", decode_ms);
		check(dec_ok, rep.name, "Ctree_codec::decode failed: " + derr);
		check(decoded.root_count() == 1 && decoded.size() == (size_t)n, rep.name,
			"decoded forest shape mismatch");
		check(decoded.root(0) != nullptr && decoded.root(0)->value == 0 &&
			decoded.root(0)->label == "n", rep.name, "decoded root mismatch");
		check(chain_matches(decoded.root(0), n, 0), rep.name,
			"decoded chain values/parents/labels mismatch");

		t0 = BenchClock::now();
		reenc_ok = Ctree_codec::encode(decoded, text2);
		reencode_ms = ms_since(t0);
		rep.add_ms("reencode_ms", reencode_ms);
		check(reenc_ok && text2 == text, rep.name,
			"re-encode mismatch; original len=" + ll_str((long long)text.size()) +
			" re-encoded len=" + ll_str((long long)text2.size()));
	}

	//--------------------------------------------------------------------
	// 8. lct: link-cut tree over an m=n/2 chain
	//--------------------------------------------------------------------
	static void bench_lct(long long n)
	{
		BenchReporter rep("lct");
		const long long m = n / 2;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		Ctree_lct lct;
		bool link_ok = true;
		double link_ms;
		const long long q = (m < 20000) ? m : 20000;
		const long long expected_sum = m * (m - 1) / 2;
		long long bad_sum = 0;
		double query_ms;
		long long mn = 0;
		long long mx = 0;
		long long after = 0;

		rep.add_kv("m", m);
		if (m == 0)
		{
			long long out = 0;

			check(lct.size() == 0 && !lct.contains(nullptr), rep.name,
				"empty LCT state mismatch");
			check(!lct.path_sum(nullptr, nullptr, out), rep.name,
				"empty path_sum should fail");
			rep.add_ms("chain_ms", 0.0);
			rep.add_ms("link_ms", 0.0);
			rep.add_ms("query_ms", 0.0);
			rep.add_kv("q", 0);
			return;
		}

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, m);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)m, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)m) return;

		t0 = BenchClock::now();
		for (long long i = 1; i < m; ++i)
		{
			if (!lct.link(nodes[(size_t)i], nodes[(size_t)(i - 1)])) link_ok = false;
		}
		link_ms = ms_since(t0);
		rep.add_ms("link_ms", link_ms);
		check(link_ok, rep.name, "Ctree_lct::link failed");
		//LCT registers nodes lazily; connected() registers both endpoints, so
		//this also covers the m==1 case where the link loop is empty.
		check(lct.connected(nodes[0], nodes[(size_t)(m - 1)]), rep.name,
			"endpoints not connected");
		check(lct.size() == (size_t)m && lct.contains(nodes[0]) &&
			lct.contains(nodes[(size_t)(m - 1)]), rep.name, "lct size/contains mismatch");
		check(lct.lca(nodes[(size_t)(m / 2)], nodes[(size_t)(m - 1)]) ==
			nodes[(size_t)(m / 2)], rep.name, "lca before evert mismatch");
		check(lct.lca(nodes[0], nodes[(size_t)(m - 1)]) == nodes[0], rep.name,
			"lca(root,last) before evert mismatch");

		t0 = BenchClock::now();
		for (long long i = 0; i < q; ++i)
		{
			long long out = 0;

			if (!lct.path_sum(nodes[0], nodes[(size_t)(m - 1)], out) ||
				out != expected_sum)
			{
				++bad_sum;
			}
		}
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);
		rep.add_kv("q", q);
		check(bad_sum == 0, rep.name,
			"path_sum mismatches=" + ll_str(bad_sum) + " expected=" +
			ll_str(expected_sum));
		check(lct.path_min(nodes[0], nodes[(size_t)(m - 1)], mn) && mn == 0,
			rep.name, "path_min expected=0 got=" + ll_str(mn));
		check(lct.path_max(nodes[0], nodes[(size_t)(m - 1)], mx) && mx == m - 1,
			rep.name, "path_max expected=" + ll_str(m - 1) + " got=" + ll_str(mx));

		check(lct.make_root(nodes[(size_t)(m - 1)]), rep.name, "make_root failed");
		check(lct.find_root(nodes[0]) == nodes[(size_t)(m - 1)], rep.name,
			"find_root(first) after evert mismatch");
		check(lct.find_root(nodes[(size_t)(m - 1)]) == nodes[(size_t)(m - 1)],
			rep.name, "find_root(last) after evert mismatch");
		check(lct.lca(nodes[0], nodes[(size_t)(m / 2)]) == nodes[(size_t)(m / 2)],
			rep.name, "lca(first, mid) after evert mismatch");
		check(lct.lca(nodes[(size_t)(m - 1)], nodes[0]) == nodes[(size_t)(m - 1)],
			rep.name, "lca(last, first) after evert mismatch");
		check(lct.path_sum(nodes[0], nodes[(size_t)(m - 1)], after) &&
			after == expected_sum, rep.name,
			"path_sum after evert expected=" + ll_str(expected_sum) + " got=" +
			ll_str(after));
	}

	//--------------------------------------------------------------------
	// 9. centroid: centroid decomposition + nearest-marked on an m=n/2 chain
	//--------------------------------------------------------------------
	static void bench_centroid(long long n)
	{
		BenchReporter rep("centroid");
		const long long m = n / 2;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		tree_node *root;
		tree_node *last;
		Ctree_centroid cd;
		bool build_ok;
		double build_ms;
		tree_node *croot;
		std::vector<tree_node *> anc;
		const long long q = (m < 2000) ? m : 2000;
		bool mark_ok = true;
		bool nearest_ok = true;
		long long bad_nearest = 0;
		int d = -1;
		std::set<long long> marked;
		Lcg rng(0x0C3A7E0D12345678ULL);
		double query_ms;
		std::string verr;
		bool validate_ok;
		double validate_ms;

		rep.add_kv("m", m);
		if (m == 0)
		{
			bool b = cd.build(nullptr);

			check(b && cd.empty() && cd.size() == 0 && cd.centroid_root() == nullptr,
				rep.name, "empty centroid build mismatch");
			check(!cd.mark(nullptr), rep.name, "mark(nullptr) should fail");
			check(!cd.nearest_marked(nullptr, d), rep.name,
				"nearest_marked(nullptr) should fail");
			check(cd.validate(&verr), rep.name, "empty centroid validate failed: " + verr);
			rep.add_ms("chain_ms", 0.0);
			rep.add_ms("build_ms", 0.0);
			rep.add_ms("query_ms", 0.0);
			rep.add_ms("validate_ms", 0.0);
			rep.add_kv("q", 0);
			return;
		}

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, m);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)m, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)m) return;
		root = nodes[0];
		last = nodes[(size_t)(m - 1)];

		t0 = BenchClock::now();
		build_ok = cd.build(root);
		build_ms = ms_since(t0);
		rep.add_ms("build_ms", build_ms);
		check(build_ok, rep.name, "Ctree_centroid::build failed");
		check(cd.size() == (size_t)m && cd.contains(root) && cd.contains(last),
			rep.name, "centroid size/contains mismatch");
		croot = cd.centroid_root();
		check(croot != nullptr && cd.centroid_depth(croot) == 0 &&
			cd.centroid_parent(croot) == nullptr, rep.name, "centroid root mismatch");
		check(cd.centroid_ancestors(last, anc) && !anc.empty() && anc.front() == croot &&
			anc.back() == last &&
			anc.size() == (size_t)(cd.centroid_depth(last) + 1), rep.name,
			"centroid_ancestors(last) mismatch");

		//Canonical mark(last) / nearest(first) check, then a batched random
		//mark+query stream verified against a sorted set of marked indices.
		t0 = BenchClock::now();
		if (!cd.mark(last)) mark_ok = false;
		if (!cd.nearest_marked(root, d) || d != (int)(m - 1)) nearest_ok = false;
		if (!cd.nearest_marked(last, d) || d != 0) nearest_ok = false;
		if (cd.marked_count() != 1) mark_ok = false;
		cd.reset_marks();
		if (cd.marked_count() != 0) mark_ok = false;
		if (cd.nearest_marked(root, d)) nearest_ok = false;
		for (long long j = 0; j < q; ++j)
		{
			long long a = rng.below(m);
			long long b = rng.below(m);
			long long exp = m;
			int got = -1;
			std::set<long long>::const_iterator it;

			if (!cd.mark(nodes[(size_t)a])) mark_ok = false;
			marked.insert(a);
			it = marked.lower_bound(b);
			if (it != marked.end())
			{
				long long dd = *it - b;

				if (dd < exp) exp = dd;
			}
			if (it != marked.begin())
			{
				long long dd;

				--it;
				dd = b - *it;
				if (dd < exp) exp = dd;
			}
			if (!cd.nearest_marked(nodes[(size_t)b], got) || got != (int)exp)
			{
				++bad_nearest;
			}
		}
		if (cd.marked_count() != marked.size()) mark_ok = false;
		query_ms = ms_since(t0);
		rep.add_ms("query_ms", query_ms);
		rep.add_kv("q", q);

		t0 = BenchClock::now();
		validate_ok = cd.validate(&verr);
		validate_ms = ms_since(t0);
		rep.add_ms("validate_ms", validate_ms);
		check(mark_ok, rep.name, "mark/reset_marks/marked_count mismatch");
		check(nearest_ok, rep.name, "nearest_marked canonical check mismatch");
		check(bad_nearest == 0, rep.name,
			"nearest_marked mismatches=" + ll_str(bad_nearest));
		check(validate_ok, rep.name, "validate failed: " + verr);

		cd.reset_marks();
		d = -1;
		check(cd.marked_count() == 0 && !cd.nearest_marked(root, d), rep.name,
			"reset_marks/nearest after reset mismatch");
	}

	//--------------------------------------------------------------------
	// 10. iso: rooted isomorphism + 64-bit hashes on an m=n/2 chain + copy
	//--------------------------------------------------------------------
	static void bench_iso(long long n)
	{
		BenchReporter rep("iso");
		const long long m = n / 2;
		Ctree tree;
		std::vector<tree_node *> nodes;
		BenchClock::time_point t0;
		bool chain;
		double chain_ms;
		tree_node *copy_last;
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;
		unsigned long long u1 = 0;
		unsigned long long u2 = 0;
		unsigned long long h3 = 0;
		bool r1;
		bool r2;
		bool u_ok1;
		bool u_ok2;
		bool iso_ok;
		double iso_ms;
		double hash_ms;
		bool iso_neg;
		bool r3;

		rep.add_kv("m", m);
		if (m == 0)
		{
			check(!Ctree_iso::rooted_isomorphic(nullptr, nullptr), rep.name,
				"rooted_isomorphic(nullptr,nullptr) should be false");
			check(!Ctree_iso::rooted_hash(nullptr, h1), rep.name,
				"rooted_hash(nullptr) should fail");
			check(!Ctree_iso::hash(nullptr, h1), rep.name, "hash(nullptr) should fail");
			rep.add_ms("chain_ms", 0.0);
			rep.add_ms("copy_ms", 0.0);
			rep.add_ms("iso_ms", 0.0);
			rep.add_ms("hash_ms", 0.0);
			return;
		}

		t0 = BenchClock::now();
		chain = build_chain(tree, nodes, m);
		chain_ms = ms_since(t0);
		rep.add_ms("chain_ms", chain_ms);
		check(chain && nodes.size() == (size_t)m, rep.name, "chain fixture failed");
		if (!chain || nodes.size() != (size_t)m) return;

		t0 = BenchClock::now();
		Ctree copy(tree);
		double copy_ms = ms_since(t0);
		rep.add_ms("copy_ms", copy_ms);
		check(copy.root_count() == 1 && copy.root(0) != nullptr &&
			copy.root(0) != nodes[0], rep.name, "copy root independence mismatch");
		check(copy.size() == (size_t)m, rep.name,
			"copy size expected=" + ll_str(m) + " got=" +
			ll_str((long long)copy.size()));
		copy_last = chain_last(copy.root(0));
		check(copy_last != nullptr && copy_last->value == m - 1, rep.name,
			"copy last value mismatch");

		t0 = BenchClock::now();
		iso_ok = Ctree_iso::rooted_isomorphic(nodes[0], copy.root(0));
		iso_ms = ms_since(t0);
		rep.add_ms("iso_ms", iso_ms);
		t0 = BenchClock::now();
		r1 = Ctree_iso::rooted_hash(nodes[0], h1);
		r2 = Ctree_iso::rooted_hash(copy.root(0), h2);
		u_ok1 = Ctree_iso::hash(nodes[0], u1);
		u_ok2 = Ctree_iso::hash(copy.root(0), u2);
		hash_ms = ms_since(t0);
		rep.add_ms("hash_ms", hash_ms);
		check(iso_ok, rep.name, "rooted_isomorphic identical chains should be true");
		check(r1 && r2 && h1 == h2, rep.name, "rooted_hash mismatch");
		check(u_ok1 && u_ok2 && u1 == u2, rep.name, "unrooted hash mismatch");

		//Negative check: changing one value must break exact iso and root hash.
		if (copy_last != nullptr) copy_last->value = -1;
		iso_neg = Ctree_iso::rooted_isomorphic(nodes[0], copy.root(0));
		r3 = Ctree_iso::rooted_hash(copy.root(0), h3);
		check(!iso_neg && r3 && h3 != h1, rep.name,
			"changed value should break isomorphism and rooted_hash");
	}

	//--------------------------------------------------------------------
	// 11. ordered: 7 ordered search trees, k=n/2 shuffled unique keys
	//--------------------------------------------------------------------
	template <typename Tree>
	static void ordered_run_impl(const std::vector<long long> &keys, Tree &tree,
		BenchReporter &rep)
	{
		const long long k = (long long)keys.size();
		bool insert_ok = true;
		bool queries_ok = true;
		bool validate_ok;
		BenchClock::time_point t0;
		double insert_ms;
		double verify_ms;
		int height;

		rep.add_kv("k", k);
		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			if (!tree.insert(keys[i])) insert_ok = false;
		}
		insert_ms = ms_since(t0);
		rep.add_ms("insert_ms", insert_ms);
		check(insert_ok, rep.name, "insert returned false for a unique key");
		check(tree.size() == (size_t)k && tree.empty() == (k == 0), rep.name,
			"size/empty expected=" + ll_str(k) + " got=" +
			ll_str((long long)tree.size()));
		height = tree.height();
		rep.add_kv("height", (long long)height);
		check((k == 0 && height == 0) || (k > 0 && height >= 1), rep.name,
			"height sanity failed: " + ll_str((long long)height));

		t0 = BenchClock::now();
		if (k > 0)
		{
			long long mid = k / 2;
			long long v = 0;

			if (!tree.contains(keys[0])) queries_ok = false;
			if (!tree.contains(keys[(size_t)mid])) queries_ok = false;
			if (tree.contains(-1)) queries_ok = false;
			if (tree.contains(k)) queries_ok = false;
			if (!tree.kth(0, v) || v != 0) queries_ok = false;
			if (!tree.kth((size_t)mid, v) || v != mid) queries_ok = false;
			if (!tree.kth((size_t)(k - 1), v) || v != k - 1) queries_ok = false;
			if (tree.kth((size_t)k, v)) queries_ok = false;
		}
		else
		{
			long long v = 0;

			if (tree.contains(0)) queries_ok = false;
			if (tree.kth(0, v)) queries_ok = false;
		}
		validate_ok = tree.validate();
		verify_ms = ms_since(t0);
		rep.add_ms("verify_ms", verify_ms);
		check(queries_ok, rep.name, "contains/kth mismatch");
		check(validate_ok, rep.name, "validate failed after queries");
	}

	template <typename Tree>
	static void bench_ordered_default(const char *name, const std::vector<long long> &keys)
	{
		BenchReporter rep(name);
		Tree tree;

		ordered_run_impl(keys, tree, rep);
	}

	template <typename Tree>
	static void bench_ordered_degree(const char *name, const std::vector<long long> &keys,
		int degree)
	{
		BenchReporter rep(name);
		Tree tree(degree);

		ordered_run_impl(keys, tree, rep);
	}

	//--------------------------------------------------------------------
	// 12. meldable: binary heap / leftist heap / skew heap, k=n/2 values
	//--------------------------------------------------------------------
	static bool meldable_push(Ctree_heap &heap, long long value)
	{
		heap.push(value);
		return true;
	}

	static bool meldable_push(Ctree_leftist &heap, long long value)
	{
		return heap.push(value);
	}

	static bool meldable_push(Ctree_skew &heap, long long value)
	{
		return heap.push(value);
	}

	template <typename Heap>
	static void meldable_run_impl(const std::vector<long long> &values, Heap &heap,
		BenchReporter &rep)
	{
		const long long k = (long long)values.size();
		std::vector<long long> expected = values;
		bool push_ok = true;
		bool pop_ok = true;
		bool validate_ok;
		bool empty_after;
		long long bad = 0;
		long long got = 0;
		long long extra = 0;
		BenchClock::time_point t0;
		double push_ms;
		double validate_ms;
		double pop_ms;

		rep.add_kv("k", k);
		std::sort(expected.begin(), expected.end());
		t0 = BenchClock::now();
		for (size_t i = 0; i < values.size(); ++i)
		{
			if (!meldable_push(heap, values[i])) push_ok = false;
		}
		push_ms = ms_since(t0);
		rep.add_ms("push_ms", push_ms);
		check(push_ok && heap.size() == (size_t)k && heap.empty() == (k == 0), rep.name,
			"push size/empty mismatch");
		t0 = BenchClock::now();
		validate_ok = heap.validate();
		validate_ms = ms_since(t0);
		rep.add_ms("validate_ms", validate_ms);
		check(validate_ok, rep.name, "validate failed after pushes");

		t0 = BenchClock::now();
		for (long long i = 0; i < k; ++i)
		{
			got = 0;
			if (!heap.pop(got) || got != expected[(size_t)i]) ++bad;
		}
		empty_after = heap.empty() && heap.size() == 0;
		if (heap.pop(extra)) pop_ok = false;
		pop_ms = ms_since(t0);
		rep.add_ms("pop_ms", pop_ms);
		check(bad == 0, rep.name,
			"pop order mismatches=" + ll_str(bad) + " (expected sorted input)");
		check(empty_after, rep.name, "heap not empty after draining");
		check(pop_ok, rep.name, "pop on empty heap returned true");
	}

	template <typename Heap>
	static void bench_meldable(const char *name, const std::vector<long long> &values)
	{
		BenchReporter rep(name);
		Heap heap;

		meldable_run_impl(values, heap, rep);
	}

	//--------------------------------------------------------------------
	// 13. misc: segment tree, Fenwick tree, union-find, trie
	//--------------------------------------------------------------------
	static long long fenwick_expected_prefix(long long count)
	{
		long long full = count / 5;
		long long rem = count % 5;

		return full * 15 + rem * (rem + 1) / 2;
	}

	static long long fenwick_expected_lower_bound(long long target, long long n)
	{
		long long total = fenwick_expected_prefix(n);
		long long lo;
		long long hi;

		if (target <= 0 || target > total) return -1;
		lo = 1;
		hi = n;
		while (lo < hi)
		{
			long long mid = lo + (hi - lo) / 2;

			if (fenwick_expected_prefix(mid) >= target) hi = mid;
			else lo = mid + 1;
		}
		return lo - 1;
	}

	static long long uf_ref_find(std::vector<long long> &parent, long long x)
	{
		long long root = x;

		while (parent[(size_t)root] != root) root = parent[(size_t)root];
		while (parent[(size_t)x] != root)
		{
			long long next = parent[(size_t)x];

			parent[(size_t)x] = root;
			x = next;
		}
		return root;
	}

	static void bench_misc(long long n)
	{
		BenchReporter rep("misc");

		//Ctree_segment: n values, build + n/2 short range_sum/range_add pairs.
		{
			const long long seg_q = n / 2;
			std::vector<long long> values((size_t)n);
			std::vector<long long> exp;
			Ctree_segment seg;
			BenchClock::time_point t0;
			double build_ms;
			double ops_ms;
			bool ok = true;

			for (long long i = 0; i < n; ++i) values[(size_t)i] = i;
			t0 = BenchClock::now();
			seg.build(values);
			build_ms = ms_since(t0);
			rep.add_ms("seg_build_ms", build_ms);
			exp = values;
			if (seg.size() != (size_t)n || seg.empty()) ok = false;
			{
				long long full = 0;

				if (!seg.range_sum(0, (int)(n - 1), full) || full != n * (n - 1) / 2)
				{
					ok = false;
				}
			}
			t0 = BenchClock::now();
			for (long long j = 0; j < seg_q; ++j)
			{
				long long l = (j * 7) % n;
				long long r = l + 15;
				long long delta = (j % 7) - 3;
				long long expected_sum = 0;
				long long got_sum = 0;

				if (r >= n) r = n - 1;
				for (long long k = l; k <= r; ++k) expected_sum += exp[(size_t)k];
				if (!seg.range_sum((int)l, (int)r, got_sum) || got_sum != expected_sum)
				{
					ok = false;
				}
				if (!seg.range_add((int)l, (int)r, delta)) ok = false;
				for (long long k = l; k <= r; ++k) exp[(size_t)k] += delta;
			}
			ops_ms = ms_since(t0);
			rep.add_ms("seg_ops_ms", ops_ms);
			{
				long long total = 0;
				long long mn = exp[0];
				long long mx = exp[0];
				long long got_total = 0;
				long long got_min = 0;
				long long got_max = 0;

				for (long long i = 0; i < n; ++i)
				{
					long long v = exp[(size_t)i];

					total += v;
					if (v < mn) mn = v;
					if (v > mx) mx = v;
				}
				if (!seg.range_sum(0, (int)(n - 1), got_total) || got_total != total)
				{
					ok = false;
				}
				if (!seg.range_min(0, (int)(n - 1), got_min) || got_min != mn) ok = false;
				if (!seg.range_max(0, (int)(n - 1), got_max) || got_max != mx) ok = false;
				for (long long i = 0; i < 3; ++i)
				{
					long long idx = (i == 0) ? 0 : ((i == 1) ? (n / 2) : (n - 1));
					long long got = 0;

					if (!seg.value_at((int)idx, got) || got != exp[(size_t)idx])
					{
						ok = false;
					}
				}
				if (seg.range_sum(-1, 0, got_total)) ok = false;
				if (seg.range_sum(0, (int)n, got_total)) ok = false;
			}
			check(ok, rep.name,
				"segment build/range_sum/range_add/range_min/range_max mismatch");
		}

		//Ctree_fenwick: build + n prefix sums + n/2 range sums + lower_bound.
		{
			std::vector<long long> values((size_t)n);
			Ctree_fenwick fw;
			BenchClock::time_point t0;
			double build_ms;
			double query_ms;
			bool ok = true;
			long long total;
			long long lb_q;
			Lcg rng(0x0F3A7C1D5EEDBEEFULL);

			for (long long i = 0; i < n; ++i) values[(size_t)i] = (i % 5) + 1;
			t0 = BenchClock::now();
			fw.build(values);
			build_ms = ms_since(t0);
			rep.add_ms("fenwick_build_ms", build_ms);
			total = fenwick_expected_prefix(n);
			if (fw.size() != (size_t)n || fw.empty()) ok = false;
			t0 = BenchClock::now();
			for (long long i = 0; i < n; ++i)
			{
				long long got = 0;

				if (!fw.prefix_sum((int)i, got) ||
					got != fenwick_expected_prefix(i + 1))
				{
					ok = false;
				}
			}
			for (long long j = 0; j < n / 2; ++j)
			{
				long long l = (j * 13) % n;
				long long r = (j * 29 + 1) % n;
				long long got = 0;
				long long expected;

				if (l > r) std::swap(l, r);
				expected = fenwick_expected_prefix(r + 1) - fenwick_expected_prefix(l);
				if (!fw.range_sum((int)l, (int)r, got) || got != expected) ok = false;
			}
			lb_q = (n < 1000) ? n : 1000;
			{
				long long edge_targets[4];
				int edge_count = 4;

				edge_targets[0] = 1;
				edge_targets[1] = total;
				edge_targets[2] = total + 1;
				edge_targets[3] = 0;
				for (int i = 0; i < edge_count; ++i)
				{
					long long expected = fenwick_expected_lower_bound(edge_targets[i], n);

					if ((long long)fw.lower_bound(edge_targets[i]) != expected)
					{
						ok = false;
					}
				}
			}
			for (long long j = 0; j < lb_q; ++j)
			{
				long long target = 1 + rng.below(total);
				long long expected = fenwick_expected_lower_bound(target, n);

				if ((long long)fw.lower_bound(target) != expected) ok = false;
			}
			query_ms = ms_since(t0);
			rep.add_ms("fenwick_query_ms", query_ms);
			check(ok, rep.name,
				"fenwick build/prefix_sum/range_sum/lower_bound mismatch");
		}

		//Ctree_union_find: n init + n/2 unite + n find, differential vs reference.
		{
			Ctree_union_find uf;
			std::vector<long long> ref_parent((size_t)n);
			std::vector<long long> ref_size((size_t)n, 1);
			std::vector<long long> ref_root_of((size_t)n);
			std::vector<int> uf_roots((size_t)n);
			BenchClock::time_point t0;
			double init_ms;
			double ops_ms;
			bool init_ok;
			bool unite_ok = true;
			bool ok = true;
			long long uq = n / 2;
			long long ref_components = 0;
			std::map<long long, long long> ref_to_uf;
			std::map<long long, long long> uf_to_ref;

			for (long long i = 0; i < n; ++i) ref_parent[(size_t)i] = i;
			t0 = BenchClock::now();
			init_ok = uf.init((int)n);
			init_ms = ms_since(t0);
			rep.add_ms("uf_init_ms", init_ms);
			check(init_ok && uf.size() == (size_t)n && uf.count() == (int)n, rep.name,
				"union-find init mismatch");
			t0 = BenchClock::now();
			for (long long j = 0; j < uq; ++j)
			{
				long long a = (j * 37 + 5) % n;
				long long b = (j * 91 + 17) % n;
				long long ra = uf_ref_find(ref_parent, a);
				long long rb = uf_ref_find(ref_parent, b);
				bool expect = (ra != rb);
				bool got = uf.unite((int)a, (int)b);

				if (got != expect) unite_ok = false;
				if (expect)
				{
					if (ref_size[(size_t)ra] < ref_size[(size_t)rb]) std::swap(ra, rb);
					ref_parent[(size_t)rb] = ra;
					ref_size[(size_t)ra] += ref_size[(size_t)rb];
				}
			}
			for (long long i = 0; i < n; ++i)
			{
				int r = uf.find((int)i);

				uf_roots[(size_t)i] = r;
				if (r < 0 || r >= (int)n) ok = false;
			}
			ops_ms = ms_since(t0);
			rep.add_ms("uf_ops_ms", ops_ms);
			for (long long i = 0; i < n; ++i)
			{
				ref_root_of[(size_t)i] = uf_ref_find(ref_parent, i);
			}
			for (long long i = 0; i < n; ++i)
			{
				long long rr = ref_root_of[(size_t)i];
				long long ur = uf_roots[(size_t)i];
				std::map<long long, long long>::iterator it;

				it = ref_to_uf.find(rr);
				if (it == ref_to_uf.end()) ref_to_uf[rr] = ur;
				else if (it->second != ur) ok = false;
				it = uf_to_ref.find(ur);
				if (it == uf_to_ref.end()) uf_to_ref[ur] = rr;
				else if (it->second != rr) ok = false;
			}
			for (long long i = 0; i < n; ++i)
			{
				if (ref_root_of[(size_t)i] == i) ++ref_components;
			}
			if ((long long)ref_to_uf.size() != ref_components) ok = false;
			if (uf_to_ref.size() != ref_to_uf.size()) ok = false;
			if ((long long)uf.count() != ref_components) ok = false;
			for (long long i = 0; i < n; ++i)
			{
				long long rr = ref_root_of[(size_t)i];

				if (uf.component_size((int)i) != (int)ref_size[(size_t)rr]) ok = false;
			}
			if (uf.find(-1) != -1 || uf.find((int)n) != -1) ok = false;
			if (uf.unite(-1, 0) || uf.unite(0, (int)n)) ok = false;
			if (uf.connected(0, (int)n) || uf.component_size(-1) != -1) ok = false;
			check(unite_ok, rep.name, "unite return mismatches reference");
			check(ok, rep.name, "union-find partition/component-size mismatch");
			rep.add_kv("uf_components", (long long)uf.count());
		}

		//Ctree_trie: k=n/4 unique decimal-suffixed words, insert/contains/collect/erase.
		{
			const long long k = n / 4;
			std::vector<std::string> words;
			Ctree_trie trie;
			BenchClock::time_point t0;
			double insert_ms;
			double query_ms;
			bool ins_ok = true;
			bool cont_ok = true;
			bool starts_ok;
			bool collect_ok = true;
			bool erase_ok = true;
			std::vector<std::string> collected;
			std::vector<std::string> sub;
			std::vector<std::string> sorted_words;
			std::vector<std::string> expected_sub;

			words.reserve((size_t)k);
			for (long long i = 0; i < k; ++i)
			{
				char buf[32];

				std::snprintf(buf, sizeof(buf), "w%lld", i);
				words.push_back(std::string(buf));
			}
			t0 = BenchClock::now();
			for (size_t i = 0; i < words.size(); ++i)
			{
				if (!trie.insert(words[i])) ins_ok = false;
			}
			insert_ms = ms_since(t0);
			rep.add_ms("trie_insert_ms", insert_ms);
			rep.add_kv("trie_k", k);
			check(ins_ok && trie.count() == (size_t)k && trie.size() == (size_t)k &&
				trie.node_count() >= (size_t)k + 1, rep.name,
				"trie insert/count/node_count mismatch");
			t0 = BenchClock::now();
			for (size_t i = 0; i < words.size(); ++i)
			{
				if (!trie.contains(words[i])) cont_ok = false;
			}
			starts_ok = trie.starts_with("") && !trie.starts_with("x") &&
				(trie.starts_with("w") == (k > 0));
			trie.collect("w", collected);
			trie.collect("w1", sub);
			query_ms = ms_since(t0);
			rep.add_ms("trie_query_ms", query_ms);
			sorted_words = words;
			std::sort(sorted_words.begin(), sorted_words.end());
			if (collected != sorted_words) collect_ok = false;
			for (size_t i = 0; i < sorted_words.size(); ++i)
			{
				if (sorted_words[i].compare(0, 2, "w1") == 0)
				{
					expected_sub.push_back(sorted_words[i]);
				}
			}
			if (sub != expected_sub) collect_ok = false;
			check(cont_ok, rep.name, "trie contains mismatch");
			check(starts_ok, rep.name, "trie starts_with mismatch");
			check(collect_ok, rep.name, "trie collect mismatch");
			if (k > 0)
			{
				if (!trie.erase(words.back()) || trie.contains(words.back()) ||
					trie.count() != (size_t)(k - 1))
				{
					erase_ok = false;
				}
			}
			else if (trie.erase("w0"))
			{
				erase_ok = false;
			}
			check(erase_ok, rep.name, "trie erase mismatch");
		}
	}

	struct BenchPoint
	{
		int x;
		int y;
	};

	static int bench_point_compare(const void *a, size_t asize, const void *b, size_t bsize)
	{
		const BenchPoint *pa = (const BenchPoint *)a;
		const BenchPoint *pb = (const BenchPoint *)b;

		if (asize != sizeof(BenchPoint) || bsize != sizeof(BenchPoint) || pa == nullptr || pb == nullptr) return 0;
		if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
		if (pa->y != pb->y) return (pa->y < pb->y) ? -1 : 1;
		return 0;
	}

	static bool bench_point_equal(const void *a, size_t asize, const void *b, size_t bsize)
	{
		return bench_point_compare(a, asize, b, bsize) == 0;
	}

	static unsigned long long bench_point_hash(const void *a, size_t asize)
	{
		const BenchPoint *p = (const BenchPoint *)a;

		if (asize != sizeof(BenchPoint) || p == nullptr) return 0;
		return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x,
			(unsigned long long)(unsigned int)p->y);
	}

	static bool bench_point_to_text(const void *a, size_t asize, std::string &out)
	{
		const BenchPoint *p = (const BenchPoint *)a;
		char buf[64];
		int n;

		if (asize != sizeof(BenchPoint) || p == nullptr) return false;
		n = std::snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
		if (n <= 0) return false;
		out.assign(buf, (size_t)n);
		return true;
	}

	static bool bench_point_from_text(const std::string &text, void **out, size_t &out_size)
	{
		int x = 0;
		int y = 0;

		if (out == nullptr || std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2) return false;
		{
			BenchPoint *p = new BenchPoint();

			p->x = x;
			p->y = y;
			*out = p;
			out_size = sizeof(BenchPoint);
		}
		return true;
	}

	static void *bench_point_clone(const void *a, size_t asize)
	{
		const BenchPoint *p = (const BenchPoint *)a;
		BenchPoint *copy;

		if (asize != sizeof(BenchPoint) || p == nullptr) return nullptr;
		copy = new BenchPoint();
		copy->x = p->x;
		copy->y = p->y;
		return copy;
	}

	static void bench_point_destroy(void *a, size_t asize)
	{
		(void)asize;
		delete (BenchPoint *)a;
	}

	static const tree_payload_ops bench_point_ops = {
		"benchpt", bench_point_compare, bench_point_equal, bench_point_hash,
		bench_point_to_text, bench_point_from_text, bench_point_clone, bench_point_destroy
	};

	static long long payload_scale(long long n)
	{
		long long m = n / 10;

		if (m < 1) m = 1;
		if (m > 20000) m = 20000;
		return m;
	}

	static long long map_scale(long long n)
	{
		long long m = n / 5;

		if (m < 1) m = 1;
		if (m > 30000) m = 30000;
		return m;
	}

	static tree_payload bench_payload_for(long long i)
	{
		switch ((int)(i % 6))
		{
			case 0:
				return tree_payload::make_int((long long)(i * 2654435761ULL));
			case 1:
			{
				char buf[48];
				int n = std::snprintf(buf, sizeof(buf), "key-%lld", i);

				return tree_payload::make_string(std::string(buf, n > 0 ? (size_t)n : 0));
			}
			case 2:
			{
				Udata u;

				u = Udata();
				u.type = UdataType::int_i;
				u.data.i = (int)((i * 17) % 100000);
				u.len = 1;
				return tree_payload::make_udata(u);
			}
			case 3:
			{
				Udata u;
				std::string s("udata-");

				s += std::to_string(i);
				u = Udata();
				u.type = UdataType::std_string_ss;
				u.data.ss = &s;
				u.len = 1;
				return tree_payload::make_udata(u);
			}
			case 4:
				return tree_payload::make_real((double)((i % 1000) - 500) / 8.0);
			default:
			{
				if (i % 12 == 5)
				{
					BenchPoint *p = new BenchPoint();

					p->x = (int)(i % 1000);
					p->y = (int)((i * 7) % 1000);
					return tree_payload::make_custom(p, sizeof(BenchPoint), &bench_point_ops, true);
				}
				return tree_payload::make_bytes("bytes-" + std::to_string(i));
			}
		}
	}

	static void bench_payload_family(long long n)
	{
		long long m = payload_scale(n);
		BenchReporter rep("payload_family");
		std::vector<tree_payload> vals;
		std::vector<tree_payload> copies;
		std::vector<tree_payload> sorted;
		bool copy_ok = true;
		bool hash_ok = true;
		bool sort_ok = true;
		bool codec_ok = true;
		bool reencode_ok = true;
		unsigned long long hash_acc = 0;
		std::string tag;
		std::string text;
		std::string err;
		tree_payload_registry registry;
		BenchClock::time_point t0;

		registry.add(&bench_point_ops);
		vals.reserve((size_t)m);
		t0 = BenchClock::now();
		for (long long i = 0; i < m; ++i) vals.push_back(bench_payload_for(i));
		rep.add_ms("build_ms", ms_since(t0));
		rep.add_kv("m", m);

		t0 = BenchClock::now();
		copies = vals;
		for (size_t i = 0; i < vals.size(); ++i)
		{
			if (!(copies[i] == vals[i]) || copies[i].hash() != vals[i].hash() ||
				copies[i].type_tag() != vals[i].type_tag())
			{
				copy_ok = false;
			}
			hash_acc ^= copies[i].hash();
		}
		rep.add_ms("copy_hash_ms", ms_since(t0));
		check(copy_ok, rep.name, "payload copy/hash mismatch");

		t0 = BenchClock::now();
		for (size_t i = 0; i < vals.size(); ++i)
		{
			unsigned long long h = vals[i].hash();

			hash_acc ^= h;
			if (h != vals[i].hash()) hash_ok = false;
		}
		rep.add_ms("hash_ms", ms_since(t0));
		(void)hash_acc;

		t0 = BenchClock::now();
		sorted = vals;
		std::sort(sorted.begin(), sorted.end());
		for (size_t i = 1; i < sorted.size(); ++i)
		{
			if (sorted[i - 1] > sorted[i]) sort_ok = false;
			if (sorted[i - 1] == sorted[i] && sorted[i - 1].hash() != sorted[i].hash()) hash_ok = false;
		}
		rep.add_ms("sort_ms", ms_since(t0));
		check(sort_ok, rep.name, "payload sort order mismatch");
		check(hash_ok, rep.name, "equal payload hash mismatch");

		t0 = BenchClock::now();
		for (size_t i = 0; i < vals.size(); ++i)
		{
			tree_payload dec;
			std::string tag2;
			std::string text2;

			if (!tree_payload_codec::encode(vals[i], tag, text, &err) ||
				!tree_payload_codec::decode(tag, text, dec, &registry, &err) ||
				!(dec == vals[i]) || dec.hash() != vals[i].hash())
			{
				codec_ok = false;
				break;
			}
			if ((i % 16) == 0 && (!tree_payload_codec::encode(dec, tag2, text2) || tag2 != tag || text2 != text))
			{
				reencode_ok = false;
				break;
			}
		}
		rep.add_ms("codec_ms", ms_since(t0));
		check(codec_ok, rep.name, "payload codec roundtrip mismatch");
		check(reencode_ok, rep.name, "payload codec reencode mismatch");
		check(sorted.size() == (size_t)m && copies.size() == (size_t)m, rep.name, "payload size mismatch");
	}

	static void bench_payload_map(long long n)
	{
		long long m = map_scale(n);
		BenchReporter rep("payload_map");
		Ctree_payload_map pm;
		std::map<long long, tree_payload> ref;
		std::vector<long long> keys;
		std::vector<tree_payload> order;
		bool insert_ok = true;
		bool find_ok = true;
		bool erase_ok = true;
		bool inorder_ok = true;
		long long found = 0;
		BenchClock::time_point t0;
		size_t seed = 0x12345678u;

		keys.reserve((size_t)m);
		for (long long i = 0; i < m; ++i) keys.push_back(i);
		for (long long i = m - 1; i > 0; --i)
		{
			size_t j;
			long long tmp;

			seed = seed * 1103515245u + 12345u;
			j = (size_t)((seed >> 8) % (unsigned long long)(i + 1));
			tmp = keys[(size_t)i];
			keys[(size_t)i] = keys[j];
			keys[j] = tmp;
		}
		rep.add_kv("m", m);

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			long long k = keys[i];
			tree_payload pk;
			tree_payload val = tree_payload::make_string("v-" + std::to_string(k));

			if ((i % 2) == 0) pk = tree_payload::make_int(k);
			else
			{
				Udata u;

				u = Udata();
				u.type = UdataType::int_i;
				u.data.i = (int)k;
				u.len = 1;
				pk = tree_payload::make_udata(u);
			}
			if (pm.insert(pk, val) != ref.insert(std::make_pair(k, val)).second) insert_ok = false;
		}
		rep.add_ms("insert_ms", ms_since(t0));
		check(insert_ok, rep.name, "payload map insert differential");
		check(pm.size() == (size_t)m && pm.validate(), rep.name, "payload map insert size/validate");

		pm.inorder_keys(order);
		for (size_t i = 0; i < order.size(); ++i)
		{
			if (order[i].as_int() != (long long)i) inorder_ok = false;
		}
		check(inorder_ok, rep.name, "payload map inorder keys");

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			tree_payload pk;
			const tree_payload *vp;

			if ((i % 2) == 0) pk = tree_payload::make_int(keys[i]);
			else
			{
				Udata u;

				u = Udata();
				u.type = UdataType::int_i;
				u.data.i = (int)keys[i];
				u.len = 1;
				pk = tree_payload::make_udata(u);
			}
			vp = pm.find_value(pk);
			if (vp == nullptr) find_ok = false;
			else
			{
				if ((i % 64) == 0 && *vp != tree_payload::make_string("v-" + std::to_string(keys[i])))
					find_ok = false;
				++found;
			}
		}
		rep.add_ms("find_ms", ms_since(t0));
		check(find_ok && found == m, rep.name, "payload map find differential");
		check(pm.find_value(tree_payload::make_int(-1)) == nullptr,
			rep.name, "payload map missing key");

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			long long k = keys[i];
			tree_payload pk;

			if ((i % 2) == 0) pk = tree_payload::make_int(k);
			else
			{
				Udata u;

				u = Udata();
				u.type = UdataType::int_i;
				u.data.i = (int)k;
				u.len = 1;
				pk = tree_payload::make_udata(u);
			}
			if (pm.erase(pk) != (ref.erase(k) > 0)) erase_ok = false;
		}
		rep.add_ms("erase_ms", ms_since(t0));
		check(erase_ok && pm.empty() && ref.empty() && pm.validate(), rep.name, "payload map erase differential");
	}

	static void bench_template_map(long long n)
	{
		long long m = map_scale(n);
		BenchReporter rep("template_map");
		Ctree_map<long long, long long> mm;
		Ctree_map<long long, tree_payload> mp;
		std::map<long long, long long> ref;
		std::vector<long long> keys;
		bool insert_ok = true;
		bool find_ok = true;
		bool erase_ok = true;
		long long found = 0;
		BenchClock::time_point t0;
		size_t seed = 0x9e3779b9u;

		keys.reserve((size_t)m);
		for (long long i = 0; i < m; ++i) keys.push_back(i);
		for (long long i = m - 1; i > 0; --i)
		{
			size_t j;
			long long tmp;

			seed = seed * 1103515245u + 12345u;
			j = (size_t)((seed >> 8) % (unsigned long long)(i + 1));
			tmp = keys[(size_t)i];
			keys[(size_t)i] = keys[j];
			keys[j] = tmp;
		}
		rep.add_kv("m", m);

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			long long k = keys[i];

			if (mm.insert(k, k * 3) != ref.insert(std::make_pair(k, k * 3)).second) insert_ok = false;
			if (!mp.insert(k, tree_payload::make_int(k * 5))) insert_ok = false;
		}
		rep.add_ms("insert_ms", ms_since(t0));
		check(insert_ok && mm.validate() && mp.validate() && mm.size() == (size_t)m &&
			mp.size() == (size_t)m, rep.name, "template map insert/validate");

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			long long v = 0;
			tree_payload pv;

			if (!mm.get(keys[i], v) || v != keys[i] * 3) find_ok = false;
			if (!mp.get(keys[i], pv) || pv.as_int() != keys[i] * 5) find_ok = false;
			++found;
		}
		rep.add_ms("find_ms", ms_since(t0));
		check(find_ok && found == m, rep.name, "template map find");

		t0 = BenchClock::now();
		for (size_t i = 0; i < keys.size(); ++i)
		{
			long long k = keys[i];

			if (mm.erase(k) != (ref.erase(k) > 0)) erase_ok = false;
			if (!mp.erase(k)) erase_ok = false;
		}
		rep.add_ms("erase_ms", ms_since(t0));
		check(erase_ok && mm.empty() && mp.empty() && ref.empty() && mm.validate() && mp.validate(),
			rep.name, "template map erase");
	}

	static bool bench_map_identity(void *ctx, const tree_node *node, tree_payload &out)
	{
		(void)ctx;
		out = node->payload;
		return true;
	}

	static bool bench_keep_all(void *ctx, const tree_node *node)
	{
		(void)ctx;
		(void)node;
		return true;
	}

	static bool bench_zip_a(void *ctx, const tree_payload &a, const tree_payload &b, tree_payload &out)
	{
		(void)ctx;
		(void)b;
		out = a;
		return true;
	}

	static int bench_visit_count(void *ctx, tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		long long *counter = (long long *)ctx;

		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		++(*counter);
		return tree_visit_continue;
	}

	static Ctree bench_payload_tree(long long m, bool serializable)
	{
		Ctree t;
		std::vector<tree_node *> nodes;
		size_t n = (size_t)m;

		nodes.reserve(n);
		for (size_t i = 0; i < n; ++i)
		{
			tree_payload p = bench_payload_for((long long)i);
			tree_node *node;

			if (serializable && p.kind() == TreePayloadKind::bytes)
			{
				p = tree_payload::make_int((long long)i);
			}
			if (i == 0) node = t.new_root(p, "bench-root");
			else node = t.new_child(nodes[(i - 1) / 2], p, "n" + std::to_string(i));
			nodes.push_back(node);
		}
		return t;
	}

	static bool all_equal_payloads_bench(const tree_node *a, const tree_node *b)
	{
		return Ctree_generic::equal(a, b, nullptr, tree_match_all);
	}

	static void bench_generic_payload_ops(long long n)
	{
		long long m = payload_scale(n);
		BenchReporter rep("generic_payload_ops");
		Ctree t = bench_payload_tree(m, false);
		Ctree clone = t;
		Ctree mapped;
		Ctree filtered;
		Ctree pruned;
		Ctree zipped;
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;
		int cmp = 7;
		long long visited = 0;
		BenchClock::time_point t0;

		rep.add_kv("m", m);
		check(Ctree_generic::equal(t.root(0), clone.root(0), nullptr, tree_match_all),
			rep.name, "tree copy equal");

		t0 = BenchClock::now();
		check(Ctree_generic::map_values(t, bench_map_identity, nullptr, mapped) && mapped.size() == t.size(),
			rep.name, "map_values ok");
		rep.add_ms("map_values_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_generic::filter_clone(t, bench_keep_all, nullptr, filtered) == t.size(),
			rep.name, "filter_clone ok");
		rep.add_ms("filter_clone_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_generic::prune_clone(t, bench_keep_all, nullptr, pruned) == t.size(),
			rep.name, "prune_clone ok");
		rep.add_ms("prune_clone_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_generic::zip_values(t.root(0), clone.root(0), bench_zip_a, nullptr, zipped) &&
			zipped.size() == t.size(), rep.name, "zip_values ok");
		rep.add_ms("zip_values_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_generic::compare(t.root(0), clone.root(0), cmp) && cmp == 0,
			rep.name, "compare equal");
		check(Ctree_generic::walk(t, tree_preorder, bench_visit_count, &visited) == tree_visit_continue &&
			visited == m, rep.name, "walk count");
		rep.add_ms("compare_walk_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_generic::canonical_hash(t.root(0), h1) &&
			Ctree_generic::rooted_iso_hash(t.root(0), h2) && h1 == h2,
			rep.name, "canonical/iso hash");
		rep.add_ms("canonical_hash_ms", ms_since(t0));

		check(mapped.size() == t.size() && filtered.size() == t.size() &&
			pruned.size() == t.size() && all_equal_payloads_bench(t.root(0), mapped.root(0)),
			rep.name, "generic transform equality");
	}

	static void bench_payload_codec_db(long long n)
	{
		long long m = payload_scale(n);
		BenchReporter rep("payload_codec_db");
		Ctree t = bench_payload_tree(m, true);
		Ctree decoded;
		Ctree_db db;
		Ctree_db db2;
		std::string text;
		std::string text2;
		std::string err;
		tree_payload_registry registry;
		bool db_ok = true;
		BenchClock::time_point t0;

		registry.add(&bench_point_ops);
		rep.add_kv("m", m);

		t0 = BenchClock::now();
		check(Ctree_codec::encode_v2(t, text) && !text.empty(), rep.name, "codec v2 encode");
		rep.add_ms("encode_v2_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_codec::decode_v2(text, decoded, &err, 1000000, &registry) &&
			Ctree_generic::equal(t.root(0), decoded.root(0), nullptr, tree_match_all),
			rep.name, "codec v2 decode equal");
		rep.add_ms("decode_v2_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(Ctree_codec::encode_v2(decoded, text2) && text2 == text, rep.name, "codec v2 canonical");
		rep.add_ms("reencode_v2_ms", ms_since(t0));

		// Build DB by pre-order traversal, tracking each node's DB parent id.
		t0 = BenchClock::now();
		{
			struct DbFrame
			{
				const tree_node *node;
				long long parent_id;
				DbFrame(const tree_node *n, long long p) : node(n), parent_id(p) {}
			};
			std::vector<DbFrame> stack;

			if (t.root(0) != nullptr) stack.push_back(DbFrame(t.root(0), 0));
			while (!stack.empty() && db_ok)
			{
				DbFrame f = stack.back();
				long long id;

				stack.pop_back();
				if (f.node == nullptr) continue;
				if (f.parent_id == 0)
					id = db.add_root(f.node->payload, f.node->label, f.node->type, f.node->property);
				else
					id = db.add_child(f.parent_id, f.node->payload, f.node->label,
						f.node->type, f.node->property);
				if (id <= 0)
				{
					db_ok = false;
					break;
				}
				if (f.node->value != 0) db.set_value(id, f.node->value);
				for (size_t c = f.node->sub_node_count(); c > 0; --c)
				{
					const tree_node *child = f.node->child(c - 1);

					if (child != nullptr) stack.push_back(DbFrame(child, id));
				}
			}
		}
		rep.add_ms("db_build_ms", ms_since(t0));
		check(db_ok && db.validate() && db.size() == (size_t)m, rep.name, "db build/validate");

		t0 = BenchClock::now();
		check(db.serialize_v2(text), rep.name, "db serialize_v2");
		rep.add_ms("db_serialize_ms", ms_since(t0));

		t0 = BenchClock::now();
		check(db2.deserialize_v2(text, &err, 1000000, &registry) && db2.size() == db.size() &&
			db2.validate(), rep.name, "db deserialize_v2");
		rep.add_ms("db_deserialize_ms", ms_since(t0));

		t0 = BenchClock::now();
		{
			bool same = true;
			std::string again;

			for (long long id = 1; id <= (long long)db.size(); ++id)
			{
				const tree_payload *a = db.payload_of(id);
				const tree_payload *b = db2.payload_of(id);

				if (a == nullptr || b == nullptr || !(*a == *b)) same = false;
			}
			check(same, rep.name, "db payload equality");
			check(db2.serialize_v2(again) && again == text, rep.name, "db reencode canonical");
		}
		rep.add_ms("db_verify_ms", ms_since(t0));
	}

	static bool parse_n(const char *text, long long &out)
	{
		unsigned long long value;
		char *end = nullptr;

		if (text == nullptr || text[0] == '\0') return false;
		for (const char *p = text; *p != '\0'; ++p)
		{
			if (*p < '0' || *p > '9') return false;
		}
		errno = 0;
		value = std::strtoull(text, &end, 10);
		if (errno == ERANGE || end == text || *end != '\0') return false;
		if (value < 1ULL || value > 1000000ULL) return false;
		out = (long long)value;
		return true;
	}

	static void print_usage(FILE *out)
	{
		std::fprintf(out,
			"usage: tree_bench [--n N] [--quick] [--verbose]\n"
			"  --n N      node count, 1..1000000 (default 50000)\n"
			"  --quick    set n=10000; a later --n overrides it\n"
			"  --verbose  print VERBOSE sub-timing lines\n");
	}
}

int main(int argc, char *argv[])
{
	long long n = 50000;
	bool verbose = false;
	BenchClock::time_point total_start;
	std::vector<long long> keys;
	std::vector<long long> meldable_values;

	for (int i = 1; i < argc; ++i)
	{
		std::string arg(argv[i]);

		if (arg == "--n")
		{
			long long value = 0;

			if (i + 1 >= argc)
			{
				std::fprintf(stderr, "tree_bench: --n requires a value\n");
				print_usage(stderr);
				return 2;
			}
			if (!parse_n(argv[i + 1], value))
			{
				std::fprintf(stderr,
					"tree_bench: invalid --n value '%s' (expected integer 1..1000000)\n",
					argv[i + 1]);
				print_usage(stderr);
				return 2;
			}
			n = value;
			++i;
		}
		else if (arg == "--quick")
		{
			n = 10000;
		}
		else if (arg == "--verbose")
		{
			verbose = true;
		}
		else
		{
			std::fprintf(stderr, "tree_bench: unknown argument '%s'\n", argv[i]);
			print_usage(stderr);
			return 2;
		}
	}

	g_verbose = verbose;
	total_start = BenchClock::now();
	verbose_line("tree_bench n=" + ll_str(n));
	make_permutation(n / 2, keys);
	make_random_values(n / 2, meldable_values);

	bench_ctree_chain_build(n);
	bench_ctree_star_build(n);
	bench_lca(n);
	bench_rmq(n);
	bench_hld(n);
	bench_tree_db(n);
	bench_codec(n);
	bench_lct(n);
	bench_centroid(n);
	bench_iso(n);
	bench_ordered_default<Ctree_bst>("ordered_bst", keys);
	bench_ordered_default<Ctree_avl>("ordered_avl", keys);
	bench_ordered_default<Ctree_rb>("ordered_rb", keys);
	bench_ordered_degree<Ctree_btree>("ordered_btree", keys, 3);
	bench_ordered_degree<Ctree_bplus>("ordered_bplus", keys, 3);
	bench_ordered_default<Ctree_treap>("ordered_treap", keys);
	bench_ordered_default<Ctree_splay>("ordered_splay", keys);
	bench_meldable<Ctree_heap>("meldable_heap", meldable_values);
	bench_meldable<Ctree_leftist>("meldable_leftist", meldable_values);
	bench_meldable<Ctree_skew>("meldable_skew", meldable_values);
	bench_misc(n);
	bench_payload_family(n);
	bench_payload_map(n);
	bench_template_map(n);
	bench_generic_payload_ops(n);
	bench_payload_codec_db(n);

	if (g_verbose)
	{
		double elapsed_ms = ms_since(total_start);

		std::printf("VERBOSE tree_bench total_elapsed_ms=%.3f\n", elapsed_ms);
	}
	std::printf("TREE_BENCH pass=%d fail=%d n=%lld total_ms=%.3f\n",
		g_pass, g_fail, n, ms_since(total_start));
	return g_fail == 0 ? 0 : 1;
}
