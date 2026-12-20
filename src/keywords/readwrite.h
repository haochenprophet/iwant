#ifndef READWRITE_H
#define READWRITE_H

#include "keyword.h"

namespace n_readwrite {
	class Creadwrite :public n_keyword::Ckeyword
	{
	public:
		Creadwrite();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_readwrite;

#endif
