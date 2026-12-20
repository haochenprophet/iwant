#ifndef ACTUAL_H
#define ACTUAL_H

#include "keyword.h"

namespace n_actual {
	class Cactual :public n_keyword::Ckeyword
	{
	public:
		Cactual();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_actual;

#endif
