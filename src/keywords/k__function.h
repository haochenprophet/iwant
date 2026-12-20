#ifndef K__FUNCTION_H
#define K__FUNCTION_H

#include "keyword.h"

namespace n_k__function {
	class CK_function :public n_keyword::Ckeyword
	{
	public:
		CK_function();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__function;

#endif
