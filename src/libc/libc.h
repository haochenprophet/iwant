#ifndef LIBC_H
#define LIBC_H

#include "object/object.h"
#include "libc_registry.h"

namespace n_libc {
	class Clibc :public Object
	{
	public:
		Clibc();
		~Clibc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Clibc); }
	};
}

using namespace n_libc;

#endif
