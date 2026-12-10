#ifndef GETWC_H
#define GETWC_H

#include "object/object.h"
#include <wchar.h>

namespace n_getwc {
	class Cgetwc :public Object
	{
	public:
		Cgetwc();
		~Cgetwc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cgetwc); }
		static wint_t getwc_c(FILE* stream);
	};
}

using namespace n_getwc;

#endif
