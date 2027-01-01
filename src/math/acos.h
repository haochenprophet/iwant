#ifndef ACOS_H
#define ACOS_H

#include "object/object.h"
#include <math.h>

namespace n_acos {
	class Cacos :public Object
	{
	public:
		Cacos();
		~Cacos();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cacos); }
		static double acos_c(double x);
		static float acosf_c(float x);
		static long double acosl_c(long double x);
	};
}

using namespace n_acos;

#endif
