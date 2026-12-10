#ifndef MEMSET_H
#define MEMSET_H

#include "object/object.h"
#include <string.h>

namespace n_memset {
	class Cmemset :public Object
	{
	public:
		Cmemset();
		~Cmemset();
		int my_init(void *p=nullptr);
		static void* memset_c(void* s, int c, size_t n);
	};
}

using namespace n_memset;

#endif
