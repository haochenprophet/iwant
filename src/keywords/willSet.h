#ifndef WILLSET_H
#define WILLSET_H

#include "keyword.h"

namespace n_willSet {
	class CwillSet :public n_keyword::Ckeyword
	{
	public:
		CwillSet();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_willSet;

#endif
