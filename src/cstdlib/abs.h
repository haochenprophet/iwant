#ifndef ABS_H
#define ABS_H

#include "object/object.h"
#include <stdlib.h>

namespace n_abs {
	class Cabs :public Object
	{
	public:
		Cabs();
		~Cabs();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cabs); }
		static int abs_c(int n);
	};
}

using namespace n_abs;

#endif
