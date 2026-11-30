#ifndef XML_H
#define XML_H

#include "keyword.h"

namespace n_xml {
	class Cxml :public n_keyword::Ckeyword
	{
	public:
		Cxml();
		int execute(n_keyword::Ccontext *ctx);
	};

}
using namespace n_xml;

#endif
