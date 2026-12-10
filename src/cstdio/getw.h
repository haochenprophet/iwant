#ifndef GETW_H
#define GETW_H

#include "object/object.h"

namespace n_getw {
	class Cgetw :public Object
	{
	public:
		Cgetw();
		~Cgetw();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cgetw); }
		static int getw_c(FILE* stream);
	};
}

using namespace n_getw;

#endif
