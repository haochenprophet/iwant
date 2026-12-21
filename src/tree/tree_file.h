#ifndef TREE_FILE_H
#define TREE_FILE_H

#include "tree.h"
#include "tree_code_profile.h"

#include <string>
#include <vector>

namespace n_tree {

	//Builds file-system trees and source-file trees. Traversal is deterministic
	//(directories first, then files, each sorted by byte name), never follows
	//symlinks unless requested, caps recursion at opt.max_depth (default 128),
	//and records size/mtime/mode/language on nodes.
	class Ctree_file_builder : public Object
	{
	public:
		CtreeCodeProfiles profiles;
		std::string last_error;
	public:
		Ctree_file_builder();
		~Ctree_file_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_file_builder); }

		//source_only=true keeps only recognized source files and directories
		//that contain them; recognized languages come from tree_languages.kdb.
		int build(Ctree &out, const std::string &root_path, bool source_only,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_file_tree(Ctree &out, const std::string &root_path,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_source_tree(Ctree &out, const std::string &root_path,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		bool is_source_extension(const std::string &extension) const;
		std::string language_for_extension(const std::string &extension) const;
		std::vector<std::string> source_extensions() const;
	};

}

using namespace n_tree;

#endif
