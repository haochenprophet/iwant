#ifndef LDEXP_H
#define LDEXP_H

#include "object/object.h"
#include <math.h>

namespace n_ldexp {
	class Cldexp :public Object
	{
	public:
		Cldexp();
		~Cldexp();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cldexp); }
		static double ldexp_c(double x, int exp);

		static float ldexpf_c(float x, int exp);
		static long double ldexpl_c(long double x, int exp);
	};
}

using namespace n_ldexp;

#endif
