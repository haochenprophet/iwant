#ifndef INCLUDE_H
#define INCLUDE_H

#include "keyword.h"

namespace n_include {
	class Cinclude :public n_keyword::Ckeyword
	{
	public:
		Cinclude();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_include;

#endif
