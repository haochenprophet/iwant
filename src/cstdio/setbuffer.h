#ifndef SETBUFFER_H
#define SETBUFFER_H

#include "object/object.h"

namespace n_setbuffer {
	class Csetbuffer :public Object
	{
	public:
		Csetbuffer();
		~Csetbuffer();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Csetbuffer); }
		static void setbuffer_c(FILE* stream, char* buffer, size_t size);
	};
}

using namespace n_setbuffer;

#endif
