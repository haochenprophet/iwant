#ifndef GETWCHAR_H
#define GETWCHAR_H

#include "object/object.h"
#include <wchar.h>

namespace n_getwchar {
	class Cgetwchar :public Object
	{
	public:
		Cgetwchar();
		~Cgetwchar();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cgetwchar); }
		static wint_t getwchar_c(void);
	};
}

using namespace n_getwchar;

#endif
