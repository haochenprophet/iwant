#ifndef ONEWAY_H
#define ONEWAY_H

#include "keyword.h"

namespace n_oneway {
	class Coneway :public n_keyword::Ckeyword
	{
	public:
		Coneway();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_oneway;

#endif
