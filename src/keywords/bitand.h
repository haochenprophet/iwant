#ifndef BITAND_H
#define BITAND_H

#include "keyword.h"

namespace n_bitand {
	class Cbitand :public n_keyword::Ckeyword
	{
	public:
		Cbitand();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bitand;

#endif
