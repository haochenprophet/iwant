#ifndef WCTYPE_H
#define WCTYPE_H

#include "object/object.h"
#include <wctype.h>

namespace n_wctype {
	class Cwctype :public Object
	{
	public:
		Cwctype();
		~Cwctype();
		int my_init(void *p=nullptr);
		static wctype_t wctype_c(const char* property);
	};
}

using namespace n_wctype;

#endif
