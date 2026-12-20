#ifndef TYPESET_H
#define TYPESET_H

#include "keyword.h"

namespace n_typeset {
	class Ctypeset :public n_keyword::Ckeyword
	{
	public:
		Ctypeset();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_typeset;

#endif
