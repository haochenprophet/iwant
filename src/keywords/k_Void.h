#ifndef K_VOID_H
#define K_VOID_H

#include "keyword.h"

namespace n_k_Void {
	class CKVoid :public n_keyword::Ckeyword
	{
	public:
		CKVoid();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Void;

#endif
