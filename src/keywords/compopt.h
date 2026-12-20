#ifndef COMPOPT_H
#define COMPOPT_H

#include "keyword.h"

namespace n_compopt {
	class Ccompopt :public n_keyword::Ckeyword
	{
	public:
		Ccompopt();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_compopt;

#endif
