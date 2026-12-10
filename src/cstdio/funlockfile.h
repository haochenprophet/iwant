#ifndef FUNLOCKFILE_H
#define FUNLOCKFILE_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_funlockfile {
	class Cfunlockfile :public Object
	{
	public:
		Cfunlockfile();
		~Cfunlockfile();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfunlockfile); }
		static void funlockfile_c(FILE* stream);
	};
}

using namespace n_funlockfile;

#endif
