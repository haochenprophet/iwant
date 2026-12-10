#ifndef STRERROR_H
#define STRERROR_H

#include "object/object.h"
#include <string.h>

namespace n_strerror {
	class Cstrerror :public Object
	{
	public:
		Cstrerror();
		~Cstrerror();
		int my_init(void *p=nullptr);
		static char* strerror_c(int errnum);
	};
}

using namespace n_strerror;

#endif
