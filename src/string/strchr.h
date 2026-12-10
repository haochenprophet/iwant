#ifndef STRCHR_H
#define STRCHR_H

#include "object/object.h"
#include <string.h>

namespace n_strchr {
	class Cstrchr :public Object
	{
	public:
		Cstrchr();
		~Cstrchr();
		int my_init(void *p=nullptr);
		static char* strchr_c(const char* s, int c);
	};
}

using namespace n_strchr;

#endif
