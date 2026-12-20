#ifndef __KINDOF_H
#define __KINDOF_H

#include "keyword.h"

namespace n___kindof {
	class C__kindof :public n_keyword::Ckeyword
	{
	public:
		C__kindof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___kindof;

#endif
