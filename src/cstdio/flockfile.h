#ifndef FLOCKFILE_H
#define FLOCKFILE_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_flockfile {
	class Cflockfile :public Object
	{
	public:
		Cflockfile();
		~Cflockfile();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cflockfile); }
		static void flockfile_c(FILE* stream);
	};
}

using namespace n_flockfile;

#endif
