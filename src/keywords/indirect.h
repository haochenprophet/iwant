#ifndef INDIRECT_H
#define INDIRECT_H

#include "keyword.h"

namespace n_indirect {
	class Cindirect :public n_keyword::Ckeyword
	{
	public:
		Cindirect();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_indirect;

#endif
