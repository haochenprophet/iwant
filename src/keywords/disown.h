#ifndef DISOWN_H
#define DISOWN_H

#include "keyword.h"

namespace n_disown {
	class Cdisown :public n_keyword::Ckeyword
	{
	public:
		Cdisown();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_disown;

#endif
