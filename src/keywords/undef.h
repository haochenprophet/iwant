#ifndef UNDEF_H
#define UNDEF_H

#include "keyword.h"

namespace n_undef {
	class Cundef :public n_keyword::Ckeyword
	{
	public:
		Cundef();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_undef;

#endif
