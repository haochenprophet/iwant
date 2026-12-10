#ifndef ISPRINT_H
#define ISPRINT_H

#include "object/object.h"
#include <ctype.h>

namespace n_isprint {
	class Cisprint :public Object
	{
	public:
		Cisprint();
		~Cisprint();
		int my_init(void *p=nullptr);
		static int isprint_c(int ch);
	};
}

using namespace n_isprint;

#endif
