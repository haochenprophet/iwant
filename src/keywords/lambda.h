#ifndef LAMBDA_H
#define LAMBDA_H

#include "keyword.h"

namespace n_lambda {
	class Clambda :public n_keyword::Ckeyword
	{
	public:
		Clambda();
		int my_init(void *p=nullptr);
	};
}

using namespace n_lambda;

#endif
