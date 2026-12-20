#ifndef INNER_H
#define INNER_H

#include "keyword.h"

namespace n_inner {
	class Cinner :public n_keyword::Ckeyword
	{
	public:
		Cinner();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_inner;

#endif
