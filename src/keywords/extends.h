#ifndef EXTENDS_H
#define EXTENDS_H

#include "keyword.h"

namespace n_extends {
	class Cextends :public n_keyword::Ckeyword
	{
	public:
		Cextends();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_extends;

#endif
