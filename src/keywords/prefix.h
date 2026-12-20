#ifndef PREFIX_H
#define PREFIX_H

#include "keyword.h"

namespace n_prefix {
	class Cprefix :public n_keyword::Ckeyword
	{
	public:
		Cprefix();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_prefix;

#endif
