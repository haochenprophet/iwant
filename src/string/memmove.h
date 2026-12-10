#ifndef MEMMOVE_H
#define MEMMOVE_H

#include "object/object.h"
#include <string.h>

namespace n_memmove {
	class Cmemmove :public Object
	{
	public:
		Cmemmove();
		~Cmemmove();
		int my_init(void *p=nullptr);
		static void* memmove_c(void* dest, const void* src, size_t n);
	};
}

using namespace n_memmove;

#endif
