#ifndef ATAN2_H
#define ATAN2_H

#include "object/object.h"
#include <math.h>

namespace n_atan2 {
	class Catan2 :public Object
	{
	public:
		Catan2();
		~Catan2();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Catan2); }
		static double atan2_c(double y, double x);

		static float atan2f_c(float y, float x);
		static long double atan2l_c(long double y, long double x);
	};
}

using namespace n_atan2;

#endif
