#ifndef K_CLASS_H_2
#define K_CLASS_H_2

#include "keyword.h"

namespace n_k_Class {
	class CKClass :public n_keyword::Ckeyword
	{
	public:
		CKClass();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Class;

#endif
