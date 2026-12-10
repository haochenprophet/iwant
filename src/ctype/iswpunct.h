#ifndef ISWPUNCT_H
#define ISWPUNCT_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswpunct {
	class Ciswpunct :public Object
	{
	public:
		Ciswpunct();
		~Ciswpunct();
		int my_init(void *p=nullptr);
		static int iswpunct_c(wint_t wc);
	};
}

using namespace n_iswpunct;

#endif
