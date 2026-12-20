#ifndef KEYWORDS_ADD_H
#define KEYWORDS_ADD_H

#include "keyword.h"

namespace n_add {
	class Cadd :public n_keyword::Ckeyword
	{
	public:
		Cadd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_add;

#endif
