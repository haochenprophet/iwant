#ifndef CODE_REPAIR_H
#define CODE_REPAIR_H

#include "code_gen.h"
#include "code_semantic.h"
#include <string>

namespace n_code_repair {

	//CcodeRepair: generate with style A, if compile fails retry style B (<=2 attempts).
	class CcodeRepair : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeGen gen;
		CcodeSemantic sem;
		int attempts;
		int style_used;
		std::string artifact;
	public:
		CcodeRepair();
		~CcodeRepair();
		int my_init(void *p = nullptr);
		int repair_file(char *source, char *target, char *out_path);
		int compile_artifact(const std::string &path, char *target);
		int temp_path(std::string &base, const char *suffix);
		size_t my_size() { return sizeof(CcodeRepair); }
	};
}

using namespace n_code_repair;

#endif
