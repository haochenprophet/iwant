#ifndef FGETWC_H
#define FGETWC_H

#include "object/object.h"
#include <wchar.h>

namespace n_fgetwc {
	class Cfgetwc :public Object
	{
	public:
		Cfgetwc();
		~Cfgetwc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfgetwc); }
		static wint_t fgetwc_c(FILE* stream);
	};
}

using namespace n_fgetwc;

#endif
