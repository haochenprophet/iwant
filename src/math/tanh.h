#ifndef TANH_H
#define TANH_H

#include "object/object.h"
#include <math.h>

namespace n_tanh {
	class Ctanh :public Object
	{
	public:
		Ctanh();
		~Ctanh();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Ctanh); }
		static double tanh_c(double x);

		static float tanhf_c(float x);
		static long double tanhl_c(long double x);
	};
}

using namespace n_tanh;

#endif
