#ifndef TYPE_H
#define TYPE_H

#include "keyword.h"

namespace n_type {
	class Ctype :public n_keyword::Ckeyword
	{
	public:
		Ctype();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_type;

#endif
