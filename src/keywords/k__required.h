#ifndef K__REQUIRED_H
#define K__REQUIRED_H

#include "keyword.h"

namespace n_k__required {
	class CK_required :public n_keyword::Ckeyword
	{
	public:
		CK_required();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__required;

#endif
