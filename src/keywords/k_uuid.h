#ifndef K_UUID_H
#define K_UUID_H

#include "keyword.h"

namespace n_k_uuid {
	class CKuuid :public n_keyword::Ckeyword
	{
	public:
		CKuuid();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_uuid ;

#endif
