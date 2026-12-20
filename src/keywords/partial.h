#ifndef PARTIAL_H
#define PARTIAL_H

#include "keyword.h"

namespace n_partial {
	class Cpartial :public n_keyword::Ckeyword
	{
	public:
		Cpartial();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_partial;

#endif
