#ifndef VWSCANF_H
#define VWSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vwscanf {
	class Cvwscanf :public Object
	{
	public:
		Cvwscanf();
		~Cvwscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvwscanf); }
		static int vwscanf_c(const wchar_t* format, va_list arg);
	};
}

using namespace n_vwscanf;

#endif
