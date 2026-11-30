#ifndef __LEAVE_H
#define __LEAVE_H

#include "keyword.h"

namespace n___leave {
	class C__leave :public n_keyword::Ckeyword
	{
	public:
		C__leave();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___leave;

#endif
