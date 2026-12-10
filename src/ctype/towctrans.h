#ifndef TOWCTRANS_H
#define TOWCTRANS_H

#include "object/object.h"
#include <wctype.h>

namespace n_towctrans {
	class Ctowctrans :public Object
	{
	public:
		Ctowctrans();
		~Ctowctrans();
		int my_init(void *p=nullptr);
		static wint_t towctrans_c(wint_t wc, wctrans_t desc);
	};
}

using namespace n_towctrans;

#endif
