#ifndef EXIT_H
#define EXIT_H

#include "object/object.h"
#include <stdlib.h>

namespace n_exit {
	class Cstdlib_exit :public Object
	{
	public:
		Cstdlib_exit();
		~Cstdlib_exit();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cstdlib_exit); }
		static void exit_c(int status);
	};
}

using namespace n_exit;

#endif
