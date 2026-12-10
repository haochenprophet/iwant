#ifndef FWIDE_H
#define FWIDE_H

#include "object/object.h"
#include <wchar.h>

namespace n_fwide {
	class Cfwide :public Object
	{
	public:
		Cfwide();
		~Cfwide();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfwide); }
		static int fwide_c(FILE* stream, int mode);
	};
}

using namespace n_fwide;

#endif
