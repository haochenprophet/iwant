#ifndef FTRYLOCKFILE_H
#define FTRYLOCKFILE_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_ftrylockfile {
	class Cftrylockfile :public Object
	{
	public:
		Cftrylockfile();
		~Cftrylockfile();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cftrylockfile); }
		static int ftrylockfile_c(FILE* stream);
	};
}

using namespace n_ftrylockfile;

#endif
