#ifndef CONSTRUCTOR_H
#define CONSTRUCTOR_H

#include "keyword.h"

namespace n_constructor {
	class Cconstructor :public n_keyword::Ckeyword
	{
	public:
		Cconstructor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_constructor;

#endif
