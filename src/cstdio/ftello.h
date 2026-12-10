#ifndef FTELLO_H
#define FTELLO_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_ftello {
	class Cftello :public Object
	{
	public:
		Cftello();
		~Cftello();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cftello); }
		static long long ftello_c(FILE* stream);
	};
}

using namespace n_ftello;

#endif
