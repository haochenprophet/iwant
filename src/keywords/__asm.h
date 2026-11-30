#ifndef __ASM_H
#define __ASM_H

#include "keyword.h"

namespace n___asm {
	class C__asm :public n_keyword::Ckeyword
	{
	public:
		C__asm();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___asm;

#endif
