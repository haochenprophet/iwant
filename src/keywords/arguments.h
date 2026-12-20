#ifndef ARGUMENTS_H
#define ARGUMENTS_H

#include "keyword.h"

namespace n_arguments {
	class Carguments :public n_keyword::Ckeyword
	{
	public:
		Carguments();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_arguments;

#endif
