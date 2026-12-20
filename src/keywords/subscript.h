#ifndef SUBSCRIPT_H
#define SUBSCRIPT_H

#include "keyword.h"

namespace n_subscript {
	class Csubscript :public n_keyword::Ckeyword
	{
	public:
		Csubscript();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_subscript;

#endif
