#ifndef WCTRANS_H
#define WCTRANS_H

#include "object/object.h"
#include <wctype.h>

namespace n_wctrans {
	class Cwctrans :public Object
	{
	public:
		Cwctrans();
		~Cwctrans();
		int my_init(void *p=nullptr);
		static wctrans_t wctrans_c(const char* property);
	};
}

using namespace n_wctrans;

#endif
