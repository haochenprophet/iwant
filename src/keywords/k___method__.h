#ifndef K___METHOD___H
#define K___METHOD___H

#include "keyword.h"

namespace n_k___method__ {
	class CK__method__ :public n_keyword::Ckeyword
	{
	public:
		CK__method__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k___method__;

#endif
