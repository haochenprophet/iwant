#ifndef DEF_H
#define DEF_H

#include "keyword.h"

namespace n_def {
	class Cdef :public n_keyword::Ckeyword
	{
	public:
		Cdef();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_def;

#endif
