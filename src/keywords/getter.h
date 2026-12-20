#ifndef GETTER_H
#define GETTER_H

#include "keyword.h"

namespace n_getter {
	class Cgetter :public n_keyword::Ckeyword
	{
	public:
		Cgetter();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_getter;

#endif
