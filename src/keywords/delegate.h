#ifndef DELEGATE_H
#define DELEGATE_H

#include "keyword.h"

namespace n_delegate {
	class Cdelegate :public n_keyword::Ckeyword
	{
	public:
		Cdelegate();
		int my_init(void *p=nullptr);
	};
}

using namespace n_delegate;

#endif
