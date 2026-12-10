#ifndef STRXFRM_H
#define STRXFRM_H

#include "object/object.h"
#include <string.h>

namespace n_strxfrm {
	class Cstrxfrm :public Object
	{
	public:
		Cstrxfrm();
		~Cstrxfrm();
		int my_init(void *p=nullptr);
		static size_t strxfrm_c(char* dest, const char* src, size_t n);
	};
}

using namespace n_strxfrm;

#endif
