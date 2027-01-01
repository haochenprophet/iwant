#ifndef LOG10_H
#define LOG10_H

#include "object/object.h"
#include <math.h>

namespace n_log10 {
	class Clog10 :public Object
	{
	public:
		Clog10();
		~Clog10();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Clog10); }
		static double log10_c(double x);

		static float log10f_c(float x);
		static long double log10l_c(long double x);
	};
}

using namespace n_log10;

#endif
