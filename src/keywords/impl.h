#ifndef IMPL_H
#define IMPL_H

#include "keyword.h"

namespace n_impl {
	class Cimpl :public n_keyword::Ckeyword
	{
	public:
		Cimpl();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_impl;

#endif
