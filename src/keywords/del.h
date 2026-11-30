#ifndef DEL_H
#define DEL_H

#include "keyword.h"

namespace n_del {
	class Cdel :public n_keyword::Ckeyword
	{
	public:
		Cdel();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_del;

#endif
