#ifndef LAMBDA_H
#define LAMBDA_H

#include "keyword.h"

namespace n_lambda {
	class Clambda :public n_keyword::Ckeyword
	{
	public:
		Clambda();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_lambda;

#endif
