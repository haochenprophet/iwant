#ifndef SETLINEBUF_H
#define SETLINEBUF_H

#include "object/object.h"

namespace n_setlinebuf {
	class Csetlinebuf :public Object
	{
	public:
		Csetlinebuf();
		~Csetlinebuf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Csetlinebuf); }
		static void setlinebuf_c(FILE* stream);
	};
}

using namespace n_setlinebuf;

#endif
