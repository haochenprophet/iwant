#ifndef POW_H
#define POW_H

#include "object/object.h"
#include <math.h>

namespace n_pow {
	class Cpow :public Object
	{
	public:
		Cpow();
		~Cpow();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cpow); }
		static double pow_c(double base, double exponent);

		static float powf_c(float base, float exponent);
		static long double powl_c(long double base, long double exponent);
	};
}

using namespace n_pow;

#endif
