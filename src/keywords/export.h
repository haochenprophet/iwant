#ifndef EXPORT_H
#define EXPORT_H

#include "keyword.h"

namespace n_export {
	class Cexport :public n_keyword::Ckeyword
	{
	public:
		Cexport();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_export;

#endif
