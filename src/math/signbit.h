#ifndef SIGNBIT_H
#define SIGNBIT_H

#include "object/object.h"
#include <math.h>

namespace n_signbit {
	class Csignbit :public Object
	{
	public:
		Csignbit();
		~Csignbit();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Csignbit); }
		static int signbit_c(float x);
		static int signbit_c(double x);
		static int signbit_c(long double x);
	};
}

using namespace n_signbit;

#endif
