#ifndef CALLER_H
#define CALLER_H

#include "keyword.h"

namespace n_caller {
	class Ccaller :public n_keyword::Ckeyword
	{
	public:
		Ccaller();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_caller;

#endif
