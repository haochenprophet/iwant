#ifndef FABS_H_
#define FABS_H_

#include "object/object.h"
#include <math.h>

namespace n_fabs {
	class Cfabs :public Object
	{
	public:
		Cfabs();
		~Cfabs();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfabs); }
		static double fabs_c(double x);
		static float fabsf_c(float x);
		static long double fabsl_c(long double x);
	};
}

using namespace n_fabs;

#endif
