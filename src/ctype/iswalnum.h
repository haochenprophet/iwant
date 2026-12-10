#ifndef ISWALNUM_H
#define ISWALNUM_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswalnum {
	class Ciswalnum :public Object
	{
	public:
		Ciswalnum();
		~Ciswalnum();
		int my_init(void *p=nullptr);
		static int iswalnum_c(wint_t wc);
	};
}

using namespace n_iswalnum;

#endif
