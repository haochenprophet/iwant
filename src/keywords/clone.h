#ifndef CLONE_H
#define CLONE_H

#include "keyword.h"

namespace n_clone {
	class Cclone :public n_keyword::Ckeyword
	{
	public:
		Cclone();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_clone;

#endif
