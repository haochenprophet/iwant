#ifndef __HALT_COMPILER_H
#define __HALT_COMPILER_H

#include "keyword.h"

namespace n___halt_compiler {
	class C__halt_compiler :public n_keyword::Ckeyword
	{
	public:
		C__halt_compiler();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___halt_compiler;

#endif
