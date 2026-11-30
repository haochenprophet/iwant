#ifndef USING_DIRECTIVE_H
#define USING_DIRECTIVE_H

#include "keyword.h"

namespace n_using_directive {
	class Cusing_directive :public n_keyword::Ckeyword
	{
	public:
		Cusing_directive();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_using_directive;

#endif
