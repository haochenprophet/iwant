#ifndef PUTC_H
#define PUTC_H

#include "object/object.h"

namespace n_putc {
	class Cputc :public Object
	{
	public:
		Cputc();
		~Cputc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cputc); }
		static int putc_c(int character, FILE* stream);

	};
}

using namespace n_putc;

#endif
