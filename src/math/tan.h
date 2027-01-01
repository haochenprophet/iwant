#ifndef TAN_H
#define TAN_H

#include "object/object.h"
#include <math.h>

namespace n_tan {
	class Ctan :public Object
	{
	public:
		Ctan();
		~Ctan();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Ctan); }
		static double tan_c(double x);

		static float tanf_c(float x);
		static long double tanl_c(long double x);
	};
}

using namespace n_tan;

#endif
