#ifndef IS_H
#define IS_H

#include "keyword.h"

namespace n_is {
	class Cis :public n_keyword::Ckeyword
	{
	public:
		Cis();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_is;

#endif
