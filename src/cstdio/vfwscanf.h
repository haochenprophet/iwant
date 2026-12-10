#ifndef VFWSCANF_H
#define VFWSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vfwscanf {
	class Cvfwscanf :public Object
	{
	public:
		Cvfwscanf();
		~Cvfwscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvfwscanf); }
		static int vfwscanf_c(FILE* stream, const wchar_t* format, va_list arg);
	};
}

using namespace n_vfwscanf;

#endif
