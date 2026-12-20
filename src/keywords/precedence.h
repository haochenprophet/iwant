#ifndef PRECEDENCE_H
#define PRECEDENCE_H

#include "keyword.h"

namespace n_precedence {
	class Cprecedence :public n_keyword::Ckeyword
	{
	public:
		Cprecedence();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_precedence;

#endif
