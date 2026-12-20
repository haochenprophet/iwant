#ifndef INFIX_H
#define INFIX_H

#include "keyword.h"

namespace n_infix {
	class Cinfix :public n_keyword::Ckeyword
	{
	public:
		Cinfix();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_infix;

#endif
