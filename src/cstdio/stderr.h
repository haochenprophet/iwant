#ifndef STDERR_H
#define STDERR_H

#include "object/object.h"

namespace n_stderr {
	class Cstderr :public Object
	{
	public:
		Cstderr();
		~Cstderr();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Cstderr); }
		static FILE* stderr_c(void); //the C stream object
	};
}

using namespace n_stderr;

#endif
