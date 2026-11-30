#ifndef EXCEPT_H
#define EXCEPT_H

#include "keyword.h"

namespace n_except {
	class Cexcept :public n_keyword::Ckeyword
	{
	public:
		Cexcept();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_except;

#endif
