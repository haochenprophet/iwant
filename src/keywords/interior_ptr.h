#ifndef INTERIOR_PTR_H
#define INTERIOR_PTR_H

#include "keyword.h"

namespace n_interior_ptr {
	class Cinterior_ptr :public n_keyword::Ckeyword
	{
	public:
		Cinterior_ptr();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_interior_ptr;

#endif
