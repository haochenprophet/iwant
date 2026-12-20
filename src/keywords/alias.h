#ifndef ALIAS_H
#define ALIAS_H

#include "keyword.h"

namespace n_alias {
	class Calias :public n_keyword::Ckeyword
	{
	public:
		Calias();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_alias;

#endif
