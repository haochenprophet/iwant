#ifndef K_NUMBER_H
#define K_NUMBER_H

#include "keyword.h"

namespace n_k_number {
	class CKnumber :public n_keyword::Ckeyword
	{
	public:
		CKnumber();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_number;

#endif
