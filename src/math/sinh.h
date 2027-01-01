#ifndef SINH_H
#define SINH_H

#include "object/object.h"
#include <math.h>

namespace n_sinh {
	class Csinh :public Object
	{
	public:
		Csinh();
		~Csinh();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Csinh); }
		static double sinh_c(double x);

		static float sinhf_c(float x);
		static long double sinhl_c(long double x);
	};
}

using namespace n_sinh;

#endif
