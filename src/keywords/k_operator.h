#ifndef K_OPERATOR_H
#define K_OPERATOR_H

#include "keyword.h"

namespace n_k_operator {
	class CKoperator :public n_keyword::Ckeyword
	{
	public:
		CKoperator();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_operator;

#endif
