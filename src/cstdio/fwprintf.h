#ifndef FWPRINTF_H
#define FWPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_fwprintf {
	class Cfwprintf :public Object
	{
	public:
		Cfwprintf();
		~Cfwprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfwprintf); }
		static int fwprintf_c(FILE* stream, const wchar_t* format, ...);
	};
}

using namespace n_fwprintf;

#endif
