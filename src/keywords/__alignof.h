#ifndef __ALIGNOF_H
#define __ALIGNOF_H

#include "keyword.h"

namespace n___alignof {
	class C__alignof :public n_keyword::Ckeyword
	{
	public:
		C__alignof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___alignof;

#endif
