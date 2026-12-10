#ifndef WCSNCAT_H
#define WCSNCAT_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsncat {
	class Cwcsncat :public Object
	{
	public:
		Cwcsncat();
		~Cwcsncat();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsncat); }
		static wchar_t* wcsncat_c(wchar_t* dest, const wchar_t* src, size_t n);
	};
}

using namespace n_wcsncat;

#endif
