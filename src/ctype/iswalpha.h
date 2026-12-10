#ifndef ISWALPHA_H
#define ISWALPHA_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswalpha {
	class Ciswalpha :public Object
	{
	public:
		Ciswalpha();
		~Ciswalpha();
		int my_init(void *p=nullptr);
		static int iswalpha_c(wint_t wc);
	};
}

using namespace n_iswalpha;

#endif
