#ifndef QQ_H
#define QQ_H

#include "keyword.h"

namespace n_qq {
	class Cqq :public n_keyword::Ckeyword
	{
	public:
		Cqq();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_qq;

#endif
