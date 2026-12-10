#ifndef MEMCPY_H
#define MEMCPY_H

#include "object/object.h"
#include <string.h>

namespace n_memcpy {
	class Cmemcpy :public Object
	{
	public:
		Cmemcpy();
		~Cmemcpy();
		int my_init(void *p=nullptr);
		static void* memcpy_c(void* dest, const void* src, size_t n);
	};
}

using namespace n_memcpy;

#endif
