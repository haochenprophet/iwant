#ifndef EVAL_H
#define EVAL_H

#include "keyword.h"

namespace n_eval {
	class Ceval :public n_keyword::Ckeyword
	{
	public:
		Ceval();
		int my_init(void *p=nullptr);
	};
}

using namespace n_eval;

#endif
