#ifndef WCSCAT_H
#define WCSCAT_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcscat {
	class Cwcscat :public Object
	{
	public:
		Cwcscat();
		~Cwcscat();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcscat); }
		static wchar_t* wcscat_c(wchar_t* dest, const wchar_t* src);
	};
}

using namespace n_wcscat;

#endif
