#ifndef FC_H
#define FC_H

#include "keyword.h"

namespace n_fc {
	class Cfc :public n_keyword::Ckeyword
	{
	public:
		Cfc();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fc;

#endif
