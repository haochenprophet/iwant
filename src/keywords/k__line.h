#ifndef K__LINE_H
#define K__LINE_H

#include "keyword.h"

namespace n_k__line {
	class CK_line :public n_keyword::Ckeyword
	{
	public:
		CK_line();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__line;

#endif
