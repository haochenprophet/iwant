#ifndef _LINE_H
#define _LINE_H

#include "keyword.h"

namespace n__line {
	class C_line :public n_keyword::Ckeyword
	{
	public:
		C_line();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__line;

#endif
