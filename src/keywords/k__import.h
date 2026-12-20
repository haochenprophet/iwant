#ifndef K__IMPORT_H
#define K__IMPORT_H

#include "keyword.h"

namespace n_k__import {
	class CK_import :public n_keyword::Ckeyword
	{
	public:
		CK_import();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__import;

#endif
