#ifndef K__COMPATIBILITY_ALIAS_H
#define K__COMPATIBILITY_ALIAS_H

#include "keyword.h"

namespace n_k__compatibility_alias {
	class CK_compatibility_alias :public n_keyword::Ckeyword
	{
	public:
		CK_compatibility_alias();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__compatibility_alias;

#endif
