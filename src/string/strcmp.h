#ifndef STRCMP_H
#define STRCMP_H

#include "object/object.h"
#include <string.h>

namespace n_strcmp {
	class Cstrcmp :public Object
	{
	public:
		Cstrcmp();
		~Cstrcmp();
		int my_init(void *p=nullptr);
		static int strcmp_c(const char* s1, const char* s2);
	};
}

using namespace n_strcmp;

#endif
