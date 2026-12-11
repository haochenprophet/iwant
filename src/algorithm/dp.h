#ifndef DP_H
#define DP_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_dp {
	class Cdp :public Object
	{
	public:
		Cdp();
		int my_init(void *p=nullptr);
	public:
		static int lis(const std::vector<int>& a);//longest strictly increasing subsequence length, 0 for empty
		static int knapsack01(const std::vector<int>& weights, const std::vector<int>& values, int capacity);//max value, 0 for empty/invalid
		static int coin_change_min(const std::vector<int>& coins, int amount);//min coin count, -1 if unreachable/invalid
		static long long count_ways(const std::vector<int>& coins, int amount);//combination count, order ignore, 0 if invalid
		static int lcs_length(const std::string& a, const std::string& b);//longest common subsequence length, 0 for empty
		static int max_subarray(const std::vector<int>& a);//Kadane, 0 for empty
		static int climb_stairs(int n);//0 if n<0, ways(0)=1
		static int edit_distance(const std::string& a, const std::string& b);//Levenshtein distance
		static int min_path_sum(const std::vector<std::vector<int>>& grid);//0 for empty/invalid grid
	};
}

using namespace n_dp;

#endif
