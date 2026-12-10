#ifndef ISWCNTRL_H
#define ISWCNTRL_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswcntrl {
	class Ciswcntrl :public Object
	{
	public:
		Ciswcntrl();
		~Ciswcntrl();
		int my_init(void *p=nullptr);
		static int iswcntrl_c(wint_t wc);
	};
}

using namespace n_iswcntrl;

#endif
