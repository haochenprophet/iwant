#ifndef MEMCMP_H
#define MEMCMP_H

#include "object/object.h"
#include <string.h>

namespace n_memcmp {
	class Cmemcmp :public Object
	{
	public:
		Cmemcmp();
		~Cmemcmp();
		int my_init(void *p=nullptr);
		static int memcmp_c(const void* s1, const void* s2, size_t n);
	};
}

using namespace n_memcmp;

#endif
