#ifndef ASM_H
#define ASM_H

#include "keyword.h"

namespace n_asm {
	class Casm :public n_keyword::Ckeyword
	{
	public:
		Casm();
		int my_init(void *p=nullptr);
	};
}

using namespace n_asm;

#endif
