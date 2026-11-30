#ifndef DLLEXPORT_H
#define DLLEXPORT_H

#include "keyword.h"

namespace n_dllexport {
	class Cdllexport :public n_keyword::Ckeyword
	{
	public:
		Cdllexport();
		int my_init(void *p=nullptr);
	};
}

using namespace n_dllexport;

#endif
