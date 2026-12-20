#ifndef HELP_H
#define HELP_H

#include "keyword.h"

namespace n_help {
	class Chelp :public n_keyword::Ckeyword
	{
	public:
		Chelp();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_help;

#endif
