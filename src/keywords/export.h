#ifndef EXPORT_H
#define EXPORT_H

#include "keyword.h"

namespace n_export {
	class Cexport :public n_keyword::Ckeyword
	{
	public:
		Cexport();
		int my_init(void *p=nullptr);
	};
}

using namespace n_export;

#endif
