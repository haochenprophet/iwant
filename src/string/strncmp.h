#ifndef STRNCMP_H
#define STRNCMP_H

#include "object/object.h"
#include <string.h>

namespace n_strncmp {
	class Cstrncmp :public Object
	{
	public:
		Cstrncmp();
		~Cstrncmp();
		int my_init(void *p=nullptr);
		static int strncmp_c(const char* s1, const char* s2, size_t n);
	};
}

using namespace n_strncmp;

#endif
