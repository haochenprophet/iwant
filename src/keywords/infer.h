#ifndef INFER_H
#define INFER_H

#include "keyword.h"

namespace n_infer {
	class Cinfer :public n_keyword::Ckeyword
	{
	public:
		Cinfer();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_infer;

#endif
