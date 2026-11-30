#ifndef THIS_H
#define THIS_H

#include "keyword.h"

namespace n_this {
	class Cthis :public n_keyword::Ckeyword
	{
	public:
		Cthis();
		int my_init(void *p=nullptr);
	};
}

using namespace n_this;

#endif
