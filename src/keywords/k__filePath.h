#ifndef K__FILEPATH_H
#define K__FILEPATH_H

#include "keyword.h"

namespace n_k__filePath {
	class CK_filePath :public n_keyword::Ckeyword
	{
	public:
		CK_filePath();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__filePath;

#endif
