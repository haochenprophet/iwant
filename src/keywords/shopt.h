#ifndef SHOPT_H
#define SHOPT_H

#include "keyword.h"

namespace n_shopt {
	class Cshopt :public n_keyword::Ckeyword
	{
	public:
		Cshopt();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_shopt;

#endif
