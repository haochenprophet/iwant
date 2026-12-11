// Behavioral validation for the extended algorithm package.
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <utility>

#include "sort.h"
#include "bits.h"
#include "number.h"
#include "statistics.h"
#include "string_alg.h"
#include "dp.h"
#include "graph.h"
#include "matrix.h"
#include "ml.h"

static int g_pass = 0;
static int g_fail = 0;

static void check(const char *name, bool ok)
{
	if (ok) { ++g_pass; printf("PASS  %s\n", name); }
	else { ++g_fail; printf("FAIL  %s\n", name); }
}

static bool nearly(double a, double b, double eps = 1e-9)
{
	return std::fabs(a - b) <= eps;
}

int main()
{
	// ---------- Csport / Csort ----------
	{
		const int expect[] = {0, 1, 2, 3, 4, 5, 8};
		const int n = 7;
		void (*algos[])(std::vector<int> &) = {
			Csort::insertion, Csort::selection, Csort::bubble, Csort::shell,
			Csort::quick, Csort::merge, Csort::heap
		};
		const char *names[] = {"insertion", "selection", "bubble", "shell",
			"quick", "merge", "heap"};
		bool all_ok = true;

		for (int i = 0; i < 7; ++i)
		{
			std::vector<int> a = {5, 1, 4, 2, 8, 0, 3};

			algos[i](a);
			if (a.size() != (size_t)n) { all_ok = false; continue; }
			for (int k = 0; k < n; ++k) if (a[k] != expect[k]) all_ok = false;
			check(names[i], all_ok);
			all_ok = true;
		}
		{
			std::vector<int> a = {5, 1, 4, 2, 8, 0, 3};

			Csort::counting(a, 8);
			check("counting", Csort::is_sorted(a) && a[0] == 0 && a[6] == 8);
		}
		check("is_sorted", Csort::is_sorted(std::vector<int>{1, 2, 3}));
		check("is_sorted empty", Csort::is_sorted(std::vector<int>()));
	}

	// ---------- Cbits ----------
	check("popcount", Cbits::popcount(11) == 3);
	check("parity", Cbits::parity(11) == 1 && Cbits::parity(12) == 0);
	check("reverse_bits", Cbits::reverse_bits(1) == (((uint64_t)1) << 63));
	check("lowest_set_bit", Cbits::lowest_set_bit(12) == 4);
	check("power_of_two", Cbits::is_power_of_two(64) && !Cbits::is_power_of_two(0));
	check("gray_code", Cbits::gray_code(7) == 4);
	check("next_power_of_two", Cbits::next_power_of_two(5) == 8);
	check("hamming_distance", Cbits::hamming_distance(5, 3) == 2);
	check("bit_mask", Cbits::bit_mask(3) == 7);

	// ---------- Cnumber ----------
	check("gcd", Cnumber::gcd(48, 18) == 6);
	check("lcm", Cnumber::lcm(12, 18) == 36);
	check("mod_pow", Cnumber::mod_pow(2, 10, 1000) == 24);
	check("is_prime", Cnumber::is_prime(97) && !Cnumber::is_prime(1));
	check("sieve", Cnumber::sieve(30).size() == 10);
	check("factorial", Cnumber::factorial(5) == 120);
	check("fibonacci", Cnumber::fibonacci(10) == 55);
	check("euler_phi", Cnumber::euler_phi(9) == 6);
	check("binom", Cnumber::binom(5, 2) == 10);
	check("digit_sum", Cnumber::digit_sum(-123) == 6);
	check("is_palindrome", Cnumber::is_palindrome(121) && !Cnumber::is_palindrome(-121));
	{
		std::vector<std::pair<long long, int>> f;

		Cnumber::prime_factors(60, f);
		check("prime_factors", f.size() == 3 && f[0].first == 2 && f[0].second == 2 &&
			f[2].first == 5);
	}

	// ---------- Cstatistics ----------
	{
		std::vector<double> v = {1, 2, 3, 4};

		check("mean", nearly(Cstatistics::mean(v), 2.5));
		check("median", nearly(Cstatistics::median(v), 2.5));
		check("variance", nearly(Cstatistics::variance(v), 1.25));
		check("stddev", nearly(Cstatistics::stddev(v), std::sqrt(1.25)));
		check("percentile", nearly(Cstatistics::percentile(v, 0.5), 2.5));
		check("minimum/maximum", Cstatistics::minimum(v) == 1 && Cstatistics::maximum(v) == 4);
		check("correlation", nearly(Cstatistics::correlation(v, v), 1.0));
		check("zscore", nearly(Cstatistics::zscore(3, v), (3 - 2.5) / std::sqrt(1.25)));
	}

	// ---------- Cstring_alg ----------
	check("kmp_find", Cstring_alg::kmp_find("hello world", "world") == 6);
	check("kmp_all", Cstring_alg::kmp_all("aaaa", "aa").size() == 3);
	check("rabin_karp", Cstring_alg::rabin_karp("hello", "ll") == 2);
	check("levenshtein", Cstring_alg::levenshtein("kitten", "sitting") == 3);
	check("lcs", Cstring_alg::longest_common_subsequence("ABCBDAB", "BDCABA").size() == 4);
	check("longest_common_substring", Cstring_alg::longest_common_substring("abcdef", "zabcf") == 3);
	check("string palindrome", Cstring_alg::is_palindrome("racecar"));
	check("anagram", Cstring_alg::is_anagram("listen", "silent"));
	check("hamming", Cstring_alg::hamming("abc", "adc") == 1);
	check("reverse_words", Cstring_alg::reverse_words("the sky is blue") == "blue is sky the");

	// ---------- Cdp ----------
	check("lis", Cdp::lis(std::vector<int>{10, 9, 2, 5, 3, 7, 101, 18}) == 4);
	check("knapsack01", Cdp::knapsack01(std::vector<int>{1, 3, 4, 5},
		std::vector<int>{1, 4, 5, 7}, 7) == 9);
	check("coin_change_min", Cdp::coin_change_min(std::vector<int>{1, 2, 5}, 11) == 3);
	check("count_ways", Cdp::count_ways(std::vector<int>{1, 2, 5}, 5) == 4);
	check("lcs_length", Cdp::lcs_length("ABCBDAB", "BDCABA") == 4);
	check("max_subarray", Cdp::max_subarray(std::vector<int>{-2, 1, -3, 4, -1, 2, 1, -5, 4}) == 6);
	check("climb_stairs", Cdp::climb_stairs(5) == 8);
	check("edit_distance", Cdp::edit_distance("kitten", "sitting") == 3);
	check("min_path_sum", Cdp::min_path_sum(std::vector<std::vector<int>>{{1, 3, 1}, {1, 5, 1}, {4, 2, 1}}) == 7);

	// ---------- Cgraph ----------
	{
		std::vector<std::vector<int>> adj(4);

		adj[0].push_back(1); adj[0].push_back(2);
		adj[1].push_back(2); adj[2].push_back(0); adj[2].push_back(3); adj[3].push_back(3);
		{
			std::vector<int> order;

			Cgraph::bfs(4, adj, 2, order);
			check("bfs", order.size() == 4 && order[0] == 2);
			order.clear();
			Cgraph::dfs(4, adj, 2, order);
			check("dfs", order.size() == 4 && order[0] == 2);
		}
		{
			std::vector<std::vector<std::pair<int, double>>> w(3);

			w[0].push_back(std::make_pair(1, 1.0));
			w[0].push_back(std::make_pair(2, 5.0));
			w[1].push_back(std::make_pair(2, 1.0));
			std::vector<double> dist;

			Cgraph::dijkstra(3, w, 0, dist);
			check("dijkstra", nearly(dist[2], 2.0));
		}
		{
			std::vector<std::vector<int>> dag(3);

			dag[0].push_back(1); dag[1].push_back(2);
			std::vector<int> order;

			check("topological_sort", Cgraph::topological_sort(3, dag, order) && order.size() == 3);
		}
		{
			std::vector<std::pair<int, int>> e;

			e.push_back(std::make_pair(0, 1)); e.push_back(std::make_pair(2, 3));
			check("count_components", Cgraph::count_components(4, e) == 2);
			check("has_cycle_undirected", !Cgraph::has_cycle_undirected(4, e));
		}
		{
			std::vector<Cgraph::GraphEdge> e;

			e.push_back(Cgraph::GraphEdge{0, 1, 1.0});
			e.push_back(Cgraph::GraphEdge{1, 2, 2.0});
			e.push_back(Cgraph::GraphEdge{0, 2, 5.0});
			check("kruskal_mst", nearly(Cgraph::kruskal_mst(3, e), 3.0));
		}
	}

	// ---------- Cmatrix ----------
	{
		Cmatrix::Matrix a;
		Cmatrix::Matrix i = Cmatrix::identity(2);
		Cmatrix::Matrix m;

		a.rows = 2; a.cols = 2;
		a.data = {{1, 2}, {3, 4}};
		m = Cmatrix::multiply(a, i);
		check("identity", i.rows == 2 && i.data[0][1] == 0 && i.data[1][1] == 1);
		check("multiply", m.data[0][1] == 2 && m.data[1][0] == 3);
		check("transpose", Cmatrix::transpose(a).data[0][1] == 3);
		check("determinant", nearly(Cmatrix::determinant(a), -2.0));
		check("trace", nearly(Cmatrix::trace(a), 5.0));
		check("power", nearly(Cmatrix::power(a, 2).data[0][0], 7.0));
		check("dot", nearly(Cmatrix::dot(std::vector<double>{1, 2, 3}, std::vector<double>{4, 5, 6}), 32.0));
		check("norm", nearly(Cmatrix::norm(std::vector<double>{3, 4}), 5.0));
	}

	// ---------- Cml ----------
	{
		check("sigmoid", nearly(Cml::sigmoid(0), 0.5));
		check("softmax", nearly(Cml::softmax_prob(std::vector<double>{1, 1}, 0), 0.5));
		check("entropy", nearly(Cml::entropy(std::vector<double>{0.5, 0.5}), std::log(2.0)));
		check("gini", nearly(Cml::gini(std::vector<double>{0.5, 0.5}), 0.5));
		check("euclidean", nearly(Cml::euclidean(Cml::MlPoint{0, 0}, Cml::MlPoint{3, 4}), 5.0));
		check("manhattan", nearly(Cml::manhattan(Cml::MlPoint{0, 0}, Cml::MlPoint{3, 4}), 7.0));
		check("cosine", nearly(Cml::cosine(std::vector<double>{1, 0}, std::vector<double>{1, 0}), 1.0));
		{
			std::vector<Cml::MlPoint> pts;
			std::vector<int> labels;

			pts.push_back(Cml::MlPoint{0, 0}); labels.push_back(1);
			pts.push_back(Cml::MlPoint{1, 1}); labels.push_back(1);
			pts.push_back(Cml::MlPoint{9, 9}); labels.push_back(2);
			pts.push_back(Cml::MlPoint{8, 8}); labels.push_back(2);
			check("knn", Cml::knn_classify(pts, labels, Cml::MlPoint{0.5, 0.5}, 2) == 1);
		}
		{
			std::vector<Cml::MlPoint> pts;

			pts.push_back(Cml::MlPoint{1, 2});
			pts.push_back(Cml::MlPoint{2, 4});
			pts.push_back(Cml::MlPoint{3, 6});
			check("linear_regression", nearly(Cml::linear_regression_slope(pts), 2.0) &&
				nearly(Cml::linear_regression_intercept(pts), 0.0));
		}
		{
			std::vector<double> centers;
			std::vector<int> labels;
			std::vector<double> values;

			values.push_back(1); values.push_back(1.2); values.push_back(5); values.push_back(5.2);
			Cml::kmeans_1d(values, 2, 20, centers, labels);
			check("kmeans_1d", centers.size() == 2 && labels.size() == 4);
		}
		{
			double w1 = 0.0, w2 = 0.0, b = 0.0;

			check("perceptron_step", Cml::perceptron_step(0, 0, 0, 1, 0, 1, 0.1, w1, w2, b) == 1);
		}
	}

	printf("ALGORITHM pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
