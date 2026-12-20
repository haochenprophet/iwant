#ifndef K__CATCH_H
#define K__CATCH_H

#include "keyword.h"

namespace n_k__catch {
	class CK_catch :public n_keyword::Ckeyword
	{
	public:
		CK_catch();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__catch;

#endif
