#ifndef DEF_H
#define DEF_H

#include "keyword.h"

namespace n_def {
	class Cdef :public n_keyword::Ckeyword
	{
	public:
		Cdef();
		int my_init(void *p=nullptr);
	};
}

using namespace n_def;

#endif
