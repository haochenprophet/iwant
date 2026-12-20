#ifndef K__DEFS_H
#define K__DEFS_H

#include "keyword.h"

namespace n_k__defs {
	class CK_defs :public n_keyword::Ckeyword
	{
	public:
		CK_defs();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__defs;

#endif
