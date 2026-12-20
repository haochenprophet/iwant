#ifndef DERIVES_H
#define DERIVES_H

#include "keyword.h"

namespace n_derives {
	class Cderives :public n_keyword::Ckeyword
	{
	public:
		Cderives();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_derives;

#endif
