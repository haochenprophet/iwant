#ifndef TOWUPPER_H
#define TOWUPPER_H

#include "object/object.h"
#include <wctype.h>

namespace n_towupper {
	class Ctowupper :public Object
	{
	public:
		Ctowupper();
		~Ctowupper();
		int my_init(void *p=nullptr);
		static wint_t towupper_c(wint_t wc);
	};
}

using namespace n_towupper;

#endif
