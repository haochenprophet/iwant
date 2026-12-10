#ifndef FILENO_H
#define FILENO_H

#include "object/object.h"

namespace n_fileno {
	class Cfileno :public Object
	{
	public:
		Cfileno();
		~Cfileno();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfileno); }
		static int fileno_c(FILE* stream);
	};
}

using namespace n_fileno;

#endif
