#ifndef _ALIGNAS_H
#define _ALIGNAS_H

#include "keyword.h"

namespace n__Alignas {
	class C_Alignas :public n_keyword::Ckeyword
	{
	public:
		C_Alignas();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Alignas;

#endif
