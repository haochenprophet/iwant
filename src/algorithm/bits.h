#ifndef ALGORITHM_BITS_H
#define ALGORITHM_BITS_H

#include "object/object.h"
#include <cstdint>

namespace n_algorithm_bits {
	class Cbits :public Object
	{
	public:
		Cbits();
		~Cbits();
		int my_init(void *p=nullptr);
		size_t my_size(){return sizeof(Cbits);}
		static int popcount(uint64_t x);
		static int parity(uint64_t x);
		static uint64_t reverse_bits(uint64_t x);
		static uint64_t lowest_set_bit(uint64_t x);
		static bool is_power_of_two(uint64_t x);
		static uint64_t gray_code(uint64_t x);
		static uint64_t next_power_of_two(uint64_t x);
		static int hamming_distance(uint64_t a, uint64_t b);
		static bool is_even(uint64_t x);
		static uint64_t bit_mask(int bits);
	};
}

using namespace n_algorithm_bits;

#endif
