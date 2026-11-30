#ifndef __ASSUME_H
#define __ASSUME_H

#include "keyword.h"

namespace n___assume {
	class C__assume :public n_keyword::Ckeyword
	{
	public:
		C__assume();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___assume;

#endif
