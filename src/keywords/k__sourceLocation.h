#ifndef K__SOURCELOCATION_H
#define K__SOURCELOCATION_H

#include "keyword.h"

namespace n_k__sourceLocation {
	class CK_sourceLocation :public n_keyword::Ckeyword
	{
	public:
		CK_sourceLocation();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__sourceLocation;

#endif
