#ifndef ISWXDIGIT_H
#define ISWXDIGIT_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswxdigit {
	class Ciswxdigit :public Object
	{
	public:
		Ciswxdigit();
		~Ciswxdigit();
		int my_init(void *p=nullptr);
		static int iswxdigit_c(wint_t wc);
	};
}

using namespace n_iswxdigit;

#endif
