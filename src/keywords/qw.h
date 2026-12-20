#ifndef QW_H
#define QW_H

#include "keyword.h"

namespace n_qw {
	class Cqw :public n_keyword::Ckeyword
	{
	public:
		Cqw();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_qw;

#endif
