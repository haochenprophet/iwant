#ifndef ASPRINTF_H
#define ASPRINTF_H

#include "object/object.h"

namespace n_asprintf {
	class Casprintf :public Object
	{
	public:
		Casprintf();
		~Casprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Casprintf); }
		static int asprintf_c(char** strp, const char* format, ...);
	};
}

using namespace n_asprintf;

#endif
