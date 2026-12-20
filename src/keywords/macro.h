#ifndef MACRO_H
#define MACRO_H

#include "keyword.h"

namespace n_macro {
	class Cmacro :public n_keyword::Ckeyword
	{
	public:
		Cmacro();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_macro;

#endif
