#ifndef CHECKED_H
#define CHECKED_H

#include "keyword.h"

namespace n_checked {
	class Cchecked :public n_keyword::Ckeyword
	{
	public:
		Cchecked();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_checked;

#endif
