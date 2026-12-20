#ifndef LATEINIT_H
#define LATEINIT_H

#include "keyword.h"

namespace n_lateinit {
	class Clateinit :public n_keyword::Ckeyword
	{
	public:
		Clateinit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_lateinit;

#endif
