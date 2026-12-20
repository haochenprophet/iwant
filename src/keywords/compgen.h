#ifndef COMPGEN_H
#define COMPGEN_H

#include "keyword.h"

namespace n_compgen {
	class Ccompgen :public n_keyword::Ckeyword
	{
	public:
		Ccompgen();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_compgen;

#endif
