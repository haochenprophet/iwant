#include "bits.h"

int Cbits::my_init(void *p)
{
	this->name = "Cbits";
	this->alias = "bits";
	return 0;
}

Cbits::Cbits()
{
	this->my_init();
}

Cbits::~Cbits()
{
}

int Cbits::popcount(uint64_t x)
{
	int count = 0;

	while (x)
	{
		x &= x - 1;//clear the lowest set bit
		count++;
	}
	return count;
}

int Cbits::parity(uint64_t x)
{
	return Cbits::popcount(x) & 1;
}

uint64_t Cbits::reverse_bits(uint64_t x)
{
	uint64_t result = 0;
	int i;

	for (i = 0; i < 64; i++)
	{
		result = (result << 1) | (x & 1);
		x >>= 1;
	}
	return result;
}

uint64_t Cbits::lowest_set_bit(uint64_t x)
{
	return x & (~x + 1);//x & -x ,0 returns 0
}

bool Cbits::is_power_of_two(uint64_t x)
{
	return x != 0 && (x & (x - 1)) == 0;
}

uint64_t Cbits::gray_code(uint64_t x)
{
	return x ^ (x >> 1);
}

uint64_t Cbits::next_power_of_two(uint64_t x)
{
	uint64_t power = 1;

	if (x == 0) return 1;
	while (power < x)
	{
		if (power > (UINT64_MAX >> 1)) return 0;//overflow
		power <<= 1;
	}
	return power;
}

int Cbits::hamming_distance(uint64_t a, uint64_t b)
{
	return Cbits::popcount(a ^ b);
}

bool Cbits::is_even(uint64_t x)
{
	return (x & 1) == 0;
}

uint64_t Cbits::bit_mask(int bits)
{
	if (bits < 0 || bits > 64) return 0;//out of range
	if (bits == 0) return 0;
	if (bits == 64) return ~(uint64_t)0;//all 64 bits
	return ((uint64_t)1 << bits) - 1;
}

#ifndef BITS_TEST
#define BITS_TEST 0//1
#endif

#if BITS_TEST
#include "all/all_h_include.h"
int main(int argc,char*argv[]){ WHERE_I; return 0; }
#endif
