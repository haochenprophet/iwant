#ifndef COSH_H
#define COSH_H

#include "object/object.h"
#include <math.h>

namespace n_cosh {
	class Ccosh :public Object
	{
	public:
		Ccosh();
		~Ccosh();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Ccosh); }
		static double cosh_c(double x);

		static float coshf_c(float x);
		static long double coshl_c(long double x);
	};
}

using namespace n_cosh;

#endif
