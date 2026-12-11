#include "number.h"

#include <climits>

namespace n_number {

static unsigned long long number_abs_u(long long n)
{
	if (n < 0) return 0ULL - (unsigned long long)n;
	return (unsigned long long)n;
}

//(a*b)%mod without overflowing 64 bits: double-and-add, mod < 2^63.
static unsigned long long number_mul_mod(unsigned long long a, unsigned long long b, unsigned long long mod)
{
	unsigned long long result = 0, addend = a % mod;

	while (b != 0)
	{
		if ((b & 1ULL) != 0)
		{
			result += addend;
			if (result >= mod) result -= mod;
		}
		addend <<= 1;
		if (addend >= mod) addend -= mod;
		b >>= 1;
	}
	return result;
}

Cnumber::Cnumber()
{
	this->my_init();
}

Cnumber::~Cnumber()
{
}

int Cnumber::my_init(void *p)
{
	(void)p;
	this->name = "Cnumber";
	this->alias = "number";
	return 0;
}

//greatest common divisor, always non-negative; gcd(0,0)==0
long long Cnumber::gcd(long long a, long long b)
{
	unsigned long long ua, ub, t;

	ua = number_abs_u(a);
	ub = number_abs_u(b);
	while (ub != 0)
	{
		t = ua % ub;
		ua = ub;
		ub = t;
	}
	if (ua > (unsigned long long)LLONG_MAX) return 0;//|LLONG_MIN| has no positive long long form
	return (long long)ua;
}

//least common multiple; a zero input returns 0, as does an overflow
long long Cnumber::lcm(long long a, long long b)
{
	long long g;
	unsigned long long ua, ub;

	if (a == 0 || b == 0) return 0;
	g = Cnumber::gcd(a, b);
	if (g <= 0) return 0;
	ua = number_abs_u(a) / (unsigned long long)g;
	ub = number_abs_u(b);
	if (ua > (unsigned long long)LLONG_MAX / ub) return 0;//overflow
	return (long long)(ua * ub);
}

//fast power: (base**exp)%mod in [0,mod); mod<=0 or exp<0 returns 0
long long Cnumber::mod_pow(long long base, long long exp, long long mod)
{
	unsigned long long m, b, e, result;

	if (mod <= 0 || exp < 0) return 0;
	m = (unsigned long long)mod;
	b = number_abs_u(base) % m;
	if (base < 0 && b != 0) b = m - b;//normalize a negative base into [0,mod)
	e = (unsigned long long)exp;
	result = 1 % m;
	while (e != 0)
	{
		if ((e & 1ULL) != 0) result = number_mul_mod(result, b, m);
		b = number_mul_mod(b, b, m);
		e >>= 1;
	}
	return (long long)result;
}

bool Cnumber::is_prime(long long n)
{
	long long p;

	if (n < 2) return false;
	if (n < 4) return true;//2 and 3
	if (n % 2 == 0 || n % 3 == 0) return false;
	for (p = 5; p <= n / p; p += 6)
	{
		if (n % p == 0 || n % (p + 2) == 0) return false;
	}
	return true;
}

std::vector<int> Cnumber::sieve(int n)
{
	static const int number_sieve_max = 10000000;//bound the memory one call may take
	std::vector<int> primes;
	std::vector<char> composite;
	int i, j;

	if (n < 2 || n > number_sieve_max) return primes;
	composite.assign((size_t)n + 1, 0);
	for (i = 2; i <= n / i; i++)
	{
		if (composite[(size_t)i] != 0) continue;
		for (j = i * i; j <= n; j += i) composite[(size_t)j] = 1;
	}
	for (i = 2; i <= n; i++)
	{
		if (composite[(size_t)i] == 0) primes.push_back(i);
	}
	return primes;
}

long long Cnumber::factorial(int n)
{
	long long result = 1;
	int i;

	if (n < 0 || n > 20) return -1;//20! is the last factorial that fits long long
	for (i = 2; i <= n; i++) result *= (long long)i;
	return result;
}

long long Cnumber::fibonacci(int n)
{
	long long prior = 0, current = 1, next;
	int i;

	if (n < 0 || n > 92) return -1;//fib(92) is the last value that fits long long
	if (n == 0) return 0;
	for (i = 1; i < n; i++)//stop at fib(n), never compute fib(n+1)
	{
		next = prior + current;
		prior = current;
		current = next;
	}
	return current;
}

long long Cnumber::euler_phi(long long n)
{
	long long result, p;

	if (n < 1) return 0;
	result = n;
	for (p = 2; p <= n / p; p += (p == 2) ? 1 : 2)
	{
		if (n % p != 0) continue;
		while (n % p == 0) n /= p;
		result -= result / p;
	}
	if (n > 1) result -= result / n;//the remaining n is a prime factor
	return result;
}

long long Cnumber::binom(int n, int k)
{
	long long prior, factor, divisor, g;
	int i;

	if (n < 0 || k < 0 || k > n) return 0;
	if (k > n - k) k = n - k;//C(n,k)==C(n,n-k), keeps the loop short
	prior = 1;
	for (i = 1; i <= k; i++)
	{
		factor = (long long)(n - k + i);
		divisor = (long long)i;
		g = Cnumber::gcd(factor, divisor);//cancel the denominator before multiplying
		factor /= g;
		divisor /= g;
		g = Cnumber::gcd(prior, divisor);//the rest of the denominator divides prior
		prior /= g;
		divisor /= g;
		if (prior > LLONG_MAX / factor) return 0;//would overflow long long
		prior *= factor;
	}
	return prior;
}

int Cnumber::digit_sum(long long n)
{
	unsigned long long u, sum = 0;

	u = number_abs_u(n);//a negative sign is not a digit
	while (u != 0)
	{
		sum += u % 10;
		u /= 10;
	}
	return (int)sum;
}

bool Cnumber::is_palindrome(long long n)
{
	unsigned long long u, reversed = 0;

	if (n < 0) return false;
	u = (unsigned long long)n;
	while (u != 0)
	{
		reversed = reversed * 10 + u % 10;
		u /= 10;
	}
	return reversed == (unsigned long long)n;
}

//out.clear() then fill (prime factor, exponent) in ascending factor order
void Cnumber::prime_factors(long long n, std::vector<std::pair<long long,int>>& out)
{
	long long p, value;
	int exponent;

	out.clear();
	if (n < 2) return;//0, 1 and negative numbers have no prime factorization
	value = n;
	exponent = 0;
	while (value % 2 == 0)
	{
		value /= 2;
		++exponent;
	}
	if (exponent > 0) out.push_back(std::make_pair(2LL, exponent));
	exponent = 0;
	while (value % 3 == 0)
	{
		value /= 3;
		++exponent;
	}
	if (exponent > 0) out.push_back(std::make_pair(3LL, exponent));
	for (p = 5; p <= value / p; p += 2)//after 2 and 3 every prime is an odd number
	{
		exponent = 0;
		while (value % p == 0)
		{
			value /= p;
			++exponent;
		}
		if (exponent > 0) out.push_back(std::make_pair(p, exponent));
	}
	if (value > 1) out.push_back(std::make_pair(value, 1));
}

}

#ifndef NUMBER_TEST
#define NUMBER_TEST 0//1
#endif

#if NUMBER_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
