#ifndef SIN_H
#define SIN_H

#include "object/object.h"
#include <math.h>

namespace n_sin {
	class Csin :public Object
	{
	public:
		Csin();
		~Csin();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Csin); }
		static double sin_c(double x);

		static float sinf_c(float x);
		static long double sinl_c(long double x);
	};
}

using namespace n_sin;

#endif
