#ifndef UNCHECKED_H
#define UNCHECKED_H

#include "keyword.h"

namespace n_unchecked {
	class Cunchecked :public n_keyword::Ckeyword
	{
	public:
		Cunchecked();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unchecked;

#endif
