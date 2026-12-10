#ifndef PUTW_H
#define PUTW_H

#include "object/object.h"

namespace n_putw {
	class Cputw :public Object
	{
	public:
		Cputw();
		~Cputw();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cputw); }
		static int putw_c(int w, FILE* stream);
	};
}

using namespace n_putw;

#endif
