#ifndef TREE_KNOWLEDGE_H
#define TREE_KNOWLEDGE_H

#include "tree.h"

#include <string>
#include <vector>

namespace n_tree {

	//Builds knowledge trees from declarative specs, indented outlines, or
	//slash-separated paths. A knowledge tree is any hierarchy whose nodes carry
	//labels/values/attributes; it is intentionally domain-neutral.
	class Ctree_knowledge_builder : public Object
	{
	public:
		std::string last_error;
	public:
		Ctree_knowledge_builder();
		~Ctree_knowledge_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_knowledge_builder); }

		//CtreeSpec root kind defaults to KnowledgeTree; parent refs may be ids or names.
		int build(Ctree &out, const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		//Indented outline: '-', '*', '+', or '1.' bullets; '[Kind] label'; Markdown '#'
		//headings; optional 'label: value' or 'label = value'.
		int build_from_outline(Ctree &out, const std::string &text,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		//Paths such as "ai/kb/47-tree-knowledge=Tree KB"; repeated prefixes merge.
		int build_from_paths(Ctree &out, const std::vector<std::string> &paths,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
	};

}

using namespace n_tree;

#endif
