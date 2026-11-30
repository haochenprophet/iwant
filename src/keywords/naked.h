#ifndef NAKED_H
#define NAKED_H

#include "keyword.h"

namespace n_naked {
	class Cnaked :public n_keyword::Ckeyword
	{
	public:
		Cnaked();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_naked;

#endif
