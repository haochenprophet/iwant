#ifndef STRCPY_H
#define STRCPY_H

#include "object/object.h"
#include <string.h>

namespace n_strcpy {
	class Cstrcpy :public Object
	{
	public:
		Cstrcpy();
		~Cstrcpy();
		int my_init(void *p=nullptr);
		static char* strcpy_c(char* dest, const char* src);
	};
}

using namespace n_strcpy;

#endif
