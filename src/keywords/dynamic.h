#ifndef DYNAMIC_H
#define DYNAMIC_H

#include "keyword.h"

namespace n_dynamic {
	class Cdynamic :public n_keyword::Ckeyword
	{
	public:
		Cdynamic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_dynamic;

#endif
