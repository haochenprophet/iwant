#ifndef K__OPTIONAL_H
#define K__OPTIONAL_H

#include "keyword.h"

namespace n_k__optional {
	class CK_optional :public n_keyword::Ckeyword
	{
	public:
		CK_optional();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__optional;

#endif
