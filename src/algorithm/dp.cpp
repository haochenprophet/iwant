#include "dp.h"
#include <algorithm>
#include <climits>

int Cdp::my_init(void *p)
{
	this->name = "Cdp";
	this->alias = "dp";
	return 0;
}

Cdp::Cdp()
{
	this->my_init();
}

int Cdp::lis(const std::vector<int>& a)
{
	std::vector<int> tails;
	std::size_t i;

	for (i = 0; i < a.size(); i++)
	{
		std::vector<int>::iterator it = std::lower_bound(tails.begin(), tails.end(), a[i]);

		if (it == tails.end()) tails.push_back(a[i]);
		else *it = a[i];//strictly increasing: an equal value does not extend the length
	}
	return static_cast<int>(tails.size());
}

int Cdp::knapsack01(const std::vector<int>& weights, const std::vector<int>& values, int capacity)
{
	long long sum = 0;
	std::size_t i;
	int limit, w;
	std::vector<int> dp;

	if (capacity < 0 || weights.size() != values.size() || weights.empty()) return 0;//invalid input
	for (i = 0; i < weights.size(); i++)
	{
		if (weights[i] < 0 || values[i] < 0) return 0;//invalid item
		sum += weights[i];
	}
	limit = (sum < capacity) ? static_cast<int>(sum) : capacity;
	dp.assign(static_cast<std::size_t>(limit) + 1, 0);
	for (i = 0; i < weights.size(); i++)
	{
		for (w = limit; w >= weights[i]; w--)
		{
			int candidate = dp[static_cast<std::size_t>(w - weights[i])] + values[i];

			if (candidate > dp[static_cast<std::size_t>(w)]) dp[static_cast<std::size_t>(w)] = candidate;
		}
	}
	return dp[static_cast<std::size_t>(limit)];
}

int Cdp::coin_change_min(const std::vector<int>& coins, int amount)
{
	std::size_t i;
	int v;
	std::vector<int> dp;

	if (amount < 0) return -1;//invalid amount
	dp.assign(static_cast<std::size_t>(amount) + 1, INT_MAX);//INT_MAX: unreachable
	dp[0] = 0;
	for (i = 0; i < coins.size(); i++)
	{
		if (coins[i] <= 0) continue;//invalid coin
		for (v = coins[i]; v <= amount; v++)
		{
			int prev = dp[static_cast<std::size_t>(v - coins[i])];

			if (prev != INT_MAX && prev + 1 < dp[static_cast<std::size_t>(v)])
				dp[static_cast<std::size_t>(v)] = prev + 1;
		}
	}
	return (dp[static_cast<std::size_t>(amount)] == INT_MAX) ? -1 : dp[static_cast<std::size_t>(amount)];
}

long long Cdp::count_ways(const std::vector<int>& coins, int amount)
{
	std::size_t i;
	int v;
	std::vector<long long> dp;

	if (amount < 0) return 0;//invalid amount
	dp.assign(static_cast<std::size_t>(amount) + 1, 0);
	dp[0] = 1;//one way: use no coin
	for (i = 0; i < coins.size(); i++)
	{
		if (coins[i] <= 0) continue;//invalid coin
		for (v = coins[i]; v <= amount; v++)
			dp[static_cast<std::size_t>(v)] += dp[static_cast<std::size_t>(v - coins[i])];
	}
	return dp[static_cast<std::size_t>(amount)];
}

int Cdp::lcs_length(const std::string& a, const std::string& b)
{
	std::size_t i, j, n = a.size(), m = b.size();
	std::vector<int> prev(m + 1, 0), cur(m + 1, 0);

	for (i = 1; i <= n; i++)
	{
		for (j = 1; j <= m; j++)
			cur[j] = (a[i - 1] == b[j - 1]) ? prev[j - 1] + 1 : std::max(prev[j], cur[j - 1]);
		prev.swap(cur);
	}
	return prev[m];
}

int Cdp::max_subarray(const std::vector<int>& a)
{
	std::size_t i;
	int best, current;

	if (a.empty()) return 0;
	best = a[0];
	current = a[0];
	for (i = 1; i < a.size(); i++)
	{
		current = (current > 0) ? current + a[i] : a[i];
		if (current > best) best = current;
	}
	return best;
}

int Cdp::climb_stairs(int n)
{
	long long a, b;
	int i;

	if (n < 0) return 0;//invalid step count
	if (n <= 1) return 1;//ways(0) = ways(1) = 1
	a = 1;//ways(0)
	b = 1;//ways(1)
	for (i = 2; i <= n; i++)
	{
		long long c = a + b;

		if (c > INT_MAX) return INT_MAX;//does not fit int, saturate
		a = b;
		b = c;
	}
	return static_cast<int>(b);
}

int Cdp::edit_distance(const std::string& a, const std::string& b)
{
	std::size_t i, j, n = a.size(), m = b.size();
	std::vector<int> prev(m + 1), cur(m + 1);

	for (j = 0; j <= m; j++) prev[j] = static_cast<int>(j);
	for (i = 1; i <= n; i++)
	{
		cur[0] = static_cast<int>(i);
		for (j = 1; j <= m; j++)
		{
			int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;

			cur[j] = std::min(prev[j - 1] + cost, std::min(prev[j], cur[j - 1]) + 1);
		}
		prev.swap(cur);
	}
	return prev[m];
}

int Cdp::min_path_sum(const std::vector<std::vector<int>>& grid)
{
	std::size_t r, c, rows = grid.size(), cols;
	std::vector<int> dp;

	if (rows == 0 || grid[0].empty()) return 0;//empty grid
	cols = grid[0].size();
	dp.assign(cols, 0);
	for (r = 0; r < rows; r++)
	{
		if (grid[r].size() != cols) return 0;//invalid: ragged grid
		for (c = 0; c < cols; c++)
		{
			if (r == 0 && c == 0) dp[c] = grid[r][c];
			else if (r == 0) dp[c] = dp[c - 1] + grid[r][c];
			else if (c == 0) dp[c] += grid[r][c];
			else dp[c] = std::min(dp[c - 1], dp[c]) + grid[r][c];
		}
	}
	return dp[cols - 1];
}

#ifndef DP_TEST
#define DP_TEST 0//1
#endif

#if DP_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
