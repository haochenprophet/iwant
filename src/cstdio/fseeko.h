#ifndef FSEEKO_H
#define FSEEKO_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_fseeko {
	class Cfseeko :public Object
	{
	public:
		Cfseeko();
		~Cfseeko();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfseeko); }
		static int fseeko_c(FILE* stream, long long offset, int whence);
	};
}

using namespace n_fseeko;

#endif
