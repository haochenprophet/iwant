#ifndef STRNCAT_H
#define STRNCAT_H

#include "object/object.h"
#include <string.h>

namespace n_strncat {
	class Cstrncat :public Object
	{
	public:
		Cstrncat();
		~Cstrncat();
		int my_init(void *p=nullptr);
		static char* strncat_c(char* dest, const char* src, size_t n);
	};
}

using namespace n_strncat;

#endif
