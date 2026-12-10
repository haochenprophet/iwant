#ifndef ISALNUM_H
#define ISALNUM_H

#include "object/object.h"
#include <ctype.h>

namespace n_isalnum {
	class Cisalnum :public Object
	{
	public:
		Cisalnum();
		~Cisalnum();
		int my_init(void *p=nullptr);
		static int isalnum_c(int ch);
	};
}

using namespace n_isalnum;

#endif
