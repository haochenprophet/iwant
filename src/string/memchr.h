#ifndef MEMCHR_H
#define MEMCHR_H

#include "object/object.h"
#include <string.h>

namespace n_memchr {
	class Cmemchr :public Object
	{
	public:
		Cmemchr();
		~Cmemchr();
		int my_init(void *p=nullptr);
		static void* memchr_c(const void* s, int c, size_t n);
	};
}

using namespace n_memchr;

#endif
