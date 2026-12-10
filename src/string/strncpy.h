#ifndef STRNCPY_H
#define STRNCPY_H

#include "object/object.h"
#include <string.h>

namespace n_strncpy {
	class Cstrncpy :public Object
	{
	public:
		Cstrncpy();
		~Cstrncpy();
		int my_init(void *p=nullptr);
		static char* strncpy_c(char* dest, const char* src, size_t n);
	};
}

using namespace n_strncpy;

#endif
