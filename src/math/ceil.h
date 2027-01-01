#ifndef CEIL_H
#define CEIL_H

#include "object/object.h"
#include <math.h>

namespace n_ceil {
	class Cceil :public Object
	{
	public:
		Cceil();
		~Cceil();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cceil); }
		static double ceil_c(double x);
		static float ceilf_c(float x);
		static long double ceill_c(long double x);
	};
}

using namespace n_ceil;

#endif
