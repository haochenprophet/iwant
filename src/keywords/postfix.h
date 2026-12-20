#ifndef POSTFIX_H
#define POSTFIX_H

#include "keyword.h"

namespace n_postfix {
	class Cpostfix :public n_keyword::Ckeyword
	{
	public:
		Cpostfix();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_postfix;

#endif
