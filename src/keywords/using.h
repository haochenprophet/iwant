#ifndef USING_H
#define USING_H

#include "keyword.h"

namespace n_using {
	class Cusing :public n_keyword::Ckeyword
	{
	public:
		Cusing();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_using;

#endif
