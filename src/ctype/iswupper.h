#ifndef ISWUPPER_H
#define ISWUPPER_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswupper {
	class Ciswupper :public Object
	{
	public:
		Ciswupper();
		~Ciswupper();
		int my_init(void *p=nullptr);
		static int iswupper_c(wint_t wc);
	};
}

using namespace n_iswupper;

#endif
