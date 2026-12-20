#ifndef SETPARAM_H
#define SETPARAM_H

#include "keyword.h"

namespace n_setparam {
	class Csetparam :public n_keyword::Ckeyword
	{
	public:
		Csetparam();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_setparam;

#endif
