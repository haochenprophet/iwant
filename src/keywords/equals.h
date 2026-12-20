#ifndef EQUALS_H
#define EQUALS_H

#include "keyword.h"

namespace n_equals {
	class Cequals :public n_keyword::Ckeyword
	{
	public:
		Cequals();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_equals;

#endif
