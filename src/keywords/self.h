#ifndef SELF_H
#define SELF_H

#include "keyword.h"

namespace n_self {
	class Cself :public n_keyword::Ckeyword
	{
	public:
		Cself();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_self;

#endif
