#ifndef NUMBER_H
#define NUMBER_H

#include <stddef.h>
#include <utility>
#include <vector>

#include "object/object.h"

namespace n_number {
	class Cnumber :public Object
	{
	public:
		Cnumber();
		~Cnumber();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Cnumber); }
	public:
		static long long gcd(long long a, long long b);
		static long long lcm(long long a, long long b);
		static long long mod_pow(long long base, long long exp, long long mod);
		static bool is_prime(long long n);
		static std::vector<int> sieve(int n);
		static long long factorial(int n);
		static long long fibonacci(int n);
		static long long euler_phi(long long n);
		static long long binom(int n, int k);
		static int digit_sum(long long n);
		static bool is_palindrome(long long n);
		static void prime_factors(long long n, std::vector<std::pair<long long,int>>& out);
	};
}

using namespace n_number;

#endif
