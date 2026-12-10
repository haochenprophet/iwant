#ifndef VASPRINTF_H
#define VASPRINTF_H

#include "object/object.h"

namespace n_vasprintf {
	class Cvasprintf :public Object
	{
	public:
		Cvasprintf();
		~Cvasprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvasprintf); }
		static int vasprintf_c(char** strp, const char* format, va_list arg);
	};
}

using namespace n_vasprintf;

#endif
