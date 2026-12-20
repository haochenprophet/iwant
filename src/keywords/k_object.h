#ifndef K_OBJECT_H
#define K_OBJECT_H

#include "keyword.h"

namespace n_k_object {
	class CKobject :public n_keyword::Ckeyword
	{
	public:
		CKobject();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_object;

#endif
