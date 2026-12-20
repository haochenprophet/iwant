#ifndef OPEN_H
#define OPEN_H

#include "keyword.h"

namespace n_open {
	class Copen :public n_keyword::Ckeyword
	{
	public:
		Copen();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_open;

#endif
