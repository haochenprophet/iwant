#ifndef ISWBLANK_H
#define ISWBLANK_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswblank {
	class Ciswblank :public Object
	{
	public:
		Ciswblank();
		~Ciswblank();
		int my_init(void *p=nullptr);
		static int iswblank_c(wint_t wc);
	};
}

using namespace n_iswblank;

#endif
