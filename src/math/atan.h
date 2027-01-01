#ifndef ATAN_H
#define ATAN_H

#include "object/object.h"
#include <math.h>

namespace n_atan {
	class Catan :public Object
	{
	public:
		Catan();
		~Catan();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Catan); }
		static double atan_c(double x);

		static float atanf_c(float x);
		static long double atanl_c(long double x);
	};
}

using namespace n_atan;

#endif
