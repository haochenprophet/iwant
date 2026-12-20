#ifndef K_FIELD_H
#define K_FIELD_H

#include "keyword.h"

namespace n_k_field {
	class CKfield :public n_keyword::Ckeyword
	{
	public:
		CKfield();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_field;

#endif
