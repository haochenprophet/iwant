#ifndef FN_H
#define FN_H

#include "keyword.h"

namespace n_fn {
	class Cfn :public n_keyword::Ckeyword
	{
	public:
		Cfn();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fn;

#endif
