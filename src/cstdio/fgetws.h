#ifndef FGETWS_H
#define FGETWS_H

#include "object/object.h"
#include <wchar.h>

namespace n_fgetws {
	class Cfgetws :public Object
	{
	public:
		Cfgetws();
		~Cfgetws();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfgetws); }
		static wchar_t* fgetws_c(wchar_t* str, int num, FILE* stream);
	};
}

using namespace n_fgetws;

#endif
