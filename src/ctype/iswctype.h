#ifndef ISWCTYPE_H
#define ISWCTYPE_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswctype {
	class Ciswctype :public Object
	{
	public:
		Ciswctype();
		~Ciswctype();
		int my_init(void *p=nullptr);
		static int iswctype_c(wint_t wc, wctype_t desc);
	};
}

using namespace n_iswctype;

#endif
