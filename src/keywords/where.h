#ifndef WHERE_H
#define WHERE_H

#include "keyword.h"

namespace n_where {
	class Cwhere :public n_keyword::Ckeyword
	{
	public:
		Cwhere();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_where;

#endif
