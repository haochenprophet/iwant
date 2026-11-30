#ifndef EVAL_H
#define EVAL_H

#include "keyword.h"

namespace n_eval {
	class Ceval :public n_keyword::Ckeyword
	{
	public:
		Ceval();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_eval;

#endif
