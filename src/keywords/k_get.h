#ifndef K_GET_H
#define K_GET_H

#include "keyword.h"

namespace n_k_get {
	class CKget :public n_keyword::Ckeyword
	{
	public:
		CKget();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_get;

#endif
