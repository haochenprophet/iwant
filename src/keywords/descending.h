#ifndef DESCENDING_H
#define DESCENDING_H

#include "keyword.h"

namespace n_descending {
	class Cdescending :public n_keyword::Ckeyword
	{
	public:
		Cdescending();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_descending;

#endif
