#ifndef ENABLE_H
#define ENABLE_H

#include "keyword.h"

namespace n_enable {
	class Cenable :public n_keyword::Ckeyword
	{
	public:
		Cenable();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_enable;

#endif
