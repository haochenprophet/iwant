#ifndef K__END_H
#define K__END_H

#include "keyword.h"

namespace n_k__end {
	class CK_end :public n_keyword::Ckeyword
	{
	public:
		CK_end();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__end;

#endif
