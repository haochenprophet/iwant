#ifndef BEGIN_H
#define BEGIN_H

#include "keyword.h"

namespace n_BEGIN {
	class CBEGIN :public n_keyword::Ckeyword
	{
	public:
		CBEGIN();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_BEGIN;

#endif
