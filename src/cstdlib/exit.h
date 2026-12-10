#ifndef EXIT_H
#define EXIT_H

#include "object/object.h"
#include <stdlib.h>

namespace n_exit {
	class Cexit :public Object
	{
	public:
		Cexit();
		~Cexit();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cexit); }
		static void exit_c(int status);
	};
}

using namespace n_exit;

#endif
