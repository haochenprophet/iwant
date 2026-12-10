#ifndef ISWSPACE_H
#define ISWSPACE_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswspace {
	class Ciswspace :public Object
	{
	public:
		Ciswspace();
		~Ciswspace();
		int my_init(void *p=nullptr);
		static int iswspace_c(wint_t wc);
	};
}

using namespace n_iswspace;

#endif
