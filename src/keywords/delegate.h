#ifndef DELEGATE_H
#define DELEGATE_H

#include "keyword.h"

namespace n_delegate {
	class Cdelegate :public n_keyword::Ckeyword
	{
	public:
		Cdelegate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_delegate;

#endif
