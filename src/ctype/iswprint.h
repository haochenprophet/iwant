#ifndef ISWPRINT_H
#define ISWPRINT_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswprint {
	class Ciswprint :public Object
	{
	public:
		Ciswprint();
		~Ciswprint();
		int my_init(void *p=nullptr);
		static int iswprint_c(wint_t wc);
	};
}

using namespace n_iswprint;

#endif
