#ifndef FDOPEN_H
#define FDOPEN_H

#include "object/object.h"

namespace n_fdopen {
	class Cfdopen :public Object
	{
	public:
		Cfdopen();
		~Cfdopen();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfdopen); }
		static FILE* fdopen_c(int fd, const char* mode);
	};
}

using namespace n_fdopen;

#endif
