#ifndef SBYTE_H
#define SBYTE_H

#include "keyword.h"

namespace n_sbyte {
	class Csbyte :public n_keyword::Ckeyword
	{
	public:
		Csbyte();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_sbyte;

#endif
