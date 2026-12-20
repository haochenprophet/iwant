#ifndef KEYWORDS_INT_H
#define KEYWORDS_INT_H

#include "keyword.h"

namespace n_int {
	class Cint :public n_keyword::Ckeyword
	{
	public:
		Cint();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_int;

#endif
