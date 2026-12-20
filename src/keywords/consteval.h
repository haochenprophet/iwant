#ifndef CONSTEVAL_H
#define CONSTEVAL_H

#include "keyword.h"

namespace n_consteval {
	class Cconsteval :public n_keyword::Ckeyword
	{
	public:
		Cconsteval();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_consteval;

#endif
