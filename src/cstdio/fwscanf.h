#ifndef FWSCANF_H
#define FWSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_fwscanf {
	class Cfwscanf :public Object
	{
	public:
		Cfwscanf();
		~Cfwscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfwscanf); }
		static int fwscanf_c(FILE* stream, const wchar_t* format, ...);
	};
}

using namespace n_fwscanf;

#endif
