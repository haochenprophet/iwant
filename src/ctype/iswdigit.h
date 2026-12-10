#ifndef ISWDIGIT_H
#define ISWDIGIT_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswdigit {
	class Ciswdigit :public Object
	{
	public:
		Ciswdigit();
		~Ciswdigit();
		int my_init(void *p=nullptr);
		static int iswdigit_c(wint_t wc);
	};
}

using namespace n_iswdigit;

#endif
