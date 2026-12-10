#ifndef WCSLEN_H
#define WCSLEN_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcslen {
	class Cwcslen :public Object
	{
	public:
		Cwcslen();
		~Cwcslen();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcslen); }
		static size_t wcslen_c(const wchar_t* s);
	};
}

using namespace n_wcslen;

#endif
